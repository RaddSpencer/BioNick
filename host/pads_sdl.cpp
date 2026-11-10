// Controllers that aren't XInput (PlayStation, Switch, generic USB pads and adapters such as PS2-to-USB) through SDL3's gamepad layer
// (thirdparty\sdl, zlib licence; SDL3.dll beside the exe). Xbox pads are left to XInput, so no pad shows up twice. SDL runs on its own thread,
// which owns all SDL calls; readers get a copy of the latest state.
//
// SDL's controller database names the buttons for known devices. A pad it doesn't know is read as a plain joystick in the common PS2-to-USB adapter
// order: buttons 0 triangle, 1 circle, 2 cross, 3 square, 4 L2, 5 R2, 6 L1, 7 R1, 8 select, 9 start, 10 L3, 11 R3; axes 0/1 left stick, 2/3 right
// stick; hat 0 the d-pad. Each device's name, GUID and counts are logged when it connects. BCR1_NOSDL turns SDL off.
#include "pads_sdl.h"
#include <SDL3/SDL.h>
#include <windows.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>
#pragma comment(lib, "SDL3.lib")

namespace {
struct Pad {
    SDL_JoystickID id = 0;
    SDL_Gamepad* gp = nullptr;      // known to SDL's database
    SDL_Joystick* js = nullptr;     // otherwise
    PadState st{};
    uint16_t rumbleLo = 0, rumbleHi = 0; bool rumbleDirty = false;
};
std::mutex g_lock;
std::vector<Pad> g_pads;
std::atomic<bool> g_started{false};

int16_t inv(int16_t v) { return v == -32768 ? 32767 : (int16_t)-v; }   // SDL's y axes point down, XInput's up
uint8_t trig(int16_t v) { return (uint8_t)(v <= 0 ? 0 : (v >= 32767 ? 255 : v * 255 / 32767)); }

void read_gamepad(Pad& p) {
    SDL_Gamepad* g = p.gp;
    uint16_t b = 0;
    auto bt = [&](SDL_GamepadButton s, uint16_t x) { if (SDL_GetGamepadButton(g, s)) b |= x; };
    bt(SDL_GAMEPAD_BUTTON_DPAD_UP, 0x0001); bt(SDL_GAMEPAD_BUTTON_DPAD_DOWN, 0x0002); bt(SDL_GAMEPAD_BUTTON_DPAD_LEFT, 0x0004); bt(SDL_GAMEPAD_BUTTON_DPAD_RIGHT, 0x0008);
    bt(SDL_GAMEPAD_BUTTON_START, 0x0010); bt(SDL_GAMEPAD_BUTTON_BACK, 0x0020); bt(SDL_GAMEPAD_BUTTON_LEFT_STICK, 0x0040); bt(SDL_GAMEPAD_BUTTON_RIGHT_STICK, 0x0080);
    bt(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 0x0100); bt(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 0x0200);
    // by position, as on an Xbox pad: bottom A, right B, left X, top Y (a Switch pad's labels differ, its positions don't)
    bt(SDL_GAMEPAD_BUTTON_SOUTH, 0x1000); bt(SDL_GAMEPAD_BUTTON_EAST, 0x2000); bt(SDL_GAMEPAD_BUTTON_WEST, 0x4000); bt(SDL_GAMEPAD_BUTTON_NORTH, 0x8000);
    p.st.buttons = b;
    p.st.lt = trig(SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
    p.st.rt = trig(SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
    p.st.lx = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTX);  p.st.ly = inv(SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTY));
    p.st.rx = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHTX); p.st.ry = inv(SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHTY));
}

void read_joystick(Pad& p) {
    SDL_Joystick* j = p.js;
    const int nb = SDL_GetNumJoystickButtons(j), na = SDL_GetNumJoystickAxes(j);
    auto btn = [&](int i) { return i < nb && SDL_GetJoystickButton(j, i); };
    auto ax = [&](int i) -> int16_t { return i < na ? SDL_GetJoystickAxis(j, i) : 0; };
    uint16_t b = 0;
    if (btn(0)) b |= 0x8000;   // triangle -> Y
    if (btn(1)) b |= 0x2000;   // circle   -> B
    if (btn(2)) b |= 0x1000;   // cross    -> A
    if (btn(3)) b |= 0x4000;   // square   -> X
    if (btn(6)) b |= 0x0100;   // L1
    if (btn(7)) b |= 0x0200;   // R1
    if (btn(8)) b |= 0x0020;   // select -> back
    if (btn(9)) b |= 0x0010;   // start
    if (btn(10)) b |= 0x0040;  // L3
    if (btn(11)) b |= 0x0080;  // R3
    const Uint8 hat = SDL_GetNumJoystickHats(j) > 0 ? SDL_GetJoystickHat(j, 0) : 0;
    if (hat & SDL_HAT_UP) b |= 0x0001; if (hat & SDL_HAT_DOWN) b |= 0x0002; if (hat & SDL_HAT_LEFT) b |= 0x0004; if (hat & SDL_HAT_RIGHT) b |= 0x0008;
    p.st.buttons = b;
    p.st.lt = btn(4) ? 255 : 0; p.st.rt = btn(5) ? 255 : 0;
    p.st.lx = ax(0); p.st.ly = inv(ax(1)); p.st.rx = ax(2); p.st.ry = inv(ax(3));
}

bool skip_device(SDL_JoystickID id) {
    if (SDL_IsJoystickVirtual(id)) return true;
    if (SDL_GetJoystickVendorForID(id) == 0x045E) return true;                  // Microsoft: XInput has it
    const SDL_GamepadType t = SDL_GetGamepadTypeForID(id);
    if (t == SDL_GAMEPAD_TYPE_XBOX360 || t == SDL_GAMEPAD_TYPE_XBOXONE) return true;
    // Third-party Xbox-style pads have other vendors, and also expose extra HID interfaces with no sticks ("(Xbox 360 for Windows Controller)",
    // 0 or 8 buttons, 0 axes). XInput already reads them.
    const char* nm = SDL_GetJoystickNameForID(id);
    if (nm && (strstr(nm, "Xbox") || strstr(nm, "XBOX") || strstr(nm, "XInput"))) return true;
    return false;
}
bool no_sticks(SDL_Joystick* j) { return SDL_GetNumJoystickAxes(j) < 2; }   // not a pad: a stray HID interface of some other device

void thread_main() {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");               // the game's window is not SDL's, so SDL never has focus
    if (!SDL_Init(SDL_INIT_GAMEPAD | SDL_INIT_JOYSTICK)) { fprintf(stderr, "[sdl] could not start: %s\n", SDL_GetError()); return; }
    fprintf(stderr, "[sdl] SDL %d.%d.%d controller support started\n", SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_MICRO_VERSION);
    ULONGLONG nextScan = 0;
    for (;;) {
        SDL_PumpEvents();
        SDL_UpdateJoysticks();
        const ULONGLONG now = GetTickCount64();
        std::lock_guard<std::mutex> g(g_lock);
        if (now >= nextScan) {
            nextScan = now + 1000;
            int n = 0;
            SDL_JoystickID* ids = SDL_GetJoysticks(&n);
            for (int i = 0; ids && i < n; i++) {
                const SDL_JoystickID id = ids[i];
                bool have = false; for (auto& p : g_pads) if (p.id == id) have = true;
                if (have || skip_device(id)) continue;
                Pad p; p.id = id;
                if (SDL_IsGamepad(id)) p.gp = SDL_OpenGamepad(id); else p.js = SDL_OpenJoystick(id);
                if (!p.gp && !p.js) continue;
                SDL_Joystick* j = p.gp ? SDL_GetGamepadJoystick(p.gp) : p.js;
                if (!p.gp && no_sticks(j)) {
                    static std::vector<SDL_JoystickID> ignored;
                    bool seen = false; for (auto x : ignored) if (x == id) seen = true;
                    if (!seen) { ignored.push_back(id); fprintf(stderr, "[sdl] ignoring \"%s\": no sticks\n", SDL_GetJoystickName(j)); }
                    SDL_CloseJoystick(p.js); continue;
                }
                char guid[64] = {}; SDL_GUIDToString(SDL_GetJoystickGUID(j), guid, sizeof guid);
                fprintf(stderr, "[sdl] connected: \"%s\" vendor %04X product %04X guid %s, %s, %d buttons %d axes %d hats\n", SDL_GetJoystickName(j),
                        SDL_GetJoystickVendor(j), SDL_GetJoystickProduct(j), guid, p.gp ? "known to SDL's database" : "unknown: PS2 adapter layout",
                        SDL_GetNumJoystickButtons(j), SDL_GetNumJoystickAxes(j), SDL_GetNumJoystickHats(j));
                g_pads.push_back(p);
            }
            SDL_free(ids);
        }
        for (size_t i = 0; i < g_pads.size();) {
            Pad& p = g_pads[i];
            const bool on = p.gp ? SDL_GamepadConnected(p.gp) : SDL_JoystickConnected(p.js);
            if (!on) {
                fprintf(stderr, "[sdl] disconnected: %u\n", (unsigned)p.id);
                if (p.gp) SDL_CloseGamepad(p.gp); else SDL_CloseJoystick(p.js);
                g_pads.erase(g_pads.begin() + i); continue;
            }
            if (p.gp) read_gamepad(p); else read_joystick(p);
            p.st.packet++;
            if (p.rumbleDirty) {
                p.rumbleDirty = false;
                if (p.gp) SDL_RumbleGamepad(p.gp, p.rumbleLo, p.rumbleHi, 1000); else SDL_RumbleJoystick(p.js, p.rumbleLo, p.rumbleHi, 1000);
            }
            i++;
        }
        Sleep(2);
    }
}
}  // namespace

void sdl_pads_start() {
    if (getenv("BCR1_NOSDL") || g_started.exchange(true)) return;
    std::thread(thread_main).detach();
}
int sdl_pads_list(uint32_t* ids, int max) {
    std::lock_guard<std::mutex> g(g_lock);
    int n = 0;
    for (auto& p : g_pads) if (n < max) ids[n++] = (uint32_t)p.id;
    return n;
}
bool sdl_pad_read(uint32_t id, PadState& out) {
    std::lock_guard<std::mutex> g(g_lock);
    for (auto& p : g_pads) if ((uint32_t)p.id == id) { out = p.st; return true; }
    return false;
}
void sdl_pad_rumble(uint32_t id, uint16_t lo, uint16_t hi) {
    std::lock_guard<std::mutex> g(g_lock);
    for (auto& p : g_pads) if ((uint32_t)p.id == id && (p.rumbleLo != lo || p.rumbleHi != hi)) { p.rumbleLo = lo; p.rumbleHi = hi; p.rumbleDirty = true; }
}

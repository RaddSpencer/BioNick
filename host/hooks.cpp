// Overrides of game functions (Bionic Commando Rearmed, 584108F1). Ported from the BCR2 host's hooks.cpp: only what applies to this game is kept.
// Addresses were found by matching BCR2's functions (tools\funcmatch.py) and through the Lua base library's registration table:
//   826C21C8 luaD_precall      826CA418 lua_pcall        826B9B10 luaD_rawrunprotected   826C6AE8 luaD_throw
//   826DD960 luaD_protectedparser(L, ZIO*, chunkname)    826B89F8 getS (luaL_loadbuffer's reader)
//   829C9550 setjmp            829C8E90 longjmp          829C1450 memset (made whole in config.toml, not here)
#include "achievements.h"
#include "ppc_config.h"
#include "ppc_context.h"
#include <windows.h>
#include <cstdio>
#include <atomic>
#include <unordered_map>
#include <algorithm>
#include <mutex>
#include <string>
#include <vector>
#include "settings.h"

void shadow_dump() {}                     // BCR2's ring-shadow trace; nothing here records it
uint64_t gpu_frame_number();

// ---- Lua call tracing (BCR1_LUATRACE): luaD_precall(L, func, nresults) ----
// TValue is 8 bytes {value, tag}; function tag = 6. Closure: +6 isC, +16 Proto*. Proto: +32 source (TString*), +60 linedefined. TString: characters at +16.
// Same layout as BCR2 (luaD_precall is the same code in both games).
struct LuaProtoInfo { std::string src; uint32_t line; uint64_t hits; };
static std::mutex g_luaLock;
static std::unordered_map<uint32_t, LuaProtoInfo> g_luaProtos;
static void lua_trace_call(uint8_t* base, uint32_t func) {
    if (PPC_LOAD_U32(func + 4) != 6) return;
    uint32_t cl = PPC_LOAD_U32(func);
    if (PPC_LOAD_U8(cl + 6) != 0) return;                     // C function
    uint32_t p = PPC_LOAD_U32(cl + 16);
    std::lock_guard<std::mutex> g(g_luaLock);
    auto it = g_luaProtos.find(p);
    if (it == g_luaProtos.end()) {
        LuaProtoInfo info;
        uint32_t ts = PPC_LOAD_U32(p + 32);
        info.src = ts ? std::string((const char*)(base + ts + 16)) : std::string("?");
        info.line = PPC_LOAD_U32(p + 60);
        info.hits = 0;
        it = g_luaProtos.emplace(p, std::move(info)).first;
        static int nNew = 0;
        if (nNew++ < 30000) fprintf(stderr, "[lua] new %s:%u t=%lu\n", it->second.src.c_str(), it->second.line, GetTickCount());
    }
    it->second.hits++;
    static DWORD lastTop = 0;
    DWORD now = GetTickCount();
    if (now - lastTop >= 5000) {                              // busiest scripts since the last report
        lastTop = now;
        std::unordered_map<std::string, uint64_t> bySrc;
        for (auto& kv : g_luaProtos) { bySrc[kv.second.src] += kv.second.hits; kv.second.hits = 0; }
        std::vector<std::pair<uint64_t, std::string>> top;
        for (auto& kv : bySrc) if (kv.second) top.push_back({ kv.second, kv.first });
        std::sort(top.rbegin(), top.rend());
        fprintf(stderr, "[lua-top] t=%lu scripts=%zu:", now, top.size());
        for (size_t k = 0; k < top.size() && k < 14; k++) fprintf(stderr, " %s=%llu", top[k].second.c_str(), (unsigned long long)top[k].first);
        fprintf(stderr, "\n");
    }
}

// The state that last made a Lua call on this thread, so a thrown Lua error can report the script's message and stack.
// lua_State: +8 top, +12 base, +20 ci, +24 savedpc, +32 stack, +40 base_ci. CallInfo (24 bytes): +0 base, +4 func, +12 savedpc.
// Proto: +12 code, +20 lineinfo, +32 source, +48 sizelineinfo. Value tags: 0 nil, 1 bool, 3 number, 4 string, 5 table, 6 function.
static thread_local uint32_t t_lastLuaState = 0;
void lua_dump_error(uint8_t* base, uint32_t state) {
    uint32_t L = state ? state : t_lastLuaState;
    if (!L || IsBadReadPtr(base + L, 64)) { fprintf(stderr, "[lua-err] no lua state\n"); return; }
    uint32_t top = PPC_LOAD_U32(L + 8), stack = PPC_LOAD_U32(L + 32), ci = PPC_LOAD_U32(L + 20), baseCi = PPC_LOAD_U32(L + 40);
    fprintf(stderr, "[lua-err] L=%08X top=%08X stack=%08X\n", L, top, stack);
    for (int i = 1; i <= 8 && top - i * 8 >= stack; i++) {
        uint32_t v = top - i * 8, tag = PPC_LOAD_U32(v + 4), val = PPC_LOAD_U32(v);
        fprintf(stderr, "[lua-err]  stack[-%d] tag=%u val=%08X", i, tag, val);
        if (tag == 4 && !IsBadReadPtr(base + val, 16)) fprintf(stderr, " \"%.400s\"", (const char*)(base + val + 16));
        fputc('\n', stderr);
    }
    uint32_t pc = PPC_LOAD_U32(L + 24);
    for (int depth = 0; depth < 30 && ci >= baseCi && ci; depth++, ci -= 24) {
        uint32_t func = PPC_LOAD_U32(ci + 4);
        if (depth) pc = PPC_LOAD_U32(ci + 12);
        if (PPC_LOAD_U32(func + 4) != 6) { fprintf(stderr, "[lua-err]  #%d not a function\n", depth); continue; }
        uint32_t cl = PPC_LOAD_U32(func);
        if (PPC_LOAD_U8(cl + 6) != 0) { fprintf(stderr, "[lua-err]  #%d [C] %08X\n", depth, PPC_LOAD_U32(cl + 16)); continue; }
        uint32_t p = PPC_LOAD_U32(cl + 16), ts = PPC_LOAD_U32(p + 32), code = PPC_LOAD_U32(p + 12), li = PPC_LOAD_U32(p + 20);
        int idx = (int)(pc - code) / 4 - 1, line = -1;
        if (li && idx >= 0 && idx < (int)PPC_LOAD_U32(p + 48)) line = (int)PPC_LOAD_U32(li + idx * 4);
        fprintf(stderr, "[lua-err]  #%d %s:%d\n", depth, ts ? (const char*)(base + ts + 16) : "?", line);
    }
}

// ---- Lua protected calls ----
// Recompiled guest setjmp/longjmp cannot move the host's call stack, so a Lua error would end the game even inside pcall. These replace Lua's
// setjmp caller and its longjmp caller with a host exception, keeping the guest layout: lua_longjmp at sp+80, status at lj+1360, L+92 errorJmp.
// The other setjmp users in this game (image and compression libraries around 8256xxxx, 8281xxxx, 828Dxxxx) only longjmp on corrupt data.
struct GuestLuaThrow { uint32_t lj; };
PPC_FUNC(sub_826B9B10) {                                   // luaD_rawrunprotected(L, f, ud)
    const uint32_t L = ctx.r3.u32, f = ctx.r4.u32, ud = ctx.r5.u32, oldSp = ctx.r1.u32;
    const uint32_t sp = oldSp - 1472, lj = sp + 80;
    PPC_STORE_U32(oldSp - 8, (uint32_t)ctx.lr);
    PPC_STORE_U32(sp, oldSp);
    PPC_STORE_U32(lj + 1360, 0);
    PPC_STORE_U32(lj, PPC_LOAD_U32(L + 92));
    PPC_STORE_U32(L + 92, lj);
    const PPCContext saved = ctx;
    try {
        ctx.r1.u64 = sp;
        ctx.r3.u64 = L;
        ctx.r4.u64 = ud;
        ctx.lr = 0x826B9B70;                               // after the original's bctrl
        PPC_CALL_INDIRECT_FUNC(f);
    } catch (const GuestLuaThrow& t) {
        if (t.lj != lj) throw;
        auto fpscr = ctx.fpscr;                            // keeps the cached copy of the live MXCSR correct
        ctx = saved;
        ctx.fpscr = fpscr;
    }
    PPC_STORE_U32(L + 92, PPC_LOAD_U32(lj));
    ctx.r1.u64 = oldSp;
    ctx.r3.u64 = PPC_LOAD_U32(lj + 1360);
}
// luaD_throw(L, status). With no protected call active the original runs the game's panic handler.
extern "C" void __imp__sub_826C6AE8(PPCContext& __restrict__ ctx, uint8_t* base);
PPC_FUNC(sub_826C6AE8) {
    const uint32_t L = ctx.r3.u32, status = ctx.r4.u32, lj = PPC_LOAD_U32(L + 92);
    static std::atomic<uint32_t> nThrows{0};
    uint32_t n = ++nThrows;
    if (n <= 16 || (n % 1000) == 0) {
        fprintf(stderr, "[lua-throw] #%u status=%u protected=%d\n", n, status, lj != 0);
        lua_dump_error(base, L);
    }
    if (!lj) { __imp__sub_826C6AE8(ctx, base); return; }
    PPC_STORE_U32(lj + 1360, status);
    throw GuestLuaThrow{ lj };
}

// ---- running Lua in the game's own state, for testing ----
// BCR1_LUARUN=<lua> runs a chunk about once a second (BCR1_LUAEVERY frames) and logs a string it returns.
// luaL_loadstring is inlined everywhere in this game, so it is built here: a LoadS {s, size} and a ZIO {n, p, reader, data, L} on the guest
// stack, then luaD_protectedparser(L, z, chunkname), as luaB_loadstring (826DDD30) does. BCR2's ZIO has one more field; this one doesn't.
void sub_826DD960(PPCContext& __restrict__ ctx, uint8_t* base);              // luaD_protectedparser(L, z, name)
void sub_826CA418(PPCContext& __restrict__ ctx, uint8_t* base);              // lua_pcall(L, nargs, nresults, errfunc)
const char* tu1_lua_source();                                                 // tu1.cpp
const char* swing_lua_source();                                               // swing.cpp
static void lua_run_chunk(PPCContext& ctx, uint8_t* base, uint32_t L, const char* text, const char* tag, std::string* result = nullptr) {
    const size_t n = strlen(text) + 1;
    const uint32_t oldSp = ctx.r1.u32, buf = (oldSp - 0x400 - (uint32_t)n) & ~15u, sp = (buf - 0x200) & ~15u;
    memcpy(base + buf, text, n);
    static const char kName[] = "=host";
    const uint32_t name = buf - 16, ls = sp + 0x100, z = sp + 0x110;
    memcpy(base + name, kName, sizeof kName);
    PPC_STORE_U32(ls, buf); PPC_STORE_U32(ls + 4, (uint32_t)(n - 1));
    PPC_STORE_U32(z, 0); PPC_STORE_U32(z + 4, 0); PPC_STORE_U32(z + 8, 0x826B89F8u); PPC_STORE_U32(z + 12, ls); PPC_STORE_U32(z + 16, L);
    const uint32_t topOff = PPC_LOAD_U32(L + 8) - PPC_LOAD_U32(L + 32);      // L->top against L->stack, which can move
    ctx.r1.u64 = sp;
    ctx.r3.u64 = L; ctx.r4.u64 = z; ctx.r5.u64 = name;
    sub_826DD960(ctx, base);
    uint32_t status = ctx.r3.u32;
    if (status == 0) {
        ctx.r1.u64 = sp;
        ctx.r3.u64 = L; ctx.r4.u64 = 0; ctx.r5.u64 = 1; ctx.r6.u64 = 0;
        sub_826CA418(ctx, base);
        status = ctx.r3.u32;
    }
    // One value is on top now: the chunk's result, or an error message. Lua strings have tag 4 and their characters at +16.
    const uint32_t top = PPC_LOAD_U32(L + 8);
    if (result && status == 0 && top >= 8 && PPC_LOAD_U32(top - 8 + 4) == 4) *result = (const char*)(base + PPC_LOAD_U32(top - 8) + 16);
    if (top >= 8 && PPC_LOAD_U32(top - 8 + 4) == 4 && (status != 0 || tag)) {
        static int nl = 0;
        if (nl++ < 200000) fprintf(stderr, "[lua-run] %s f=%llu status=%u: %s\n", tag ? tag : "host", (unsigned long long)gpu_frame_number(), status, (const char*)(base + PPC_LOAD_U32(top - 8) + 16));
        if (tag && status == 0 && !strncmp((const char*)(base + PPC_LOAD_U32(top - 8) + 16), "DUMP=", 5)) {   // a test chunk asks for the words of a guest object
            const uint32_t wa = (uint32_t)strtoul((const char*)(base + PPC_LOAD_U32(top - 8) + 21), nullptr, 16);
            fprintf(stderr, "[dump] f=%llu %08X:", (unsigned long long)gpu_frame_number(), wa);
            for (uint32_t o = 0; o < 0x280; o += 4) fprintf(stderr, " %08X", PPC_LOAD_U32(wa + o));
            fprintf(stderr, "\n");
        }
    }
    PPC_STORE_U32(L + 8, PPC_LOAD_U32(L + 32) + topOff);
    ctx.r1.u64 = oldSp;
}

// Runs one chunk now, in the middle of a Lua call on this thread, and restores the guest state around it.
static thread_local bool t_inside = false;
static void lua_run_here(PPCContext& ctx, uint8_t* base, const char* text, const char* tag, std::string* result) {
    t_inside = true;
    const PPCContext saved = ctx;
    const uint32_t L = saved.r3.u32, funcOff = saved.r4.u32 - PPC_LOAD_U32(L + 32);
    lua_run_chunk(ctx, base, L, text, tag, result);
    auto fpscr = ctx.fpscr;                                                  // keeps the cached copy of the live MXCSR correct
    ctx = saved;
    ctx.fpscr = fpscr;
    ctx.r4.u64 = PPC_LOAD_U32(L + 32) + funcOff;                             // the Lua stack may have moved
    t_inside = false;
}

extern "C" void __imp__sub_826C21C8(PPCContext& __restrict__ ctx, uint8_t* base);
PPC_FUNC(sub_826C21C8) {                                   // luaD_precall(L, func, nresults)
    t_lastLuaState = ctx.r3.u32;
    static const bool kTrace = getenv("BCR1_LUATRACE") != nullptr;
    if (kTrace) lua_trace_call(base, ctx.r4.u32);
    if (!t_inside) {
        const uint64_t f = gpu_frame_number();
        {   // the PC Settings menu and other host Lua: settings.cpp says what to run and when (settings_lua_due), and gets the result back
            static std::atomic<uint64_t> next{ 200 };
            uint64_t due = next.load();
            if (f >= due) {
                unsigned every = 4;
                std::string chunk = settings_lua_chunk(f, every);
                if (next.compare_exchange_strong(due, f + every) && !chunk.empty()) {
                    std::string r;
                    lua_run_here(ctx, base, chunk.c_str(), nullptr, &r);
                    settings_lua_result(r);
                }
            }
        }
        // Title Update #1 behaviour (tu1.cpp): a small chunk every frame calls the installer, which patches whatever game classes exist and aren't
        // patched yet. When the game rebuilds its Lua state the installer is gone and the full source is run again.
        if (settings_tu1()) {
            static std::atomic<uint64_t> nextTu{ 10 };   // the Lua base library is in place by then
            uint64_t due = nextTu.load();
            if (f >= due && nextTu.compare_exchange_strong(due, f + 1)) {
                static const char* const kCall = "local f = rawget(_G, 'bcr_tu1_install') if not f then return 'need' end return f()";
                std::string r;
                lua_run_here(ctx, base, kCall, nullptr, &r);
                if (r == "need") { r.clear(); lua_run_here(ctx, base, tu1_lua_source(), "tu1", &r); }
                if (!r.empty() && r != "tu1:0") fprintf(stderr, "[tu1] %s at frame %llu\n", r.c_str(), (unsigned long long)f);
            }
        }
        // Rearmed 2's swing controls (swing.cpp), unfinished and without a setting: only with BCR1_SWING=bcr2 (development). It patches the hanging and
        // swinging states every frame until both are patched, then every 10 frames, since the game can rebuild its Lua state.
        if (settings_swing_bcr2()) {
            static std::atomic<uint64_t> nextSwing{ 10 };
            static std::atomic<bool> swingDone{ false };
            uint64_t due = nextSwing.load();
            if (f >= due && nextSwing.compare_exchange_strong(due, f + (swingDone ? 10 : 1))) {
                const char* kCall = "rawset(_G, 'bcr_swing_mode', 'bcr2') local f = rawget(_G, 'bcr_swing_install') if not f then return 'need' end return f()";
                std::string r;
                lua_run_here(ctx, base, kCall, nullptr, &r);
                if (r == "need") { r.clear(); lua_run_here(ctx, base, swing_lua_source(), "swing", &r); }
                swingDone = r.size() > 5 && r.compare(r.size() - 5, 5, ":done") == 0;
                if (!r.empty() && r.rfind("swing:0", 0) != 0) fprintf(stderr, "[swing] %s at frame %llu\n", r.c_str(), (unsigned long long)f);
            }
        }
        // The level being played, for achievements.cpp: _current_level is "area_01", or nil in the menus.
        {
            static std::atomic<uint64_t> nextLevel{ 60 };
            uint64_t due = nextLevel.load();
            if (f >= due && nextLevel.compare_exchange_strong(due, f + 30)) {
                std::string r;
                lua_run_here(ctx, base, "local l = managers and managers.level if type(l) ~= 'table' then return '?' end return 'at:' .. tostring(rawget(l, '_current_level') or '')", nullptr, &r);
                if (r.rfind("at:", 0) == 0) {
                    const std::string n = r.substr(3);
                    ach_level(n.empty() ? "" : n.rfind("area_", 0) == 0 && atoi(n.c_str() + 5) > 0 ? "Area " + std::to_string(atoi(n.c_str() + 5)) : n);
                }
            }
        }
        // Database page tab (bundle_overlay.cpp leaves out BC Trailer, the website link and the BC Retro Outfit entry, so the page has 9 entries). The
        // game's MenuNode.init_btns only makes page tabs ("01-10", "11-12") for more than _MAX_BTNS_VISIBLE (10) entries, so 9 would show no tab at all.
        // This gives the Database page its single tab, "01-09", made the same way as the game's own first tab. Checked every 10 frames: the game can
        // rebuild its Lua state.
        {
            static std::atomic<uint64_t> nextDb{ 10 };
            uint64_t due = nextDb.load();
            if (f >= due && nextDb.compare_exchange_strong(due, f + 10)) {
                static const char* const kDbTabLua =
                    "local MN = rawget(_G, 'MenuNode') "
                    "if type(MN) ~= 'table' or rawget(MN, 'bcr_db_tab') or type(rawget(MN, 'init_btns')) ~= 'function' then return nil end "
                    "local orig = rawget(MN, 'init_btns') rawset(MN, 'bcr_db_tab', orig) "
                    "rawset(MN, 'init_btns', function(self, ...) "
                      "local r = { orig(self, ...) } "
                      "local nd = self._node_data "
                      "if type(nd) == 'table' and nd.name == 'database' and type(self._top_btns) == 'table' and #self._top_btns == 0 and type(self._btns) == 'table' and #self._btns > 0 then "
                        "local n = #self._btns "
                        "local text = '01-' .. (n < 10 and ('0' .. tostring(n)) or tostring(n)) "
                        "local st = self._static_top_btns "
                        "local x = (type(st) == 'table' and #st > 0) and 150 or 10 "
                        "table.insert(self._top_btns, rawget(_G, 'MenuTopButton'):new(self._menu, self._header_text_panel, rawget(_G, 'Vector3')(x, 25, 0), text)) "
                        "self._active_top_btn = 1 "
                        "self._top_btns[1]:set_active(true) "
                      "end "
                      "return unpack(r) "
                    "end) "
                    "return 'Database tab patch installed'";
                std::string r;
                lua_run_here(ctx, base, kDbTabLua, nullptr, &r);
                if (!r.empty()) fprintf(stderr, "[menu] %s at frame %llu\n", r.c_str(), (unsigned long long)f);
            }
        }
        // God mode, for testing (never in versus, where every player would become unhittable): the developers' own flag. Damage._god_mode on the player's unit makes it ignore damage, and Player:die with it set moves the
        // player back to the last solid ground (falls, water) instead of dying. Lives are held at 5 or more, so the game never ends. BCR1_GODMODE, or the
        // "god" setting (settings.cpp). Applied about once a second, so a new player or level is covered within a second.
        if (settings_god_mode()) {
            static std::atomic<uint64_t> nextGod{ 120 };
            uint64_t due = nextGod.load();
            if (f >= due && nextGod.compare_exchange_strong(due, f + 60)) {
                static const char* const kGodLua =
                    "local pm = managers and managers.player "
                    "if not pm then return nil end "
                    // versus (death_match): leave everyone mortal, or no one can hit anyone; also take back a flag set before the match started
                    // A player's unit is destroyed when they die (versus, co-op) while _players still holds it, and calling into a destroyed unit
                    // crashes the engine (a null object at 824CE868), so every unit is checked with the game's own alive() first.
                    "local function unit_of(e) local u = type(e) == 'table' and e.unit if u and alive(u) then return u end return nil end "
                    "if managers.game and managers.game._mode == 'death_match' then "
                      "if not rawget(pm, 'bcr_dm_cleared') then "
                        "for _, e in pairs(pm._players or {}) do local u = unit_of(e) local d = u and u:damage() if d and d._god_mode then d._god_mode = false end end "
                        "rawset(pm, 'bcr_dm_cleared', true) "
                      "end "
                      "return nil "
                    "end "
                    "rawset(pm, 'bcr_dm_cleared', nil) "
                    "if type(pm._player_lives) == 'number' and pm._player_lives < 5 then pm._player_lives = 5 end "
                    "local n = 0 "
                    "for _, e in pairs(pm._players or {}) do "
                      "local u = unit_of(e) "
                      "local d = u and u:damage() "
                      "if d and not d._god_mode then d._god_mode = true n = n + 1 end "
                    "end "
                    "if n > 0 then return 'god mode on for ' .. n .. ' player(s)' end return nil";
                std::string r;
                lua_run_here(ctx, base, kGodLua, nullptr, &r);
                if (!r.empty()) fprintf(stderr, "[god] %s at frame %llu\n", r.c_str(), (unsigned long long)f);
            }
        }
        static const std::string kRunText = [] {                            // BCR1_LUARUN=<lua>, or BCR1_LUARUNFILE=<file holding the lua>
            if (const char* e = getenv("BCR1_LUARUN")) return std::string(e);
            std::string t;
            if (const char* p = getenv("BCR1_LUARUNFILE")) if (FILE* fl = fopen(p, "rb")) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, fl)) > 0) t.append(b, n); fclose(fl); }
            return t;
        }();
        static const char* const kRun = kRunText.empty() ? nullptr : kRunText.c_str();
        if (kRun) {   // about once a second, while this thread is already inside Lua
            static const uint64_t kEvery = getenv("BCR1_LUAEVERY") ? _atoi64(getenv("BCR1_LUAEVERY")) : 60;
            static std::atomic<uint64_t> nextFrame{ 300 };
            uint64_t due = nextFrame.load();
            if (f >= due && nextFrame.compare_exchange_strong(due, f + kEvery)) lua_run_here(ctx, base, kRun, "test", nullptr);
        }
    }
    __imp__sub_826C21C8(ctx, base);
}

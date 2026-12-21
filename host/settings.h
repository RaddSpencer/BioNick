// Player-facing settings: bcr1.ini beside the saves folder, and the bridge to the in-game PC Settings menu.
#pragma once
#include <cstdint>
#include <string>

// Reads bcr1.ini and turns what it holds into the BCR1_* switches the renderer reads at start-up. A switch already set in the environment wins, so tests can still override.
// Must run before the renderer's start-up code reads the environment.
void settings_apply_to_env();

// The Lua that builds the PC Settings menu in the game's own state, and the small poll that collects changes. Both run on the game's Lua thread.
std::string settings_install_lua();
std::string settings_poll_lua();
void settings_splash_menu_ready();        // the title screen is live: stop pressing a button to skip the splash screens

// What the menu queued, as "key=value;key=value". Applies each change and saves the file.
void settings_apply_from_lua(const std::string& changes);

// Press-to-remap on the Controls screen. While an action row is selected the menu names it here ("b_jump"); the pad filter then hides the buttons that can be
// assigned from the game and records the first one pressed, which the next menu poll turns into a swap. Takes a guest XINPUT_STATE; call it before anything
// else reads the state.
void settings_capture_filter(uint8_t* state);
bool settings_capture_active();

// The Lua the host runs in the game's state this frame (empty for none) and how many frames until the next chance; then what that chunk returned.
std::string settings_lua_chunk(uint64_t frame, unsigned& every);
void settings_lua_result(const std::string& r);
// God mode for the player: the "god" setting or BCR1_GODMODE.
bool settings_god_mode();
bool settings_tu1();        // Title Update #1 behaviour on (tu1.cpp)
bool settings_swing_bcr2(); // BCR1_SWING=bcr2: Rearmed 2's swing controls (swing.cpp), development only
uint32_t settings_xlanguage(); // Xbox 360 console language for XGetLanguage: the Language setting, or with auto the Windows language if the game has it, else English
std::string settings_language_name(); // the same language as the engine names it ("english", "french", ...): its text folders are local/<name>/

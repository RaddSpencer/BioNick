<p align="center"><img src="docs/images/bio-nick-logo.png" alt="Bio Nick" width="420"></p>

# Bio Nick release notes

## 1.1.2

Better speed on laptops, and on 16:10 and ultrawide screens.

### Fixed

- **Laptops with two graphics chips:** the game now asks for the fast graphics card. Before, it could run on the slower one built into the processor.
- **16:10 and ultrawide screens:** with *Internal Resolution* on Auto, the game no longer draws more pixels than the picture needs. At 2560x1600 it now draws at 1440p instead of 4K.

### Good to know

- The log now lists your graphics cards and which one the game uses. To record one, start `bcr1.exe --log`; it's saved in the `_debug_logs` folder.
- If the game is still slow, set *Internal Resolution* to 720p and restart.
- **Updating:** copy the new files over the old ones. Your unpacked game, saves and `bcr1.ini` stay.

### Download

`BioNick-v1.1.2-Windows-x64.zip`: unzip anywhere and run `bcr1.exe`, or install it from RecompLauncher.

## 1.1.1

A sharp picture on displays that use Windows scaling, such as most 4K TVs and laptops.

### Fixed

- **Blurry or 720p picture on scaled displays:** full screen now uses all of your display's pixels. Before, Windows gave the game a smaller screen size and stretched the picture. At 300% scaling, a 4K screen was only 720p.
- **Window size:** the default window grows with your Windows scaling, so it isn't tiny on a 4K screen. It also adjusts when you move it to a display with other scaling. A size you pick yourself, such as 1440p, is now in real pixels, so it can look smaller than before on a scaled display.

### Good to know

- If you set *Override high DPI scaling behavior* on `bcr1.exe` to get around this, you no longer need it.
- **Updating:** copy the new files over the old ones. Your unpacked game, saves and `bcr1.ini` stay.
- If the game runs slowly on an older graphics card, set *Internal Resolution* to 720p and restart.

### Download

`BioNick-v1.1.1-Windows-x64.zip`: unzip anywhere and run `bcr1.exe`, or install it from RecompLauncher.

## 1.1

RecompLauncher support with easy setup, and the game's own achievements.

### New

- **RecompLauncher:** [RecompLauncher](https://recomplauncher.com) can install the game and set it up from your own copy of the game file, with no separate setup window.
  - Your settings show on the game's page.
  - Your saves are backed up.
  - There are buttons for the saves, screenshots and logs folders.
- **Achievements** through RecompLauncher: the Xbox 360 game's own 12. They count as Casual instead of Ranked once God Mode has been on.
- **Where files are kept:** started from RecompLauncher, everything the game writes is in the `recompdata` folder of its install. Started on its own, it uses its own folder, as before.
- **Icon and version details** on `bcr1.exe`, and a list of checksums (`SHA256SUMS.txt`) in the download.

### Changed

- **Swing Controls** is gone from the options. *Rearmed 2 (beta)* isn't finished, so the game always uses its own (*Classic*) controls. If you had chosen the beta, you're back on Classic.

### Good to know

- Version 1.0 didn't record achievements, so ones you earned in it have to be earned again.
- **Updating from 1.0:** copy the new files over the old ones. Your unpacked game, saves and `bcr1.ini` stay.
- `bcr1.exe` isn't digitally signed, so Windows or your antivirus may warn about it the first time. See *Windows or antivirus warnings* in the README.

### Known issues

- Online play (Xbox Live) is not available.
- Local co-op and local multiplayer have had little testing so far.

### Download

`BioNick-v1.1-Windows-x64.zip`: unzip anywhere and run `bcr1.exe`, or install it from RecompLauncher.

## 1.0

The first full release of Bio Nick, a native Windows port of *Bionic Commando Rearmed* (Xbox 360 XBLA). You supply your own copy of the game file; the README explains how.

### The game

- The game runs natively on Windows, with saving and loading.
- Direct3D 11 renderer, with internal resolution up to 4x (2880p), a separate window size, texture filtering up to 16x anisotropic, FXAA and a gamma setting.
- 60 fps with VSync, or variable-refresh pacing with VSync off.
- Full sound and music, including the game's XMA audio.
- Six languages: English, French, German, Spanish, Italian and Japanese (Help & Options > Settings > Language).

### Title Update #1, built in

The port plays like the game's official Title Update #1 without needing the update file:
- **Easy and Medium:**
  - Unlimited lives.
  - Hazards put you back on solid ground instead of costing a life.
  - The arm can be let out while hanging or swinging.
  - Wall hits turn your swing around.
  - Destructible cave walls are swapped for the static versions the update uses.
  - The last part of the final level is skipped.
- **Every difficulty:** the update's music, challenge room, hazard and text fixes.

Set `update=off` in `bcr1.ini` to play the original release instead.

### Controls

- **Controllers:** up to four, each the next player as it connects.
  - Xbox-style controllers, with rumble.
  - PlayStation and Switch controllers, arcade sticks and USB adapters, through DirectInput. No extra files are needed.
- **Controls page:** a button for each action, button pictures in Xbox, PlayStation or Switch style, Swap Confirm & Cancel, and Reset Buttons.
- **Keyboard and mouse** stand-ins for every pad button.
- **Swing Controls:** Classic, or *Rearmed 2 (beta)* for Rearmed 2's hang-and-swing controls.

### Other options

- **God Mode**, for exploring or practice.
- **Settings in-game:** everything is set from Help & Options and saved to `bcr1.ini`.
- **Menus:** Xbox Live entries (Leaderboards, Achievements) are hidden. The Database leaves out the trailer, the website link and the BC Retro Outfit entry.

### Known issues

- Online play (Xbox Live) is not available.
- Local co-op and local multiplayer have had little testing so far.
- *Rearmed 2 (beta)* swing controls are still being refined.

### Download

`BioNick-1.0.zip`: unzip anywhere and run `bcr1.exe`.

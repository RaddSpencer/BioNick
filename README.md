# Bio Nick

<p align="center"><img src="docs/images/bio-nick-logo.png" alt="Bio Nick" width="520"></p>

<p align="center"><a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a></p>

Bio Nick is a native Windows port of *Bionic Commando Rearmed* (Xbox 360 XBLA). The game's Xbox 360 code is statically recompiled to x64 Windows code and runs on a Direct3D 11 renderer, with the original game's assets, which you supply yourself. It shares its runtime with Bio Nick 2, the port of *Bionic Commando Rearmed 2*.

What's in each release is listed in [RELEASE_NOTES.md](RELEASE_NOTES.md).

## Requirements

- Windows 10 or 11, 64-bit, with a Direct3D 11 capable GPU. No Visual C++ redistributable is needed.
- Your own copy of the game file: the XBLA release of Bionic Commando Rearmed (title ID 584108F1). It is usually named `15E5ACDFE8CD19D92CC652A1943A10300BAC211A58`, has no extension, and is about 224 MB. Its checksums are:

  | Hash | Value |
  |---|---|
  | SHA-256 | `b779992165616609860c8e555055389ae3389aa8aa3af7084ed29364c8c9fabb` |
  | SHA-1 | `cee12468a01604ed6b7a38dc8940270e26d0a91c` |
  | MD5 | `bd927e68c8ca611c4c922d132d2c1074` |
  | CRC32 | `fea959a9` |
  | Size | 223,723,520 bytes |

- A controller is recommended; keyboard and mouse also work (see *Keys*).

## First run

Run `bcr1.exe`. If the game has not been unpacked yet, you will be asked to browse for the file above. It is checked against the SHA-256, unpacked into a `game` folder beside the exe, and you are then offered to start the game. The first start compiles the game's shaders, which takes a short while. Later runs go straight to the game, and the original file is no longer needed.

### Windows or antivirus warnings

`bcr1.exe` isn't digitally signed, so Windows may say "Windows protected your PC" the first time: choose *More info*, then *Run anyway*. Some antivirus programs hold or flag new unsigned programs too. Download Bio Nick only from [its releases page](https://github.com/RaddSpencer/BioNick/releases) or through RecompLauncher. `SHA256SUMS.txt` in the zip lists the checksum of every file, and the release notes give the zip's own. If your antivirus still flags it, please report it to them as a false positive.

### Files created next to `bcr1.exe`

| Path | Contents |
|---|---|
| `game\` | The unpacked game (`basefile.bin`, `extracted_out\`) |
| `saves\` | Your save data |
| `bcr1.ini` | Settings, written by the in-game menus |
| `shadercache\` | Compiled shaders |
| `screenshots\` | F12 screenshots (PNG) |
| `achievements\` | The achievements you've earned |
| `_debug_logs\`, `_debug_capture\` | Only with `--log` |

Keep `assets\`, `shader_manifest.txt` and the three FFmpeg DLLs (`avcodec-62.dll`, `avutil-60.dll`, `swresample-6.dll`) beside the exe.

### Playing through RecompLauncher

[RecompLauncher](https://recomplauncher.com) can install Bio Nick and set it up for you: pick your copy of the game file, and it is checked and unpacked for you (with the `--prepare` step below), and your settings show on the game's page. When the launcher starts the game, everything it writes goes in the launcher's `recompdata` folder inside the game's folder instead of beside the exe: `game\`, `saves\`, `bcr1.ini`, `screenshots\`, the logs, and the compiled shaders (in `cache\shadercache\`). Saves from a copy you already play outside the launcher aren't moved there: to keep playing them in the launcher, copy your `saves` folder (and `bcr1.ini`) into `recompdata` once.

From the launcher's big-picture mode the game always starts full screen. If the game crashes, a report is saved in `_debug_logs\`, which the launcher can open.

### Achievements

Started from RecompLauncher, Bio Nick has the Xbox 360 game's own 12 achievements: the launcher shows each one as you earn it. They count as Casual instead of Ranked once God Mode has been on, until you restart the game, and when they come from what a loaded save already holds.

What you've earned is also kept in `achievements\584108F1.toml`. Without the launcher the game keeps that file too, but shows nothing when you earn one. Earlier versions didn't record achievements, so ones you earned in them have to be earned again.

## Controllers

- **Up to four controllers.** Each one becomes the next player as it connects, and keeps that player until it is unplugged.
- **Xbox-style (XInput) controllers** work as on the console, with rumble.
- **Other controllers** (PlayStation, Switch, arcade sticks, USB adapters for older pads) work through DirectInput, which is part of Windows. There's no rumble on these. Their buttons are read by position: bottom face button A, right B, left X, top Y, then the shoulders, triggers, Back/Start and stick clicks. The d-pad (hat) and both sticks work too.
- **Players:** Xbox-style controllers come first, then the others in the order they were connected.
- **One controller showing as two:** tools that make a virtual Xbox controller from a PlayStation controller (Steam Input, DS4Windows) leave the real one visible too. Hide it (for example with HidHide) or turn the tool off.

## Keys

| Key | Action |
|---|---|
| F12 | Save a screenshot to `screenshots\` |
| F11 or Alt+Enter | Toggle windowed and borderless fullscreen |
| F9 | Only with `--log`: save the last 3 seconds of frames and draw lists to `_debug_capture\f9_<frame>\` |

Keyboard stand-ins for pad buttons: `Right Shift` A, `Space` B, `Numpad 0` X, `E` Y, `Page Down` / `Page Up` RB / LB, `Delete` LT, `Numpad 1` RT, `End` right stick click. In menus: arrow keys or W/A/S/D, Enter to confirm, Esc or Backspace to go back. The keys can be changed in `bcr1.ini` (`k_` entries).

## In-game options

**Help & Options > Settings**, below the game's own sound settings:

| Option | What it does |
|---|---|
| Display | Window or borderless |
| Render Scale (restart) | The game's internal resolution: Auto, or 1x to 4x of 720p |
| Window Size (restart) | The size of the picture on screen: Auto, 720p, 1080p, 1440p or 2160p |
| VSync (restart) | On, or Off for variable-refresh displays |
| Filtering | Texture filtering: game default, bilinear, trilinear or anisotropic 2x to 16x |
| Antialiasing | Off, FXAA or FXAA High |
| Gamma | 50% to 150% |
| Show FPS | The frame rate in the top-right corner |
| God Mode | The player ignores damage, comes back on solid ground after a fall, and never runs out of lives (not in versus matches) |
| Language (restart) | Auto (Windows), English, French, German, Spanish, Italian or Japanese. *Auto* uses your Windows display language if the game has it, and English otherwise |

Options marked *restart* take effect after a restart. When you leave the page after changing one, the game offers to restart, and a *Restart to Apply* row appears on the page.

**Help & Options > Controls** (for each controller): the button for each action (Fire, Bionic Arm, Grenade, Block, Next and Previous Weapon, Inventory), Button Labels (Xbox, PlayStation or Switch button pictures), Swap Confirm & Cancel, and Reset Buttons.

Leaderboards and other Xbox Live features aren't available in this port. Achievements show in RecompLauncher (see *Achievements*), so the menu entries for both are hidden. The Database leaves out the trailer, the website link and the BC Retro Outfit entry.

## Title Update #1

The port plays like the game's official Title Update #1 (version 1.1.0) without needing the update file. Its changes are reproduced in the port's own code:

- **Easy and Medium:**
  - Lives never run out.
  - A fall, spikes or other hazards put you back on the last solid ground with your health, briefly invincible.
  - The bionic arm can be let out with the Block button while hanging or swinging.
  - Swinging into a wall turns you around instead of knocking you off.
  - Destructible cave walls are swapped for the static versions the update uses, when the level loads.
  - The last part of the final level is skipped.
  - Each difficulty button describes its difficulty.
- **Every difficulty:**
  - Helicopter boss and ending music fixes.
  - Challenge room terminals open reliably.
  - Electric plates keep their starting state.
  - Vertical electric beams push you back the way you came.
  - A few text fixes (Polish button prompts, German menu).

Set `update=off` in `bcr1.ini` for the original release's behaviour.

## Command line

```
bcr1.exe [--log]
bcr1.exe --extract <package file> <output folder>
bcr1.exe --prepare [--game=<package file>]
bcr1.exe [--log] <basefile.bin> <game content folder>
```

| Option | Meaning |
|---|---|
| *(no arguments)* | Normal start. Uses the `game` folder next to the exe, running the first-run setup if it is missing. |
| `--log` | Turn on logging, to `_debug_logs\bcr1_<date>_<time>.log` beside the exe. Also records used shaders into `shader_manifest.txt` and enables the F9 capture. |
| `--extract <package> <outdir>` | Unpack the game from the package without starting it. Writes `<outdir>\basefile.bin` and `<outdir>\extracted_out\`. Exit code 0 on success, 1 on failure, 2 for bad usage, 3 if the unpacked program image is not the one this build was made for. |
| `--prepare [--game=<package>]` | RecompLauncher's setup step, with no window: checks the package and unpacks it into the `game` folder, printing `progress <0..1> <text>` lines, or `wrong-input game <reason>` for a file that isn't the right one. Prints `progress 1 Already built` and exits with 0 when the game is already unpacked, so it doesn't need the package again. Exit code 0 on success. |
| `<basefile.bin> <content folder>` | Advanced: start with files in other locations. |
| `RECOMPLAUNCHER_DATA` | Environment variable set by RecompLauncher: where the game writes everything (see *Playing through RecompLauncher*). Without it, nothing changes. |

Started by RecompLauncher, the game exits with code 3 after a crash and 4 when its files aren't set up, with no message boxes.

### `bcr1.ini`

Normally edited through the in-game menus; you can also edit it by hand while the game is closed.

| Key | Values (default first) |
|---|---|
| `display` | `window`, `borderless` |
| `scale` | `auto`, `1`, `2`, `3`, `4` |
| `outres` | `auto`, `720`, `1080`, `1440`, `2160` |
| `vsync` | `on`, `off` |
| `filter` | `default`, `bilinear`, `trilinear`, `aniso2`, `aniso4`, `aniso8`, `aniso16` |
| `aa` | `off`, `fxaa`, `fxaahigh` |
| `gamma` | `100` (50 to 150, percent) |
| `fps`, `god`, `nojump`, `skipsplash`, `swapconfirm` | `off`, `on` (`nojump` turns jumping off; `skipsplash` goes straight to the title screen) |
| `buttons` | `xbox`, `playstation`, `switch` |
| `update` | `on`, `off`: play like Title Update #1 (above), or like the original release |
| `language` | `auto`, `english`, `french`, `german`, `spanish`, `italian`, `japanese` |
| `p_<action>` | The pad button for `fire`, `arm`, `grenade`, `block`, `next`, `prev`, `inventory`: `a b x y lb rb lt rt back` |
| `k_<key>` | The key or mouse button standing in for a pad button, such as `key_space` or `mouse_left` |

## Known issues and limits

- Online play (Xbox Live) is not available.
- Local co-op and local multiplayer use the game's own split screen, and have had little testing so far.
- Around splash effects, the depth-of-field blur can leave a sharp edge. The original game does the same.

## Building

The recompiled code is generated from your own copy of the game; none of it is in this repository.

```
host\build\bcr1_extract.exe <package file> C:\dev\bcr1\game
python tools\xexinfo.py private\default.xex private\image.bin private\imports.txt game\basefile.bin
C:\dev\XenonRecomp\out\XenonRecomp\XenonRecomp.exe config.toml C:\dev\XenonRecomp\XenonUtils\ppc_context.h
python tools\gen_imports.py
host\build.cmd                 (development, host\build)
host\build_release.cmd         (release, static C runtime, host\build_release)
tools\make_release.cmd         (release folder and zip in release\; the version is in host\version.h)
```

`private\default.xex` is `game\extracted_out\default.xex`. XenonRecomp needs the additions made for this game: `vandc`/`vnor`, and switch tables indexed on 32 bits. `thirdparty\ffmpeg` holds an FFmpeg LGPL shared build (headers, import libraries, DLLs) for the XMA audio decoder. Development notes, debug switches (`BCR1_*`) and tools are described in the source comments; `host\pilot.cmd` records a play session (`BCR1_INPUTREC`) that `BCR1_INPUTPLAY` replays.

## Third-party software

FFmpeg (libavcodec, libavutil, libswresample), LGPL 2.1 or later, used as unmodified shared libraries for decoding the game's XMA audio. Its license is in `FFMPEG-LICENSE.txt`.

[Recomp Achievements](https://github.com/elripalda/RecompAchievements) (Recomp Achievements License 1.0) by Ripalda: the connection to RecompLauncher for achievements, with [rcheevos](https://github.com/RetroAchievements/rcheevos) and [cJSON](https://github.com/DaveGamble/cJSON) (both MIT). The licenses are in `licenses\`.

## AI Disclosure

AI coding tools were used in developing and debugging this port. The focus has been on matching the original game as closely as possible, comparing against hardware and emulated references.

The project uses the original game assets from the player's own Xbox 360 copy. No original game files are included, and the game's code is not distributed in its original form.

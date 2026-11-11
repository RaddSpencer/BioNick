# Bio Nick

Bio Nick is a native Windows port of *Bionic Commando Rearmed* (Xbox 360 XBLA). The game's Xbox 360 code is statically recompiled to x64 Windows code and runs on a Direct3D 11 renderer, with the original game's assets, which you supply yourself. It shares its runtime with Bio Nick 2, the port of *Bionic Commando Rearmed 2*.

## Requirements

- Windows 10 or 11, 64-bit, with a Direct3D 11 capable GPU. No Visual C++ redistributable is needed.
- Your own copy of the game file: the XBLA release of Bionic Commando Rearmed (title ID 584108F1). It is usually named `15E5ACDFE8CD19D92CC652A1943A10300BAC211A58`, has no extension, and is about 224 MB. Its checksums are:

  | Hash | Value |
  |---|---|
  | SHA-256 | `b779992165616609860c8e555055389ae3389aa8aa3af7084ed29364c8c9fabb` |
  | SHA-1 | `cee12468a01604ed6b7a38dc8940270e26d0a91c` |
  | MD5 | `bd927e68c8ca611c4c922d132d2c1074` |

- A controller is recommended. Up to four can be used: Xbox-style (XInput) pads, and through SDL3 most others (PlayStation, Switch, USB adapters for older pads). Each pad becomes the next player as it connects. Keyboard input works as stand-in pad buttons for player 1 (see *Keys*).

## First run

Run `bcr1.exe`. If the game has not been unpacked yet, you will be asked to browse for the file above. It is checked against the SHA-256, unpacked into a `game` folder beside the exe, and you are then offered to start the game. The first start compiles the game's shaders, which takes a short while. Later runs go straight to the game, and the original file is no longer needed.

### Files created next to `bcr1.exe`

| Path | Contents |
|---|---|
| `game\` | The unpacked game (`basefile.bin`, `extracted_out\`) |
| `saves\` | Your save data |
| `bcr1.ini` | Settings, written by the in-game menu |
| `shadercache\` | Compiled shaders |
| `screenshots\` | F12 screenshots (PNG) |
| `_debug_logs\`, `_debug_capture\` | Only with `--log` |

Keep `assets\`, `shader_manifest.txt`, `SDL3.dll` and the three FFmpeg DLLs (`avcodec-62.dll`, `avutil-60.dll`, `swresample-6.dll`) beside the exe.

## Keys

| Key | Action |
|---|---|
| F12 | Save a screenshot to `screenshots\` |
| F11 or Alt+Enter | Toggle windowed and borderless fullscreen |
| F9 | Only with `--log`: save the last 3 seconds of frames and draw lists to `_debug_capture\f9_<frame>\` |

Keyboard stand-ins for pad buttons: `Right Shift` A, `Space` B, `Numpad 0` X, `E` Y, `Page Down` / `Page Up` RB / LB, `Delete` LT, `Numpad 1` RT, `End` right stick click. In menus: arrow keys or W/A/S/D, Enter to confirm, Esc or Backspace to go back. The keys can be changed in `bcr1.ini` (`k_` entries).

## In-game options (Help & Options > Settings)

Below the game's own sound settings: Display (window or borderless), Render Scale, Window Size, VSync, Filtering, Antialiasing, Gamma, Show FPS and God Mode. Render Scale, Window Size and VSync need a restart: after changing one, a "Restart Now" row appears at the bottom of the page, and choosing Yes restarts the game. God Mode makes the player ignore damage, returns them to solid ground after a fall instead of dying, and keeps lives from running out (not in versus matches). Achievements and Leaderboards are not available in this port.

## Command line

```
bcr1.exe [--log]
bcr1.exe --extract <package file> <output folder>
bcr1.exe [--log] <basefile.bin> <game content folder>
```

| Option | Meaning |
|---|---|
| *(no arguments)* | Normal start. Uses the `game` folder next to the exe, running the first-run setup if it is missing. |
| `--log` | Turn on logging, to `_debug_logs\bcr1_<date>_<time>.log` beside the exe. Also records used shaders into `shader_manifest.txt` and enables the F9 capture. |
| `--extract <package> <outdir>` | Unpack the game from the package without starting it. Writes `<outdir>\basefile.bin` and `<outdir>\extracted_out\`. Exit code 0 on success, 1 on failure, 2 for bad usage, 3 if the unpacked program image is not the one this build was made for. |
| `<basefile.bin> <content folder>` | Advanced: start with files in other locations. |

### `bcr1.ini`

| Key | Values (default first) |
|---|---|
| `display` | `window`, `borderless` |
| `scale` | `auto`, `1`, `2`, `3`, `4` |
| `outres` | `auto`, `720`, `1080`, `1440`, `2160` |
| `vsync` | `on`, `off` |
| `filter` | `default`, `bilinear`, `trilinear`, `aniso2`, `aniso4`, `aniso8`, `aniso16` |
| `aa` | `off`, `fxaa`, `fxaahigh` |
| `fps`, `god` | `off`, `on` |
| `gamma` | `100` (50 to 150, percent) |
| `update` | `on`, `off`: play like the game's Title Update #1 (below), or like the original release |

## Title Update #1

The port plays like the game's official Title Update #1 (version 1.1.0) without needing the update file. Its changes are reproduced in the port's own code:

- Easy and Medium: unlimited lives; a fall, spikes or other hazards put you back on the last solid ground with your health, briefly invincible; the bionic arm can be let out with the Block button while hanging or swinging; swinging into a wall turns you around instead of knocking you off; some destructible walls are solid; the last part of the final level is skipped. Each difficulty button describes its difficulty.
- Every difficulty: helicopter boss and ending music fixes, challenge room terminals open reliably, electric plates keep their starting state, vertical electric beams push you back the way you came, and a few text fixes (Polish button prompts, German menu).

Set `update=off` in `bcr1.ini` for the original release's behaviour.

## Known issues and limits

- Online play (Xbox Live) is not available. Local co-op and local multiplayer use the game's own split screen and have not been tested yet.

## Building

The recompiled code is generated from your own copy of the game; none of it is in this repository.

```
host\build\bcr1_extract.exe <package file> C:\dev\bcr1\game
python tools\xexinfo.py private\default.xex private\image.bin private\imports.txt game\basefile.bin
C:\dev\XenonRecomp\out\XenonRecomp\XenonRecomp.exe config.toml C:\dev\XenonRecomp\XenonUtils\ppc_context.h
python tools\gen_imports.py
host\build.cmd                 (development, host\build)
host\build_release.cmd         (release, static C runtime, host\build_release)
tools\make_release.cmd         (release folder and zip in release\)
```

`private\default.xex` is `game\extracted_out\default.xex`. XenonRecomp needs the additions made for this game: `vandc`/`vnor`, and switch tables indexed on 32 bits. `thirdparty\ffmpeg` holds an FFmpeg LGPL shared build (headers, import libraries, DLLs) for the XMA audio decoder. Development notes, debug switches (`BCR1_*`) and tools are described in the source comments; `host\pilot.cmd` records a play session (`BCR1_INPUTREC`) that `BCR1_INPUTPLAY` replays.

## Third-party software

FFmpeg (libavcodec, libavutil, libswresample), LGPL 2.1 or later, used as unmodified shared libraries for decoding the game's XMA audio. Its license is in `FFMPEG-LICENSE.txt`.

SDL 3 (zlib license), for controllers that aren't Xbox-style. Its license is in `SDL3-LICENSE.txt`.

## AI Disclosure

AI coding tools were used in developing and debugging this port. The focus has been on matching the original game as closely as possible, comparing against hardware and emulated references.

The project uses the original game assets from the player's own Xbox 360 copy. No original game files are included, and the game's code is not distributed in its original form.

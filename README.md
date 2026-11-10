# Bio Nick

Bio Nick is a native Windows port of *Bionic Commando Rearmed* (Xbox 360 XBLA, title 584108F1). The game's Xbox 360 code is statically recompiled to x64 with XenonRecomp and runs on the host from the Bio Nick 2 project (the *Bionic Commando Rearmed 2* port), including its Direct3D 11 renderer. The game's assets are not included: you supply your own copy.

Work in progress. Boots through the intro to the title, creates and loads its save, and loads the first level. See *State* below.

## Layout

| Path | Contents |
|---|---|
| `config.toml`, `switch_tables.toml` | XenonRecomp configuration and jump tables |
| `host\` | The runtime: kernel and XAM imports (`imports.cpp`, `kstring.cpp`), PM4 and the D3D11 renderer (`gpu.cpp`), audio (`audio.cpp`, `xma.cpp`), game hooks (`hooks.cpp`), settings, input, extractor |
| `tools\` | Analysis and data tools (Python 3) |
| `game\` | The unpacked game (not in git) |
| `private\` | `default.xex`, the flat image and analysis output (not in git) |
| `ppc\` | Generated C++ (not in git) |
| `thirdparty\ffmpeg` | FFmpeg LGPL shared build: headers, import libraries and three DLLs, for the XMA decoder (not in git) |

## Regenerating and building

```
host\build\bcr1_extract.exe <package file> C:\dev\bcr1\game
python tools\xexinfo.py private\default.xex private\image.bin private\imports.txt game\basefile.bin
C:\dev\XenonRecomp\out\XenonRecomp\XenonRecomp.exe config.toml C:\dev\XenonRecomp\XenonUtils\ppc_context.h
python tools\gen_imports.py
host\build.cmd
```

`private\default.xex` is `game\extracted_out\default.xex`. XenonRecomp needs the additions made for this game: `vandc`/`vnor`, and switch tables indexed on 32 bits. Run Python tools with `-I`.

## Running

```
host\build\bcr1.exe --log C:\dev\bcr1\game\basefile.bin C:\dev\bcr1\game\extracted_out
```

The log goes to `host\_debug_logs` (or `BCR1_LOGFILE`). Saves go to `host\saves`. The debug switches are BCR2's with a `BCR1_` prefix: `BCR1_SHOTDIR` + `BCR1_SHOTEVERY`, `BCR1_DUMPFRAME`, `BCR1_PROBE`, `BCR1_AUTOINPUT`, `BCR1_LUATRACE`, `BCR1_LUARUN`, `BCR1_AUDIODUMP` and the rest.

## State

Working: boot, intro, title, save creation and loading, main menu, briefings, level loading, 60 fps display-locked pacing, sound output (XAudio mix). Not yet checked or done: player control in a level, XMA-decoded sounds, the in-game PC settings menu (BCR2's needs rewriting for this game's menus), packaging.

## AI Disclosure

AI coding tools were used in developing and debugging this port.

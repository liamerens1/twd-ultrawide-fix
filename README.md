# TWD Ultrawide Fix

Removes the black bars from **The Walking Dead: The Telltale Definitive Series** (Steam, Windows x64) on ultrawide monitors. The game then draws at your screen's real aspect ratio and shows more of the scene at the sides, without stretching (Hor+).

It's a small ASI mod that changes one byte of the game's code in memory each time the game starts. No game files are modified.

## Install

1. Open the game folder: in Steam, right-click the game → **Manage** → **Browse local files**. It's the folder containing `WDC.exe`.
2. Download the `TWDUltrawideFix` zip from the [latest release](https://github.com/liamerens1/twd-ultrawide-fix/releases/latest).
3. Download [dinput8-x64.zip](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/download/x64-latest/dinput8-x64.zip) from [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) by ThirteenAG. Take the **x64** version, because the game is 64-bit.
4. Extract both zips and copy these three files next to `WDC.exe`:
   - `dinput8.dll`
   - `TWDUltrawideFix.asi`
   - `TWDUltrawideFix.ini`
5. Start the game from Steam.

## Uninstall

Delete those three files and `TWDUltrawideFix.log` from the game folder. To switch the fix off without removing it, set `Enabled=0` in `TWDUltrawideFix.ini` and restart the game.

## Troubleshooting

The mod writes `TWDUltrawideFix.log` next to the `.asi` on every launch. A good run looks like this (the base address changes each time):

```
TWD Ultrawide Fix v1.0.0
WDC.exe base: 0x00007FF6A1230000
.text: WDC.exe+1000, 12309838 bytes
Signature found after 16 ms (2 scans)
Match at WDC.exe+53E120
Patched WDC.exe+53E143: 74 -> EB (je -> jmp)
Patched before the first display setup
```

| What you see | What it means |
|---|---|
| No log file | The `.asi` never loaded. Check that `dinput8.dll` is the x64 version and sits next to `WDC.exe`, and that the folder is writable. |
| `Display was already set up` | The patch landed late. Press Alt+Enter twice to make the game rebuild the picture. |
| `Signature not found` | The game was probably updated and this code changed. Nothing was patched. |
| `More than one match` | The signature is ambiguous, so the mod refused to guess. Nothing was patched. |

## Build

You need Visual Studio 2022 or its [Build Tools](https://visualstudio.microsoft.com/downloads/), with **Desktop development with C++** including CMake. From a *Developer PowerShell for VS 2022*, in this folder:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The `.asi` and `.ini` end up in `build\Release\`.

The tests don't need the game. They check the scanner, then load the real `.asi` into a miniature stand-in `WDC.exe` that "decrypts" the same instructions after a delay.

## How it works

### The byte

The game has a screen-setup function that runs whenever the display is built: at startup, on Alt+Enter and on a resolution change. In simplified form:

```
cmp  byte ptr [aspect-lock flag], 0
...                                   ; store target aspect, width and height
je   past_the_bars                    ; 74 4B   jump only if the flag is 0
...                                   ; work out the 16:9 picture and its black bars
```

The flag is 1 by default, so the bars are always calculated. The mod changes `74` (`je`, jump if equal) to `EB` (`jmp`, always jump), and that maths never runs. Both instructions are two bytes long, opcode then distance, so a single byte is enough. No resolution is hard-coded, so it isn't tied to one monitor.

### Why not edit the exe?

`WDC.exe` is wrapped in SteamStub DRM: its code is encrypted on disk and decrypted in memory at startup. The bytes `74 4B` can't be found in the file, so the change has to happen while the game runs.

### How the mod gets in

`WDC.exe` uses `DINPUT8.dll`, a Windows DLL. Windows looks for it in the game's own folder before the system folder, so a `dinput8.dll` placed there is loaded instead. Ultimate ASI Loader is such a stand-in: it passes the real calls on to Windows and also loads every `.asi` file it finds. An `.asi` is just a renamed DLL.

### Finding the spot

Windows loads the game at a different address each launch (ASLR), and a game update can move the function. So the mod searches the code for the function's byte pattern instead of trusting a fixed address. Parts of the pattern that change with each build, such as the distances to global variables, are wildcards (`??`).

It repeats the search every 10 ms or so for up to 10 seconds, in case the code isn't decrypted yet. It patches only if there is exactly one match.

### How it was found

With Cheat Engine, by searching for the 16:9 ratio:

1. Scanning memory for the float `1.7777778` left four fixed addresses inside `WDC.exe`.
2. Changing them one at a time, then pressing Alt+Enter, showed that only `WDC.exe+FDEEF0` controlled the bars.
3. "Find out what accesses this address" led to the function at `WDC.exe+53E120`.
4. The first instruction there checks a flag. Setting it from 1 to 0 removed the bars at any resolution, and the `je` that depends on it became the patch target.

The raw notes and the cheat table are in [notes/](notes/).

## Source layout

| File | Purpose |
|---|---|
| `src/dllmain.cpp` | Entry point, waiting for decryption, the patch |
| `src/pattern_scan.*` | Pattern scanner, reusable for other games |
| `src/config.*`, `src/log.*` | Ini and log file |
| `tests/` | Scanner tests and the stand-in game |

## Licence

[MIT](LICENSE). Not affiliated with Telltale or Skybound. This repository contains no game files.

# TWD Ultrawide Mod — Notes

Game: The Walking Dead: The Telltale Definitive Series (Steam)
Goal: Remove the side black bars at 3440x1440 and get real Hor+ ultrawide (more view at the sides).
Current res (desktop + game): 2560x1080 → target aspect 2560 / 1080 = **2.3703704** (hex LE: `26 B4 17 40`)
Native panel 3440x1440 → 2.3888889 (hex LE: `8E E3 18 40`) — use this if switching res later
Original 16:9 aspect = **1.7777778** (hex, little-endian: `39 8E E3 3F`)

---

## Setup checklist
- [x] Cheat Engine installed (64-bit, skipped bundled offers)
- [x] HxD installed
- [x] Original game exe backed up to `backup\` (exe name: WDC.exe, 18.2 MB)
- [ ] Game version / build noted: ______
- [x] Launched at 2560x1080 fullscreen, black bars confirmed (16:9 pillarbox, ~1920px wide image centred; menus too)
- [ ] "Before" screenshot taken (location: ______)

## Scan log
| # | Scan type | Value | Results count | Notes |
|---|-----------|-------|---------------|-------|
| 1 | Float, exact | 1.7777778 | | |

## Candidate addresses
| Address | Original value | Changed to | What happened |
|---------|----------------|------------|---------------|
| | | | |

## The 4 static candidates (from scan, all in WDC.exe)
| # | Offset | Section | On disk | Hotkey | Effect |
|---|--------|---------|---------|--------|--------|
| 1 | WDC.exe+C1C840 | .rdata | 39 8E E3 3F (1.7778) @ file 0xC1B240 | F5 | nothing visible |
| 2 | WDC.exe+D3C560 | .rdata | 39 8E E3 3F (1.7778) @ file 0xD3AF60 | F6 | nothing visible |
| 3 | WDC.exe+F33810 | .data  | 39 8E E3 3F (1.7778) @ file 0xF31E10 | F7 | nothing visible |
| 4 | WDC.exe+FDEEF0 | .data (uninitialised / BSS) | not on disk, set at runtime | F8 | **controls the pillarbox** |

Viewport is only rebuilt on a display change: Alt+Enter (or res/fullscreen toggle) after changing values.
Cutscenes also go full width with #4 set wide.

## The winner
- Address: WDC.exe+FDEEF0 (#4) — needs confirming alone (F10, then F8, then Alt+Enter)
- Confirmed: #4 alone toggles the pillarbox (F8 + Alt+Enter). #1–#3 no visible effect.
- What writes it: nothing during a rebuild ("find what writes" stayed empty) — likely only set once at startup
- What reads it: `WDC.exe+53E127`  `F3 0F 10 0D C1 0D AA 00`  `movss xmm1,[rip+0xAA0DC1]` → loads #4 into xmm1, runs once per display rebuild (Alt+Enter)
- Function at WDC.exe+53E120 (screen setup, ecx=width, edx=height):
  - `53E120 cmp byte ptr [WDC.exe+FD6DA6],0` — aspect-lock flag
  - `53E127 movss xmm1,[FDEEF0]` / `53E12F movss [F33810],xmm1` — target aspect copied into #3
  - `53E137/53E13D` store width/height at FD6D94 / FD6D98
  - `53E143 je 53E190` (bytes `74 4B`) — flag 0 skips the pillarbox maths
- **BEST FIX: aspect-lock flag `WDC.exe+FD6DA6` (byte) 1 → 0, then Alt+Enter → bars gone at native aspect, #4 untouched.** Works for any resolution.
- Permanent options: patch `je` (74 4B) → `jmp` (EB 4B) at WDC.exe+53E143, or force flag to 0. .text is SteamStub-encrypted on disk → do it at runtime (DLL/ASI) or unpack with Steamless first.
- Debugger: default CE debugger crashed the game on Alt+Enter; VEH debugger works
- Static value or calculated at runtime? Runtime global — NOT stored in the exe file, so a simple hex edit of the value won't work
- Note: exe has a `.bind` section = SteamStub DRM wrapper; patching code on disk may need unpacking (Steamless) or a runtime DLL/ASI approach instead


## Side effects / extras (flag = 0, 2560x1080)
- HUD: fine
- Menus: fine
- Cutscenes: fine, full width
- Proportions: correct (Hor+)

## Permanent patch (phase 2)
- Approach: ASI mod (C++ DLL via Ultimate ASI Loader as dinput8.dll) — AOB scan after SteamStub decrypts, patch je 74→EB.
- Bytes changed:

## Comparison with community fixes
- Telltale Widescreen Patcher / Flawless Widescreen: what they patch vs what I found

## Things learned
-

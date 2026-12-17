# P5SHighFps: Persona 5 Strikers at 120 FPS without speed-up

Persona 5 Strikers on PC is locked to 60 FPS, and its game logic is tied to the frame rate: simply raising the cap
makes everything run faster. **P5SHighFps** patches the game in memory so it renders at 120 FPS (or another target)
while gameplay, animations, timers and UI keep their normal speed.

- 120 FPS (configurable) with correct game speed
- Handles the systems that need special care to keep the normal speed above 60 FPS (full list below)
- Nothing on disk is modified: it patches memory and verifies every instruction before touching it
- **F8** switches to 120 FPS and **F9** to 240 FPS at any time, and pressing the active key turns the patch off (original
  60 FPS), with an on-screen notification and beeps
- Starts automatically with the game through Steam launch options

| Patch off: original 60 FPS | Patch on: 120 FPS |
|---|---|
| ![Persona 5 Strikers at the original 60 FPS](docs/images/60fps.jpg) | ![Persona 5 Strikers at 120 FPS with P5SHighFps](docs/images/120fps.jpg) |

Same scene, switched in game with F8. The banner at the top is the patcher's notification; the counter in the top-right
corner is an external FPS overlay.

Tested at 120 FPS (F8) and 240 FPS (F9); other targets work too (`--fps=N`, 30 to 360). Here at 240 FPS:

![Persona 5 Strikers at 240 FPS with P5SHighFps](docs/images/240fps.jpg)

## Special cases handled

The game logic is tied to the frame rate: raising the cap alone makes everything run too fast. Keeping the normal speed means rescaling the time step of hundreds of systems, and some of them need special handling. These cases are handled:

- Eye blinking at its normal speed (not twice as fast)
- Dialogue bubbles, exclamation marks and other UI animations at their normal speed
- NPCs no longer disappear depending on the camera angle
- Morgana's van summon no longer freezes the game
- The Persona model no longer flickers or jumps between two positions on the Persona screen
- The spark effect of a character switch (when the two characters clap hands) is sharp, not doubled
- Zipline cables: you no longer slide off them
- The in-game HP/SP counters update after a fight (they used to stay behind the real value until a character switch)
- HP/SP gauges fill and drain at their normal speed
- When you switch lock-on targets, the camera turns toward the new target at its normal speed (it did not turn at all at
  240 FPS)
- Enemies can ambush you again (an enemy next to you no longer just stares at you)

## Requirements

- **Persona 5 Strikers, Steam version 1.03** (`game.exe` built 2021-09-28). Any other version is detected and left
  untouched: the patcher shows an error and the game runs normally at 60 FPS.
- **Windows 10/11 x64** with the **[.NET 10 Desktop Runtime (x64)](https://dotnet.microsoft.com/download/dotnet/10.0)**.
  If it is missing, Windows shows a prompt with a download link the first time you run the patcher.
- **Linux / Steam Deck**: Proton 8 or newer (or any Wine with a working `dinput8.dll`). Use the `dinput8.dll` proxy
  described below; it needs neither .NET nor any external program.
- A PC that can hold the target frame rate. Like the original game at 60 FPS, dropping below the target slows the
  game down instead of skipping frames.

## Installation

1. Download `P5SHighFps.exe` from the [Releases](../../releases) page and check its SHA256 (see below).
   It is also available on [GameBanana](https://gamebanana.com/tools/24455) as a zip ready to extract into the game
   folder.
2. Create a folder named `P5SHighFps` in the game folder, for example
   `C:\Program Files (x86)\Steam\steamapps\common\P5S\P5SHighFps\`, and put `P5SHighFps.exe` in it.
3. In Steam, right-click Persona 5 Strikers → **Properties** → **General** → **Launch options**, and paste
   (adjusting the path to your install):

   ```
   "C:\Program Files (x86)\Steam\steamapps\common\P5S\P5SHighFps\P5SHighFps.exe" --auto=30 %command%
   ```

4. In the game options, set the frame rate to **60 FPS**, **turn V-Sync off**, and use **borderless/windowed** mode
   (needed for the on-screen notification; beeps work in any mode).

> [!IMPORTANT]
> **V-Sync must be off in the game options** (the in-game setting only). With it on, the game waits for the display and
> cannot hold the target frame rate, and every missed frame slows the game down. Forcing V-Sync from the NVIDIA App
> or NVIDIA Profile Inspector is fine, and so are G-Sync / FreeSync, as long as the display refresh rate is at or above
> the target (120 Hz or more).
5. Launch the game from Steam. A console window opens next to the game; after 30 seconds you hear two high beeps and
   see a green "High FPS patch on" banner. Leave the console window open; it closes with the game. Press **F9** at any
   time to go to 240 FPS.

To uninstall, clear the launch options. Nothing else was changed.

## Linux / Steam Deck (Proton)

On Linux the mod is loaded as an **ASI plugin**. Ultimate ASI Loader — the `dinput8.dll` that most P5S mods
(including P5StrikersFix) already install — loads every `*.asi` from `<game>/scripts/` into `game.exe` at startup. The
patch therefore runs **inside the game**: no external program, no launch options, no `%command%`, no `ptrace`, no
`/proc/<pid>/mem` and no focus or global-hotkey problem. It works in the Steam Flatpak and on Steam Deck.

1. Download `P5SHighFps.asi` from the [Releases](../../releases) page (or build it from source, see below).
2. Copy it into the `scripts` folder inside the game folder:
   `.../steamapps/common/P5S/scripts/P5SHighFps.asi`
   (For the Flatpak:
   `~/.var/app/com.valvesoftware.Steam/.steam/steam/steamapps/common/P5S/scripts/P5SHighFps.asi`.)
3. Start the game normally from Steam. About 4 seconds after it starts, the patch applies automatically at 120 FPS and
   writes `P5SHighFps.log` next to `game.exe` (or in `scripts/`). The game needs no other setup.
4. In the game options, set the frame rate to **60 FPS** and **turn V-Sync off**, exactly as on Windows.

If your install has no ASI loader at all, there is a standalone `dinput8.dll` in the release: copy it next to
`game.exe` instead. `game.exe` imports `dinput8.dll`, so it is mapped into the game at startup as well. **Do not
overwrite an existing `dinput8.dll`** — that file is usually the ASI loader.

Controls inside the game:

| Key | Action |
|---|---|
| **F8** | 120 FPS. Press it again while active to turn the patch off (original 60 FPS) |
| **F9** | 240 FPS. Press it again while active to turn the patch off |

If a key does not reach the game in your Proton/Wayland/controller setup, use the command file: create
`P5SHighFps.cmd` next to `game.exe` (or next to the ASI) containing `120`, `240` or `off`. The file is read and
deleted within half a second, so it works regardless of focus or keyboard layout.

Optional configuration: copy `P5SHighFps.ini.example` to `P5SHighFps.ini` next to `game.exe` (or next to the ASI). It
sets the default and alternate frame rates, the startup delay, autostart and the integer-counter fixes:

```ini
[P5SHighFps]
fps=120
fps_alt=240
autostart=1
startup_delay=4000
int_ticks=1
log=1
```

To uninstall, delete `P5SHighFps.asi` from `scripts/` (and `P5SHighFps.ini` / `P5SHighFps.log` if present). If you
used the standalone `dinput8.dll`, delete that instead.

The same ASI/DLL works on Windows: put `P5SHighFps.asi` in `scripts/` with an ASI loader, or `dinput8.dll` next to
`game.exe` if the game has no ASI loader. The .NET runtime is not needed for this method.

### Verifying the download

In PowerShell:

```powershell
Get-FileHash .\P5SHighFps.exe -Algorithm SHA256
```

The result must match the hash published with the release (`SHA256SUMS.txt`).

## Usage

| Key | Action |
|---|---|
| **F8** | 120 FPS (two high beeps, green banner). Press it again while at 120 FPS to turn the patch off |
| **F9** | 240 FPS (three high beeps, green banner). Press it again while at 240 FPS to turn the patch off |

Pressing the other key switches directly between 120 and 240 FPS. Turning the patch off gives the original 60 FPS (one
low beep, grey banner). The game pauses when it loses focus, so keys are read globally while the game window is active.

### Options

| Option | Effect |
|---|---|
| `--auto=SECONDS` | Activate automatically SECONDS after the game starts (F8 or F9 activate sooner; without this option, press F8 or F9 once in game) |
| `--fps=N` | Frame rate of the automatic activation, 30 to 360 (default 120). F8 and F9 always select 120 and 240. |
| `--no-int-ticks` | Disable the integer counter fixes (eye blinking, integer timers); only for troubleshooting |
| `--now` | Patch immediately when started manually on an already running game |
| `--diagnostics` | Developer diagnostics on F5/F6/F7 (see [docs/TECHNICAL.md](docs/TECHNICAL.md)) |

## Troubleshooting

- **Long low beep and orange banner**: the patch was not applied. The reason is in `P5SHighFps.log`, next to the exe.
  The most common one is an unsupported game version.
- **The game runs in slow motion**: turn V-Sync off in the game options, and check that your PC holds the target
  frame rate (the log reports the actual rate every 5 seconds as `frames: 120.0/s`).
- **Linux/Proton: no log file appears** next to `game.exe` or in `scripts/`: the ASI was not loaded. Make sure the
  file is named exactly `P5SHighFps.asi` and is inside `<game>/scripts/`, and that an ASI loader (`dinput8.dll`,
  usually already there for P5StrikersFix) is present in the game folder. A read-only mount makes the log fall back
  to the system temporary folder.
- **Linux/Proton: the log says the patch is on, but F8/F9 do nothing**: some controllers/keyboard layouts do not
  deliver function keys to the game. Write `120`, `240` or `off` into `P5SHighFps.cmd` next to `game.exe` (or next
  to the ASI) instead; the file is picked up within half a second and deleted.
- **No banner but beeps work**: the game runs in exclusive fullscreen; switch to borderless.
- **Something looks too fast or too slow**: press the active key (F8 at 120 FPS, F9 at 240 FPS) to compare with the original
  behaviour, then open an issue with
  `P5SHighFps.log` and a description of where it happens.
- **Antivirus warning**: the patcher opens the game process and writes to its memory, which some antivirus
  heuristics flag. The full source code is in this repository; you can build it yourself (see below) and compare the
  hash.

A healthy log contains lines like:

```
69/69 simulation step sites verified.
UI fixed-step animations: step scaled.
Short looping motions and effects: time snapped to whole frames.
Gauges: 10/10 durations scaled by the frame rate.
Lock-on camera: dead zone scaled by the step.
Integer counters: 34/34 calls redirected to a fixed divisor of 1.
Eye blinking: frame step replaced by the divisor.
```

## Compatibility

- Works alongside [P5StrikersFix](https://codeberg.org/Lyall/P5StrikersFix) (resolution, ultrawide, FOV), which is
  independent from this patcher.
- Single-player game, offline: there is no anti-cheat involved.

## How it works

The engine advances game time by a frame divisor (1 at 60 FPS) read by hundreds of places in the code. The patcher
replaces the floating-point uses of that divisor with 60/target (0.5 at 120 FPS), turns the integer uses into a
"1, 0, 1, 0..." tick sequence driven by a once-per-frame hook, and fixes a few systems that count frames on their own
(eye blinking, UI animation players). Details, addresses and the research tools are in
[docs/TECHNICAL.md](docs/TECHNICAL.md).

## Building from source

### Windows patcher

Requires the .NET 10 SDK.

```
cd src/P5SHighFps
dotnet publish -c Release -o ../../release/P5SHighFps
```

The build is deterministic and embeds no local paths.

### ASI plugin / `dinput8.dll` proxy (Linux / Proton / Windows)

The proxy contains no hard-coded patch bytes: `tools/PatchGen` runs the same C# patch code as the Windows build
against `game.exe` and writes `patch_data.h`, then the C DLL is compiled. This keeps both injection methods
byte-for-byte identical. You need the .NET 10 SDK, `x86_64-w64-mingw32-gcc` (mingw-w64), and the supported v1.03
`game.exe`:

```
./build-proxy.sh /path/to/steamapps/common/P5S/game.exe
```

The result is `release/P5SHighFps/P5SHighFps.asi` (plus a standalone `dinput8.dll` and an example
`P5SHighFps.ini`). Copy the `.asi` into the game's `scripts/` folder. Re-run the generator whenever the patch code
changes; `patch_data.h` is generated, not edited by hand.

## Support

P5SHighFps is free and will stay free. If it improved your playthrough and you want to say thanks, you can buy me a
coffee on **[Ko-fi](https://ko-fi.com/jutsusenseii)**. Bug reports and feedback in the issues help just as much.

## Credits

- **zettozoid** for the original "Static FPS Cap Changer" / "FPS++" cheat tables for v1.02, which identified the frame
  divisor and most of the floating-point step sites this patcher builds on.
- **Lyall** for P5StrikersFix.

## License and disclaimer

[MIT](LICENSE). This project is not affiliated with or endorsed by ATLUS, SEGA, KOEI TECMO or Omega Force. It
contains no game code or assets, only addresses and the bytes it patches. Use at your own risk.

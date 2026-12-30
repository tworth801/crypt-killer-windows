# Crypt Killer (arcade) for Windows

**A native Windows program that runs the original arcade game Crypt Killer (Konami, 1995) by emulating its arcade board, the Konami GQ420.** The board was reimplemented for this one game, with widescreen, resolutions up to 4K, an enhanced picture and modern controllers. It is not a static recompilation: the original game code runs from your own files.

**No game files are included.** You need your own `cryptklr.zip` (ROM) and `420uaa04.chd` (CHD). Please do not ask for them here.

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

![River stage in widescreen](screenshots/river.jpg)

**Contents:** [Download](#download) · [Screenshots](#screenshots) · [Features](#features) · [Installing](#installing) · [RecompLauncher](#recomplauncher) · [Controls](#controls) · [FAQ: the F1 menu](#faq-the-f1-menu) · [FAQ: problems](#faq-problems) · [Building from source](#building-from-source)

## Download

Download the zip from the [latest release](https://github.com/tworth801/crypt-killer-windows/releases/latest).

**New in 1.3:** choose your own keys and mouse buttons for Shoot, Reload, Start and Insert coin, in the F1 menu or in `cryptkiller.ini`. Handy for light guns and arcade controls. See [Your own keys](#your-own-keys). To update, replace only `CryptKiller.exe`; your game files and settings stay as they are.

**New in 1.2:** PlayStation, Nintendo and many other controllers work, not only Xbox. Y (Triangle) opens the settings menu, so you no longer need a keyboard. The game also works with [RecompLauncher](#recomplauncher).

**New in 1.1:** frames can run in step with your monitor for steadier motion (F1 menu, "Match screen refresh"), and drawing takes much less processor time.

## Screenshots

| | |
|---|---|
| ![Forest](screenshots/forest.jpg) | ![Mine](screenshots/mine.jpg) |
| ![Egypt](screenshots/egypt.jpg) | ![Ice cave](screenshots/ice-cave.jpg) |

Left: the original arcade picture. Right: widescreen with the enhanced picture.

![Comparison](screenshots/comparison.jpg)

## Features

**Faithful to the arcade**
- The original game code runs on an emulated arcade board. This is the arcade version, not a console port.
- Music, sound effects and the cabinet's reverb chip, with adjustable reverb strength
- The cabinet's own test menu is still there (F2)

**Picture**
- Resolutions from the original up to 3840 × 2160 (4K), in a window or full screen
- Optional widescreen that shows more of the world on both sides. Nothing is stretched, and you can aim and hit enemies there.
- Optional enhanced picture, each part with its own switch:
  - **Steady textures:** walls and floors no longer warp when you move
  - **Stable 3D:** edges no longer jitter
  - **Fog:** Original, Smooth, or Atmospheric with drifting haze
- Everything can be switched off for the original arcade look
- The enhanced picture does not change aiming, hits, speed or sound

**Controls**
- 1 to 3 players
- Xbox, PlayStation, Nintendo Switch Pro and many other controllers, with rumble and adjustable crosshair speed
- Fully playable with a mouse
- Your own keys and mouse buttons, for example for a light gun or arcade controls
- Optional crosshair

**Settings menu in the game (F1)**
- Free Play, difficulty, lives, blood, demo sound, stages, number of players
- Picture, controls, volume and reverb
- Faster start-up test
- All settings are saved

## Installing

1. Make a folder, for example `C:\Games\CryptKiller`.
2. Put everything from the zip in it.
3. Add your own `cryptklr.zip` and `420uaa04.chd`. Do not unpack them.
4. Double-click `CryptKiller.exe`.

The first screen is the start-up test of the arcade cabinet. That is normal.

Windows may show "Windows protected your PC", because the program has no digital signature. Choose **More info**, then **Run anyway**.

## RecompLauncher

From version 1.2, the zip contains a `recomplauncher.json`. A launcher that reads this file asks for your `cryptklr.zip` and `420uaa04.chd`, starts the game with them, shows the settings on the game's page and backs up your settings. The launcher then keeps the settings in its own data folder (`recompdata`), not next to the program.

You can use the same options yourself, for example in a shortcut:

| Option | What it does |
|---|---|
| `--rom=<file>` | Use this `cryptklr.zip` |
| `--disk=<file>` | Use this `420uaa04.chd` |
| `--data=<folder>` | Keep `cryptkiller.ini` and `cryptkiller.eep` in this folder |

Without them, everything is in the same folder as `CryptKiller.exe`.

## Controls

| | Xbox | PlayStation | Mouse and keyboard |
|---|---|---|---|
| Aim | Left or right stick | Left or right stick | Mouse |
| Shoot | Right trigger or A | R2 or Cross | Left mouse button |
| Reload | Left trigger, B or X | L2, Circle or Square | Right mouse button |
| Start | Menu button | Options | 1 (player 2: 2, player 3: 3) |
| Insert coin | View button | Create or Share | 5 (player 2: 6, player 3: 7) |
| Settings | Y | Triangle | F1 or Esc |
| Full screen | – | – | F11 or Alt+Enter |
| Cabinet test menu | – | – | F2 |

On other controllers the buttons are in the same places. On a Switch Pro controller, for example, the top button (X) opens the settings and the bottom button (B) shoots.

### Your own keys

Shoot, Reload, Start and Insert coin can have other keys or mouse buttons. The table above shows the defaults.

![The page with the keys](screenshots/keys.jpg)

**In the menu:** press F1 and choose **Keys and mouse buttons**. Select a line with Enter or a click, then press the key or mouse button, or turn the wheel. Right arrow adds a second key. Left arrow, Delete or right-click removes one. **Restore the default keys** puts everything back.

**In `cryptkiller.ini`:** close the game first. `|` stands between two keys, and nothing after the `=` means no key.

```ini
[CryptKiller]
KeyShoot=Mouse Left|Ctrl
KeyReload=Mouse Right|Alt
KeyStart1=1
KeyStart2=2
KeyStart3=3
KeyCoin1=5
KeyCoin2=6
KeyCoin3=7
```

You can use letters, digits, `F4` to `F10`, `F12`, `Space`, `Return`, `Tab`, `Backspace`, `Shift`, `Ctrl`, `Alt`, `Up`, `Down`, `Left`, `Right`, `Insert`, `Delete`, `Home`, `End`, `Page Up`, `Page Down`, `Numpad 0` to `Numpad 9`, `Mouse Left`, `Mouse Right`, `Mouse Middle`, `Mouse 4`, `Mouse 5`, `Wheel Up` and `Wheel Down`. For any other key, set it in the menu; the file then shows its name.

- Shoot and Reload are for the player who uses the mouse (F1 menu, **Mouse controls**).
- Esc, F1, F2, F3 and F11 are used by the program itself.
- The buttons of controllers cannot be changed.

## FAQ: the F1 menu

![The settings menu](screenshots/menu.jpg)

**How do I open the menu?**
Press F1 or Esc, or Y (Triangle) on a controller. The game pauses while the menu is open. Press the same key again, or choose **Resume**, to continue.

**How do I change something?**
- Mouse: click a line to change it. The right button goes back one step.
- Keyboard: arrow keys and Enter.
- Controller, once the menu is open: left and right to change, A to select, B to close.

Changes are saved when you close the menu.

### Game

| Setting | What it does |
|---|---|
| **Free Play** | On: press Start, no coins needed. Off: insert coins first, with 5 (or your own key) or the View button. |
| **Difficulty** | 1 (easiest) to 8 (hardest). |
| **Lives** | 1 to 5 lives per credit. |
| **Blood** | Turns the blood on or off. |
| **Demo sound** | Sound while nobody is playing: always, once every 4 times, or off. |
| **Stages** | End after 6 stages, or Endless. Works after **Restart game**. |
| **Number of players** | A cabinet for 2 or 3 players. Works after **Restart game**. |

### Picture

| Setting | What it does |
|---|---|
| **Widescreen** | Shows more of the world on the left and right, without stretching. Off is the original 4:3 picture. |
| **Resolution** | How sharp the 3D scenery is drawn: original (240 lines), 480, 720, 1080, 1440 or 2160 lines (4K). |
| **Full screen** | Full screen or a window. F11 does the same. |
| **Match screen refresh** | Shows each frame in step with your monitor, for steadier motion. Works on 60, 120 and 240 Hz screens (also 59.94 and 119.88 Hz); the game then runs at most 0.3% faster than the cabinet. At other rates, such as 144 or 165 Hz, the menu says that it does not fit and the game uses its own clock. |
| **Enhanced picture** | Master switch for the three options below it. Off is the arcade picture. Needs a resolution higher than the original. |
| **Steady textures** | Walls and floors no longer warp when the camera moves. |
| **Stable 3D** | Edges of walls and trees no longer jitter. |
| **Fog** | *Original*: one shade per surface, like the cabinet. *Smooth*: the same fog without hard steps. *Atmospheric*: smooth, with slowly drifting haze. |
| **Picture at original resolution** | Sharp or smooth pixels. Only matters when Resolution is set to original. |

### Controls

| Setting | What it does |
|---|---|
| **Show crosshair** | Shows or hides the crosshair. |
| **Mouse controls** | Which player uses the mouse: 1, 2, 3 or nobody. |
| **Keys and mouse buttons** | Opens a page where you choose the keys for Shoot, Reload, Start and Insert coin. See [Your own keys](#your-own-keys). |
| **Crosshair speed** | How fast the crosshair moves with a controller, 1 to 10. |
| **Controller rumble** | Rumble when you shoot. |

### Sound

| Setting | What it does |
|---|---|
| **Volume** | 0% to 300%. |
| **Reverb** | The soft echo of the cabinet's effects chip: Off, Normal, Strong or Extra strong. Normal is meant to match the cabinet. |

### Other

| Setting | What it does |
|---|---|
| **Fast start-up test** | Runs the cabinet's start-up test faster. |
| **Cabinet factory settings** | Resets the game settings (the first table) and restarts the game. Select it twice to confirm. Picture, controls and sound stay as they are. |
| **Restart game** | Restarts the arcade cabinet. |
| **Resume** | Closes the menu. |
| **Quit** | Closes the program. |

**Which settings look most like the arcade cabinet?**
Widescreen off, Enhanced picture off, Resolution original, Reverb normal.

**Which settings look best on a modern screen?**
Widescreen on, Resolution the same as your screen, Enhanced picture on.

**Do the picture settings make the game easier or harder?**
Aiming, hits and speed stay the same. With widescreen you do see more to the sides.

## FAQ: problems

**It says it cannot find a ROM file or the CHD.**
Put `cryptklr.zip` and `420uaa04.chd` in the same folder as `CryptKiller.exe`, with exactly these names. Do not unpack the ZIP.

**It says a file is damaged or a different version.**
The program only works with this version of the arcade game (`cryptklr`).

**I see a black screen with a list of codes and "OK".**
That is the start-up test of the cabinet. Wait until it is done.

**I turned on Enhanced picture but see no difference.**
Choose a higher resolution. The first two options show mostly while the camera moves.

**The game is slow.**
Choose a lower resolution, or set Fog to Smooth.

**My controller does nothing.**
Most controllers work right away. For an unusual one, put a [gamecontrollerdb.txt](https://github.com/mdqinc/SDL_GameControllerDB) in the same folder as `CryptKiller.exe`.

**How do I reload?**
Left trigger, B or X on a controller, or the right mouse button (or your own key).

**How do I start with everything reset?**
Close the program and delete `cryptkiller.ini` and `cryptkiller.eep`.

## Requirements

- Windows 10 or 11, 64-bit (tested on Windows 11)
- A graphics card that supports Direct3D 11

## Building from source

All source code is in this repository, except [SDL3](https://github.com/libsdl-org/SDL) (for the controllers). CMake downloads version 3.4.22 of that and checks it. No game files are needed to build it.

You need CMake 3.16 or newer and MinGW-w64 GCC 13 or newer.

On Linux, for Windows (Debian or Ubuntu packages `cmake`, `gcc` and `g++-mingw-w64-x86-64-posix`):

```
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/mingw64.cmake
cmake --build build
```

On Windows with MinGW-w64 (this route has not been tested):

```
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
```

The result is `build/CryptKiller.exe`. To make the release zip, with `recomplauncher.json` in it:

```
cmake --build build --target release_zip
```

| Folder | What is in it |
|---|---|
| `src` | The program: arcade board, processor, graphics, sound, controllers, Direct3D 11 renderer and F1 menu |
| `third_party` | Open-source parts by others, see `LICENSES.txt` |
| `res`, `tools` | The program icon and the script that draws it |

**How it works:** the program emulates the arcade board (Konami GQ420) and runs the original game code from your own files. The main processor is interpreted; this is not a static recompilation.

## Known limitations

- Not every stage has been tested to the end yet.
- Enemies are flat pictures, so the atmospheric haze covers the scenery but not them.
- The enhanced picture needs a resolution higher than the original.
- No online play.

## Credits and licenses

Crypt Killer is a game by Konami (1995). The game and its name belong to their owners. This is an unofficial project, not made or endorsed by Konami. The program icon is original artwork.

The program's own code is under the [MIT license](LICENSE). That does not cover the game itself, the pictures of it in `screenshots`, or the parts by others.

This program uses SDL3 and parts of MAME, Musashi, libchdr, Zstandard, LZMA SDK, miniz and dr_flac. Their licenses are in [`LICENSES.txt`](LICENSES.txt), also inside the zip.

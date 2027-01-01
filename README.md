# Crypt Killer (arcade) for Windows

**A native Windows program that runs the original arcade game Crypt Killer (Konami, 1995) by emulating its arcade board, the Konami GQ420.** The board was reimplemented for this one game, with widescreen, resolutions up to 4K, an enhanced picture and modern controllers. It is not a static recompilation: the original game code runs from your own files.

**No game files are included.** You need your own `cryptklr.zip` (ROM) and `420uaa04.chd` (CHD). Please do not ask for them here.

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

![River stage in widescreen](screenshots/river.jpg)

**Contents:** [Download](#download) · [Screenshots](#screenshots) · [Features](#features) · [Installing](#installing) · [RecompLauncher](#recomplauncher) · [Controls](#controls) · [FAQ: the F1 menu](#faq-the-f1-menu) · [FAQ: problems](#faq-problems) · [Building from source](#building-from-source)

## Download

Download the zip from the [latest release](https://github.com/tworth801/crypt-killer-windows/releases/latest).

**New in 1.5:** mounted arcade guns that Windows sees as a joystick (DirectInput) work directly, one for each player, without a program that imitates a mouse. The game can also send a [recoil signal](#recoil-signal) to MAMEHooker, Hook of the Reaper and similar programs. See [Arcade guns](#arcade-guns). To update, replace only `CryptKiller.exe`; your game files and settings stay as they are.

**New in 1.4.1:** on laptops with two graphics chips the game now uses the fast one, and the picture takes less work to draw. The Graphical settings page shows which graphics card is in use.

**New in 1.4:** optional [visual effects](#visual-effects): light from shots and explosions, glow, shadows, smoother enemies and more, each with its own switch. You can turn off the white screen flash when shooting. All picture settings now have their own page in the F1 menu. The effects are off until you choose them. To update, replace only `CryptKiller.exe`; your game files and settings stay as they are.

**New in 1.3:** choose your own keys and mouse buttons for Shoot, Reload, Start and Insert coin, in the F1 menu or in `cryptkiller.ini`. Handy for light guns and arcade controls. See [Your own keys](#your-own-keys).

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
  - **Visual effects:** light from shots and explosions, glow, shadows, smoother enemies, film colours and more
- Optional scanlines, like an arcade screen
- The white screen flash when shooting can be turned off
- Everything can be switched off for the original arcade look
- The enhanced picture does not change aiming, hits, speed or sound

**Controls**
- 1 to 3 players
- Xbox, PlayStation, Nintendo Switch Pro and many other controllers, with rumble and adjustable crosshair speed
- Fully playable with a mouse
- Arcade guns that Windows sees as a joystick, for 1 to 3 players, with a setup that finds the axes and buttons by itself
- Optional recoil signal for gun solenoids (TCP port 8000)
- Your own keys and mouse buttons, for example for a light gun or arcade controls
- Optional crosshair

**Settings menu in the game (F1)**
- Free Play, difficulty, lives, blood, demo sound, stages, number of players
- Graphics, controls, volume and reverb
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

### Arcade guns

For guns that Windows sees as a joystick: mounted arcade guns with potentiometers on a USB board, and light guns in joystick mode. Where you point is where the crosshair goes. Each player has their own gun, and two guns of the same type are fine.

![The page with the guns](screenshots/guns.jpg)

Press F1, choose **Arcade guns (joystick)** and then the player. The game leads you through it:

1. Pull the trigger, so the game knows which gun it is.
2. Shoot at the mark in three corners of the picture. The game finds the axes, their direction and their range from that.
3. Press the reload, start and coin buttons. If the gun has no such button, pull the trigger to skip it.

- Esc stops the setup; nothing changes then. Left arrow, Delete or right-click removes a gun.
- A gun without a reload button reloads when you shoot beside the picture, or when the gun is turned as far as it goes.
- A gun takes the place of a controller for that player. The mouse keeps working too. If player 2 has no gun and shares the PC with a gun for player 1, a controller goes to player 2.
- Aiming a bit off? Choose the player again and repeat the setup.
- Light guns that act as a mouse do not need this. Use **Mouse controls** and [Your own keys](#your-own-keys).

The result is in `cryptkiller.ini` (`Gun1Device`, `Gun1Axes`, `Gun1Buttons`, and the same for 2 and 3).

### Recoil signal

For cabinet builders: on the same page, set **Recoil signal for other programs** to On. The game then works like MAME's network output: a TCP server on port 8000 that sends lines ending in a carriage return.

| Line | When |
|---|---|
| `mame_start = cryptklr` | When a program connects |
| `P1_CtmRecoil = 1` | Player 1 fires a round. Also `P2_` and `P3_`. |
| `P1_CtmRecoil = 0` | About 1/30 second later |
| `mame_stop = 1` | When the game closes or the signal is turned off |

- There is one signal for each round that leaves the gun, and none when the gun is empty. It works with guns, controllers and the mouse.
- Only programs on the same PC can connect, so Windows Firewall does not ask anything.
- The port can be used by one program at a time. If MAME, for example, is using it, the menu says so, and the game tries again every 5 seconds.
- The game only sends the signal. Driving the solenoid is up to the other program and your hardware. Limit there how long the coil stays on.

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

### Graphical settings

Choose **Graphical settings** in the menu to open this page. Esc (B on a controller) goes back.

![The graphical settings page](screenshots/picture.jpg)

| Setting | What it does |
|---|---|
| **Widescreen** | Shows more of the world on the left and right, without stretching. Off is the original 4:3 picture. |
| **Resolution** | How sharp the 3D scenery is drawn: original (240 lines), 480, 720, 1080, 1440 or 2160 lines (4K). |
| **Full screen** | Full screen or a window. F11 does the same. |
| **Match screen refresh** | Shows each frame in step with your monitor, for steadier motion. Works on 60, 120 and 240 Hz screens (also 59.94 and 119.88 Hz); the game then runs at most 0.3% faster than the cabinet. At other rates, such as 144 or 165 Hz, the menu says that it does not fit and the game uses its own clock. |
| **Scanlines** | Off, Light or Strong. Fine dark lines, like the screen of an arcade cabinet. Also works at the original resolution; the picture must be at least 480 pixels high on your screen. |
| **White screen flash when shooting** | On: the whole screen flashes white with every shot, like the arcade game. Off: no flash. |
| **Enhanced picture** | Master switch for everything below it, visual effects included. Off is the arcade picture. Needs a resolution higher than the original. |
| **Steady textures** | Walls and floors no longer warp when the camera moves. |
| **Stable 3D** | Edges of walls and trees no longer jitter. |
| **Fog** | *Original*: one shade per surface, like the cabinet. *Smooth*: the same fog without hard steps. *Atmospheric*: smooth, with slowly drifting haze. |
| **Visual effects** | Opens the page with the effects below. |
| **Picture at original resolution** | Sharp or smooth pixels. Only matters when Resolution is set to original. |

### Visual effects

![The effects page](screenshots/effects.jpg)

Left: the arcade picture at a higher resolution. Right: the enhanced picture with all effects on Full.

![Without and with the effects](screenshots/effects-comparison.jpg)

These need **Enhanced picture** on and a resolution higher than the original. **All effects** sets everything at once: Off, Subtle or Full. After that you can change each one: Off, Low or High.

| Setting | What it does |
|---|---|
| **Fog on enemies** | The fog and haze also cover enemies and objects in the distance. Works with Fog set to Smooth or Atmospheric; the haze itself only with Atmospheric. |
| **Shadows under enemies** | A soft dark spot on the ground where they stand. The game's own shadows stay. |
| **Enemy pictures** | *Original*: the pixels of the arcade game. *Smooth*: soft (bilinear). *Sharp*: rounded edges (xBR). Walls and floors do not change. |
| **Light from your shots** | Every shot lights up the walls and the floor for a moment. |
| **Light from fire and explosions** | Explosions, sparks and fire throw coloured light on what is near. |
| **Enemies light up when hit** | The enemy that you hit lights up for a moment. |
| **Glow (bloom)** | Bright fire, sparks and explosions get a soft glow. |
| **Film colours** | Softer highlights and deeper colours (ACES tone mapping). |
| **Dark corners (vignette)** | The corners of the picture are a little darker. |
| **Screen shake** | A short, small shake when a player is hit or something big explodes. |
| **Colour split at the edges** | Red and blue shift apart for a moment, together with the shake. |

The effects only change the picture. Aiming, hits, speed, sound, the status bar and the menu stay the same.

### Controls

| Setting | What it does |
|---|---|
| **Show crosshair** | Shows or hides the crosshair. |
| **Mouse controls** | Which player uses the mouse: 1, 2, 3 or nobody. |
| **Keys and mouse buttons** | Opens a page where you choose the keys for Shoot, Reload, Start and Insert coin. See [Your own keys](#your-own-keys). |
| **Arcade guns (joystick)** | Opens a page where you set up a gun for each player and turn on the recoil signal. See [Arcade guns](#arcade-guns). |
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
| **Cabinet factory settings** | Resets the game settings (the first table) and restarts the game. Select it twice to confirm. Graphical settings, controls and sound stay as they are. |
| **Restart game** | Restarts the arcade cabinet. |
| **Resume** | Closes the menu. |
| **Quit** | Closes the program. |

**Which settings look most like the arcade cabinet?**
Widescreen off, Enhanced picture off, White screen flash on, Resolution original, Reverb normal. Scanlines if you like the look of an old screen.

**Which settings look best on a modern screen?**
Widescreen on, Resolution the same as your screen, Enhanced picture on, and **All effects** on Subtle or Full.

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

**The game stutters with the visual effects on.**
Open F1 › Graphical settings. The bottom line shows which graphics card draws the picture and how many milliseconds the picture and the game take. Each must stay below 16 ms. If the picture takes longer, choose a lower Resolution (more than your screen has is not needed) or set All effects to Subtle. On a laptop, connect the charger.

**The game is slow.**
Choose a lower resolution, set **All effects** to Off or Subtle, or set Fog to Smooth.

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
- Enemies are flat pictures, so light and fog treat each of them as one flat surface.
- The program recognises explosions, hits and the ground by what the game draws. Now and then a light, shadow or hit flash can be missing or in the wrong place.
- The enhanced picture needs a resolution higher than the original.
- The arcade guns and the recoil signal were tested with simulated guns and a test program, not yet with real cabinet hardware. Please report what you find.
- No online play.

## Credits and licenses

Crypt Killer is a game by Konami (1995). The game and its name belong to their owners. This is an unofficial project, not made or endorsed by Konami. The program icon is original artwork.

The program's own code is under the [MIT license](LICENSE). That does not cover the game itself, the pictures of it in `screenshots`, or the parts by others.

This program uses SDL3 and parts of MAME, Musashi, libchdr, Zstandard, LZMA SDK, miniz and dr_flac. Their licenses are in [`LICENSES.txt`](LICENSES.txt), also inside the zip.

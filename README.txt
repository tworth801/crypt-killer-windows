CRYPT KILLER (arcade) for Windows 10/11 (64-bit) - version 1.5

This program runs the original 1995 arcade game on a PC. It contains no game
files: you need your own ROM and CHD files.

FEATURES
- The original game code runs unchanged, with sound and reverb
- Resolutions from the original up to 3840 x 2160 (4K), window or full screen
- Optional widescreen without stretching
- Optional enhanced picture: steady textures, stable 3D, nicer fog
- Optional visual effects: light from shots and explosions, glow, shadows,
  smoother enemies and more, each with its own switch
- The white screen flash when shooting can be turned off
- 1 to 3 players with Xbox, PlayStation, Nintendo Switch Pro and many other
  controllers (rumble included), or play by mouse
- Arcade guns that Windows sees as a joystick, one for each player, and an
  optional recoil signal for gun solenoids
- Your own keys and mouse buttons, for example for a light gun
- Settings menu in the game (F1): Free Play, difficulty, lives, blood and more

INSTALLING
1. Make a folder, for example C:\Games\CryptKiller
2. Put these three files in it:
     CryptKiller.exe
     cryptklr.zip       (your own ROM file)
     420uaa04.chd       (your own CHD file)
3. Double-click CryptKiller.exe

The first screen is the start-up test of the arcade cabinet. That is normal.

CONTROLS           Controller (Xbox)            Mouse and keyboard
Aim                left or right stick        mouse
Shoot              right trigger or A         left mouse button
Reload             left trigger, B or X       right mouse button
Start              Menu button                1 (player 2: 2, player 3: 3)
Insert coin        View button                5 (player 2: 6, player 3: 7)
Settings           Y                          F1 or Esc
Full screen        -                          F11 or Alt+Enter
Cabinet test menu  -                          F2

PlayStation: R2 or Cross = shoot, L2, Circle or Square = reload, Options =
start, Create or Share = coin, Triangle = settings. On other controllers the
buttons are in the same places.

The first controller is player 1, the second player 2, the third player 3.
The mouse is player 1 too; you can change that in the F1 menu.

YOUR OWN KEYS
Press F1 and choose "Keys and mouse buttons" to change Shoot, Reload, Start
and Insert coin. Or close the game and edit cryptkiller.ini, for example:
  KeyShoot=Mouse Left|Ctrl     KeyReload=Mouse Right|Alt
  KeyStart1=1                  KeyCoin1=5
Shoot and Reload are for the player who uses the mouse.

ARCADE GUNS
For mounted arcade guns and light guns that Windows sees as a joystick. Press
F1, choose "Arcade guns (joystick)" and then the player. Pull the trigger,
shoot at the mark in three corners, then press the reload, start and coin
buttons (no such button: pull the trigger). Without a reload button, shooting
beside the picture reloads.
"Recoil signal for other programs" on the same page tells MAMEHooker, Hook of
the Reaper and the like when a gun fires: P1_CtmRecoil, P2_CtmRecoil and
P3_CtmRecoil on TCP port 8000, only for programs on the same PC.

Settings are kept in cryptkiller.ini and cryptkiller.eep in the same folder.

WIDESCREEN
Press F1, choose "Graphical settings" and set "Widescreen" to On to see more of
the world on both sides. Nothing is stretched, and you can aim and hit enemies
there.
Flat screens such as the logo and the stage select stay 4:3. Where the original
scenery stops too early, the program fills it in. Off = the picture of the
arcade cabinet.

ENHANCED PICTURE
Press F1, choose "Graphical settings" and set "Enhanced picture" to On. Off =
the picture of the cabinet. Also choose a resolution higher than the original,
or you will see no change.
  Steady textures    stone, wood and floors no longer warp when you move
  Stable 3D          edges of walls and trees no longer jitter
  Fog                Original    = one shade per surface, like the cabinet
                     Smooth      = the same fog without hard steps
                     Atmospheric = smooth, with slowly drifting haze
  Visual effects     a page with more effects. "All effects" sets them at once:
                     Off, Subtle or Full. Each one also has its own switch.
Aiming, hits, speed and sound do not change.

SCREEN FLASH AND SCANLINES
Both are on the page "Graphical settings" in the F1 menu. "White screen flash
when shooting" Off removes the flash of the arcade game. "Scanlines" adds fine
dark lines, like an old screen.

REVERB
The cabinet has a separate effects chip that puts a soft echo behind music,
shots and screams. "Reverb" in the F1 menu sets its strength; Normal is meant
to match the cabinet.

LICENSES
See LICENSES.txt for the open-source parts used in this program.

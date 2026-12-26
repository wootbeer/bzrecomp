# Battlezone: Rise of the Black Dogs (2000 N64) Recompiled and Port  
  
You will need the game file from a licensed copy in order to play it.  
  
A native PC and Android port of Battlezone: Rise of the Black Dogs, made by statically
recompiling the N64 game with [N64Recomp](https://github.com/N64Recomp/N64Recomp)
and running it on [N64ModernRuntime](https://github.com/N64Recomp/N64ModernRuntime)
with [RT64](https://github.com/rt64/rt64) for rendering.  

Unofficial, and not affiliated with the rights holders. **No game data is
included.** You need your own dump of the game to build or play this.  

Made the same way as my [BattleTanx: Global Assault](https://github.com/wootbeer/btgarecomp) port.  
  
## Features  
- Widescreen (Aspect Ratio: Expand) and any resolution  
- Smooth high framerates (Framerate: Display or Manual)  
- Screen filters (CRT, Scanlines, LCD), with a Menus Only option  
- Bloom, without making the HUD glow  
- Sharp or smooth textures and HUD  
- RT64 texture packs (.rtz) from the Mods tab: turn them on and off or drag them into another order while playing, the higher one in the list wins  
- Cheats tab (the game's own codes) and Hacks tab (GameShark codes)  
- Local multiplayer for up to 4 players  
- Controller Pak saves and Rumble Pak support  
- Remappable controls, keyboard and gamepad, with most gamepads recognised without setup  
- Touch controls on Android  
- Portable by default, and command-line options for almost every setting  
- Windows, Linux, Steam Deck and Android (experimental)  
  
## Game Files  
You need your own data files Battlezone - Rise of the Black Dogs (USA)  
SHA-1:  
CDD1D1DEC9763CE6B7B1A70668EFFCEAD0A185A0 (.n64)  
85B4FEBBE6FBD1ECFC883905E43E68E7188C44F9 (.z64)  
Place in an accessible folder onto your device.  
  
New installs are portable: settings and saves go in the game's own folder (it makes a portable.txt there). If you already have settings from an earlier version, they stay where they are; add a blank portable.txt to the game's folder yourself to switch to portable, or delete it to go back.  

## Command Line  
Almost every setting can be given on the command line (or in a shortcut, or in Steam's launch options). They last for that launch only, unless `--save-settings` is added. Run with `--help` for the full list.  

- `--play` skips the launcher and starts the game  
- `--rom "path to the ROM"` uses that ROM, like Select ROM in the launcher  
- Dropping the ROM onto the game's exe does the same  
- `--fullscreen` or `--windowed`  
- `--framerate-limit 120` sets a manual framerate limit  
- Any setting: `--setting value`, for example `--screen-filter crt`, `--bloom high`, `--aspect-ratio original`, `--resolution original2x`, `--volume 50`  
- On/off settings (and the cheats and hacks): `--infinite-ammo`, `--infinite-ammo off` or `--no-infinite-ammo`  

For example: `BattlezoneRecompiled.exe --play --fullscreen --screen-filter crt`  
  
## Linux and Steam Deck  
Download the Linux build and run BattlezoneRecompiled-x86_64.AppImage (make it executable first if needed). Settings and saves go in ~/.config/bzrecomp (the AppImage can't be portable).  
  
On Steam Deck, in Desktop Mode, add the AppImage to Steam with "Add a Non-Steam Game", then play it from Gaming Mode.  
  
## Android  
Experimental. It needs Android 9 or newer, 64-bit ARM and Vulkan (older Mali GPUs like the Mali-G52 can't run the renderer). Download the .apk from the [Releases page](https://github.com/wootbeer/bzrecomp/releases), install it (Android may ask you to allow installs from your browser or file manager), start it and choose your ROM. There are on-screen touch controls, which hide while you use a gamepad; their size, opacity and aim direction are in Settings > Touch Controls. Uninstalling the app deletes its saves. If something goes wrong, long-press the app icon and tap Share log. To build it, see [android/README.md](android/README.md).  
  
## Building  
See [BUILDING.md](BUILDING.md).
  
## Changelog  
See [CHANGELOG.md](CHANGELOG.md).
  
## Issues and Limitations

Known:  
- Beta status. Tested on Windows, Linux and Android.  
  
Else:  
- Please see the “Issues” section in GitHub.  
  
## Credits  
- [N64Recomp and N64ModernRuntime](https://github.com/N64Recomp) by Mr-Wiseguy
  and contributors, which this port is built with
- [RT64](https://github.com/rt64/rt64) by Dario and contributors, the renderer
- [RecompFrontend](https://github.com/N64Recomp/RecompFrontend) by the N64Recomp
  contributors, the launcher and input layer
- [n64sym](https://github.com/shygoo/n64sym) and
  [rabbitizer](https://github.com/Decompollaborate/rabbitizer), used by the
  function analysis in `tools/`
- The CRT filter is based on Timothy Lottes' CRT shader, and the LCD filter on
  LCD3x by Gigaherz (both public domain)
- [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB), the
  controller list
- The [Exo 2](https://github.com/googlefonts/Exo-2.0) font by the Exo 2 Project
  Authors (SIL Open Font License)

## License  
The project's own code is GPL-3.0; see [COPYING](COPYING). The game itself remains
the property of its rights holders.  

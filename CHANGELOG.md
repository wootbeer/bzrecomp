# Changelog  
  
## [0.1.4 Beta] - 2026-12-24  
  
### Added  
- Android version (experimental): Android 9 or newer, 64-bit. Touch controls with their own settings tab, gamepad support, and Share log when you long-press the app icon  
- Many more gamepads work without setting them up (the community controller list)  
- A message when the graphics driver stops responding, or when the game can't find its assets folder, instead of a crash  
### Changed  
- crash_log.txt now also covers crashes that used to close the game without one  
### Fixed  
- RT64 texture packs (.rtz) now load. They could be installed from the Mods tab, but never showed up in the list  
- Security: a mod .zip made to do so could write files outside the mods folder when installed from the Mods tab  
- Voices and other sounds could cut out right after they started when the graphics were slow, mostly on phones  
- Mods install from a .zip that has them in a folder  
- On Windows with display scaling (4K TVs), the picture could be cut off  
- On Windows, the game could close at launch from a folder with special characters in its name  
- On Linux, `--help` waited for a click on a message box  
  
## [0.1.3 Beta] - 2026-12-11  
  
### Added  
- Command line options for almost every setting, the cheats and the hacks (`--help` lists them)  
- `--play` to skip the launcher and start the game, `--rom` to pick the ROM  
- About tab in the settings with the credits and a link to my GitHub  
- Drop the ROM onto the game's exe to select it  
### Changed  
- New installs keep their settings and saves in the game's folder (portable). Existing settings are left where they are  
### Fixed  
- The game no longer closes on launch with DS4Windows running and a PlayStation controller connected  
  
## [0.1.2 Beta] - 2026-11-10  
  
### Changed  
- Much lower CPU use: the game no longer keeps a CPU core busy while it waits, for better battery life on handhelds like the Steam Deck  
  
## [0.1.1 Beta] - 2026-11-02  
  
### Added  
- Bloom option, the green HUD doesn't glow  
- Texture Filtering and HUD Filtering options: Sharp draws them with sharp pixels  
- Menus Only option for the screen filter  
- Cheats tab with the game's own codes as toggles  
- Hacks tab with GameShark codes  
### Changed  
- crash_log.txt now names the cause of more crashes  
  
## [0.1.0 Beta] - 2026-10-14  
  
### Changed  
- No black border around the screen  
- Modern gamepad layout by default, remappable  
- Smoother ground and text at high resolutions  
### Added  
- Widescreen, with the HUD on the screen edges  
- High resolutions and frame rates  
- Screen filters: CRT, Scanlines, LCD  
- Keyboard and modern gamepad support  
- Local multiplayer with up to 4 controllers  
- Saves stored as standard Controller Pak files  
- crash_log.txt generates upon crash  
- Linux and Steam Deck build (AppImage)  

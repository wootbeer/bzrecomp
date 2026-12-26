# Progress / Roadmap

The goal is the original game, running natively: fixes are limited to what the
PC port needs (timing, rendering and runtime differences from the N64), and
leave the game's own behaviour, look and balance alone.

## Working (Windows; also checked on Linux)

- Boot: Controller Pak check (creates the save note), copyright screen
  ("Expansion Pak detected"), Crave and Climax logos, title screen.
- Attract-mode demos (in-game 3D, every few logo cycles).
- Menus: single player, campaign and mission select, multiplayer setup, the
  Rumble Pak prompt.
- Training, the first commander missions (completed, with the next mission
  unlocking after saving) and campaign missions.
- Local multiplayer: 2- and 4-player split screen.
- Saves: Controller Pak emulation, standard `.mpk` files (from btgarecomp).
- Audio: the game's standard libultra `aspMain`, recompiled from the ROM.

## How this game differs from BattleTanx (and what was done)

- **Code layout.** A small boot segment (0x80028400) plus three modules the
  game's own segment table (0x80057A30) loads one at a time at 0x8010FFE0
  (menus, in-game, a small third), and 44 mission code blobs the in-game
  module loads at 0x801FD150 (94-entry table at 0x801F9C90). Each is an overlay
  section; `src/game/modules.cpp` tells the runtime which is loaded, from the
  game's ROM-read helper.
- **Function boundaries** come from a recursive-descent finder
  (`tools/find_functions.py`), not a gap-to-next-symbol split, so functions only
  reached through pointers don't merge into their neighbours (BattleTanx's
  biggest source of crashes). Data interleaved with code (jump tables, strings,
  floats) is told apart by what compilers never emit.
- **Busy-waits** are found by `tools/scan_spin_loops.py` and get yield hooks
  generated into the config (36 sites: an inlined wait-for-frame is
  everywhere), instead of one crash at a time.
- **Jump tables N64Recomp can't decode** (a table pointer stepped through in a
  loop) get their targets from the finder via a new `jr_targets` config option
  (`lib-patches/N64ModernRuntime/N64Recomp/0002`).
- **Divide by zero** gives MIPS results in all generated code
  (`lib-patches/.../0001`), instead of ~100 per-site hooks.
- **Direct RDP command lists** (`osDpSetNextBuffer`, unimplemented in the stock
  runtime) are drawn through RT64's raw-RDP path. The game clears the depth
  buffer and next framebuffer this way before each 3D frame; those lists run in
  the next task's RT64 workload so the depth clear is recognized
  (`lib-patches/N64ModernRuntime`, `RecompFrontend`, `rt64/0002`).
- **In-game video mode.** Menus run 320x240, but in-game the game switches to a
  640x240 mode (pixels half as wide as they are tall). RT64 assumed square
  pixels, so the picture came out squashed to 2.67:1 and Expand did nothing;
  `lib-patches/rt64/0004` takes the VI's pixel shape into account.
- **Widescreen (Expand).** The game clips its 3D view and full-screen layers
  16 pixels in from each edge, inside the TV overscan, but clears the whole
  width. RT64 only widened draws that span the full width, so the 3D view stayed
  4:3 between widened layers. `lib-patches/rt64/0006` lets draws that stop
  within a small margin of the edges count as full-width.
- **Widescreen HUD.** In Expand, the radar and unit menu are anchored to the
  left edge and the weapon panel to the right (RT64 extended GBI commands
  written into the game's display lists from hooks: `src/game/widescreen_hud.cpp`).
  The HUD is a list of C++ element objects drawn through virtual calls, and
  all text is queued and drawn in one batch, so each element and each string
  is anchored as a whole. The unit icons, counters, crosshair and message box
  stay centred. Anchored drawing is clipped to the (widened) 3D view area,
  so HUD pieces the game parks in the TV overscan border stay hidden.
- **TV-safe frame.** In game, the game clips its view 16 pixels in from the
  sides and 8 from the top and bottom, which an N64's TV hid in its overscan
  and a PC display shows as a black frame. RT64 crops it at presentation
  (`lib-patches/rt64/0007`); the game still renders the same.
- **Ground jitter.** The ground grid is rebuilt every frame relative to the
  camera, with the camera position truncated to whole vertex units once for
  the whole grid, so the ground shifted by up to a unit per frame against
  everything else (invisible at N64 resolution, a visible shake upscaled).
  Hooks in the three ground builders load a modelview that undoes the error
  (`src/game/terrain_precision.cpp`). That modelview is tagged for RT64's
  frame interpolation to skip: only this frame's correction fits this frame's
  vertices, and blending it with last frame's (which wraps by a whole unit)
  brought the shake back once objects stopped being snapped (below).
- **Screen shake at Display refresh rate.** The game keeps the camera's
  rotation in the projection matrix (which RT64 interpolates) and its position
  in every object's matrix, so all object matrices move together whenever the
  camera does. RT64's automatic position interpolation divided an object's
  speed by how well its direction matched the last frame's, so whenever the
  camera's motion turned or reversed (driving, firing), most objects read as
  jumping and were snapped instead of interpolated for that frame: the scene
  shook against the interpolated camera. `lib-patches/rt64/0008` snaps only
  on a real jump (over 10x the last frame's speed, and over 50 units). On a
  drive-and-fire run, snapped objects went from 415 to 12, all at scene cuts.
- **Interpolation IDs** (`src/game/interpolation_ids.cpp`). Snapping had
  been hiding RT64's wrong guesses at which object was which (the matrices
  come from a pool rebuilt each frame): with it gone, a new bullet flew out of
  the player's back, shadows swelled and snapped back, and now and then an
  object paired with one across the map swept over the screen. Every object
  is drawn by `func_8002DC40` (per render item, from the depth-sorted buckets
  of `func_8002FFFC`), its ground shadow by ovl1 `func_80129CE0` and smoke and
  debris particles by ovl1 `func_80166810`; hooks there tag each with a
  gEXMatrixGroup whose ID is the render item's (or particle's) address,
  always interpolated, and set RT64's default group back after. Items are
  reused, so an item whose world position breaks from its predicted path gets
  a new generation in its ID and is drawn where it is instead of being
  blended from its old owner. Flashes and glows (ovl1 `func_80164B80`) are
  tagged the same way. Beams, the plasma rifle's bolt among them (ovl1
  `func_801A3F60`, walked by `func_8019F6D4`), are 8 vertices written in
  camera space under the camera's own matrix, so they stayed at the newest
  game frame while the soldier firing was drawn between frames, and came out
  of his back: each now gets its own group with vertex interpolation and its
  own transform (the camera matrix reloaded around it).
- **One-frame widescreen glitch** (`lib-patches/rt64/0009`). Every half
  minute or so, in Expand only, one frame lost its widescreen adjustment: the
  HUD drew about 1.33x wider around its anchors and the 3D view changed
  framing. The game sometimes sets a small scissor entirely off-screen (around
  x = 1000 on a 640-wide frame, for a marker past the screen edge), and RT64
  folded it into the frame's overall scissor, which is what decides whether
  draws span the screen in Expand. Only the part of a scissor on the
  framebuffer counts towards it now; drawing is unchanged.
- **Culling in widescreen** (`src/game/widescreen_culling.cpp`). The object
  cull and the effect checks measured the view with its 4:3 width, so things at
  the sides of a widescreen view vanished before the screen edge; both are
  widened by the widescreen factor (about 3% of object checks are kept only by
  it in a 16:9 run). The ground is built to cover the view's footprint, worked out
  by the camera setup (`func_8002B8FC`) from the 4:3 width, and its builders
  skip cells by the same 4:3 slope, so it ended short of a widescreen view's
  sides (plain to see in split screen, where hills were cut off at the
  edges); the footprint's corners and the builders' slope are widened too.
- A Draw Distance option was tried and removed (only about 15% further with the
  game's ground grid); see docs/DRAW_DISTANCE_NOTES.md.
- **Screen filters** (Graphics tab, Screen Filter: None, CRT, Scanlines,
  LCD), ported from the Turok: Rage Wars recomp (`lib-patches/rt64/0010`, its
  0005): CRT from Timothy Lottes' CRT shader, LCD from LCD3x, both public
  domain, in RT64's video pass and lined up with the N64's lines at any
  resolution. Set each frame from the option (`src/main/main.cpp`).
- **Bloom** (Graphics tab, `lib-patches/rt64/0011`, from the Sin and
  Punishment and BattleTanx ports): a glow around bright, strongly coloured
  parts of the final picture. The HUD is drawn into the same picture, so its
  colours (pure green, and its sky blue) are kept from glowing.
- **Texture Filtering, HUD Filtering, Menus Only** (Graphics tab, from the
  Sin and Punishment port). Sharp draws the world's textures, or the HUD,
  text and menus, with point sampling: each graphics task's display lists
  are walked before osSpTaskLoad and the texture filter commands set to
  point (`src/game/texture_filter.cpp`); a command belongs to the HUD if a
  rectangle is the first thing drawn after it. Menus Only shows the screen
  filter only while the menu module is loaded.
- **Cheats and Hacks tabs** (`src/game/cheats.cpp`). The game's own codes
  are button combinations entered in the menus, checked against a table at
  0x8012D000 that gives each a flag byte (0x8006A1C0-C6, 0x8006A1F5); the
  flags' readers show what each does (free buildings, infinite armor and
  ammo, free satellite, reveal all units, game speed 1.5x and 2x, level
  select). The toggles keep a flag set. GameShark codes are written on each
  pass of the controller thread; the in-game module's addresses only while
  it's loaded, since the menu module loads into the same memory.
- **Lib-patches as a set** (`cmake/ApplyLibPatches.cmake`). Patches can
  build on each other, so a stamp records which are applied (by content) and
  a fingerprint of the patched tree; when either changes, the submodule is
  reset and all of its patches are applied again.
- **CPU use while waiting** (`src/main/scheduler_workaround.cpp`, after
  the BattleTanx port's round 188). The main game thread ("Game 50") used a
  whole core at all times: the per-frame graphics setup (`func_8002B12C`)
  waits in one of the busy-wait loops hooked by `tools/scan_spin_loops.py`,
  and the hook (`bz_yield_via_priority_drop`) drained the external messages,
  handed off and returned at once, so the loop called it back to back. Now,
  once back-to-back calls (under 1 ms apart) have gone on for 2 ms, each
  further call first sleeps until the next external message (at most 1 ms),
  then drains and hands off as before; shorter runs never sleep. Measured
  here (`top -H`, Expand, Display rate), the main thread went from 91.6% of
  a core to 1.4% on the title screen, 90.4% to 2.4% in the attract demo,
  and 89.0% to 2.2% in the first commander mission; the game boots, goes
  through its menus and plays the same, with no audio resyncs.
- **Portable by default and the command line** (`src/main/cli.cpp`).
  Before the settings folder is registered, `portable.txt` is made in the
  game's folder when the game was started from its own folder, isn't an
  AppImage, and has no settings in the usual place yet (an existing player's
  `%LOCALAPPDATA%\bzrecomp` or `~/.config/bzrecomp` keeps being used). After
  `recompui::config::finalize()` the command line is read: every visible
  option of the General, Graphics, Sound, Cheats and Hacks tabs by its id with
  dashes (plainer names for the graphics ids and the volume), checked against
  the option's values; `--rom` (`recomp::select_rom`, the wide path on
  Windows), `--play` (passed on as the runtime's `--game bz`),
  `--save-settings` and `--help` (made from the schemas; shown in a message
  box too, since the Windows Release build has no console). Graphics changes
  go to `ultramodern::renderer::set_graphics_config` as the tab's own apply
  does. A mistake shows what was wrong and quits.
- **RT64 texture packs (.rtz)** (`register_texture_pack_type()` in
  `src/main/main.cpp`, from the Sin and Punishment port). recompui can load
  them and its installer accepts them, but the project has to register the
  format with the mod loader; without that the log said "Skipping non-mod" and
  the Mods tab stayed empty. A pack without a mod.json is named after its file:
  `lib-patches/N64ModernRuntime/0003` uses UTF-8 for that and for its settings
  file, as `string()` throws on Windows for names outside the system's code
  page. Tested on Linux, headless, with made-up flat-colour packs on the
  "create game note" prompt (its two textures: 3b335855302e70aa and
  fd54fafb62faecd8), old and new build on the same files: listed, textures
  replaced, off and on, two packs reordered by dragging, a Japanese file name,
  textures inside an .nrm. A plain .nrm (mod.json only) still loads. Not
  tested: Windows (the file name fix matters only there), Android, the Install
  Mods file picker, an .nrm with code, a real texture pack.
- **Mod installer stays in the mods folder** (`lib-patches/RecompFrontend/0011`,
  after millianhero's 0033). It joined a zip entry's whole name to the mods
  folder, so `../../x.dll` was written outside it. Now only the name after the
  last `/`, `\` or `:` counts; folders and `._` files are skipped, and a second
  entry with the same name (ignoring case, for Windows) is refused. Checked by
  running the real installer code, old and new, on made-up zips on Linux; not
  through the Install Mods file picker, nor on Windows or Android.
- **nfd quits only if it started** (`lib-patches/rt64/0028` and `main.cpp`).
  `NFD_Quit()` aborts without D-Bus in nfd's portal backend. Our Linux build
  uses the GTK one, where it does nothing, so no build of ours did this.
- **Gap check before 0.1.4** against the PaxDino port: the controller list
  (`assets/gamecontrollerdb.txt`), a message on a lost graphics device, per-monitor
  DPI on Windows, a check for `assets/`, crash reports for `abort()` and stack
  overflows, none once quitting has started, and a crash log folder path that
  can't throw. Tested on Linux only: `--help`, missing assets, abort and
  segfault reports, a clean quit. The Windows build runs; its new messages and the
  lost-device one aren't tested. CPU use was measured in the launcher and at the start of the
  game: the game's own threads take a few percent of a core, so nothing there
  to speed up.
- **Sounds cut off while drawing is slow** (`lib-patches/N64ModernRuntime/0004`),
  reported as voices cutting out on Android. The game's audio dispatcher
  (`func_8002A818`) yields a running graphics task and waits for its SP message
  before it runs an audio task. ultramodern sent that message only when its
  graphics thread got to the task, so with that thread behind, no audio was
  made. It's now sent when the task is submitted. Reproduced on Linux by making
  each screen update take 20 ms: sound in 2 of 15 seconds before, all 15 after.
  Confirmed fixed on a phone. Ruled out: the audio microcode's vector code and the
  sound library with the ROM's voices give the same output on arm64 (qemu, NDK
  compiler) as on x86. `[BZ AUDIO] ran out of sound` in the log counts gaps.
- **About tab** (`src/main/about.cpp`): a recompui custom tab (`create_tab`)
  with the version from `main.cpp`, the author with a button that opens
  their GitHub (`SDL_OpenURL`) and the README's credits. A bare file on the
  command line (a ROM dropped onto the exe) is taken as `--rom`;
  `--framerate-limit` alone also sets Framerate to Manual; on Windows,
  `--help` prints to the terminal it was started from, if any.
- **Ground at higher refresh rates.** The main ground builder's grid is now
  built around a fixed anchor instead of the camera (`bz_terrain_begin_anchored`
  in `src/game/terrain_precision.cpp`), so a grid point keeps the same vertex
  from frame to frame and the camera's offset lives in the ground's matrix,
  which RT64 interpolates like everything else. The anchor moves only when
  the camera is 8192 vertex units (819 world units) away, with a new ID that
  frame.
- **Effect sprites in widescreen.** Smoke, puffs and explosions are billboard
  rectangles the game projects itself and culls at the 4:3 edge, clamping
  any that cross the left or top edge. Hooks in the two sprite drawers widen
  the cull and rewrite each sprite as an extended texture rectangle with its
  unclamped coordinates, drawn with the scissor opened to the widened view
  (`src/game/widescreen_sprites.cpp`).
- **Target markers in widescreen** (`src/game/widescreen_markers.cpp`). The
  brackets, names, distances and edge arrows over units and places are one
  HUD element (ovl1 `func_801ADCC0`) that hid markers, and pinned the arrows,
  at the 4:3 view's edges and drew them under the 4:3 scissor, so they were
  cut off at the old screen edge. In Expand its view rectangle is widened by
  the extra width on each side, its images, boxes and scissors are rewritten
  as RT64's extended commands with their unclamped coordinates (they can
  start left of the screen), and its text lines get a scissor and letters
  that reach the widened view (`widescreen_hud.cpp`). Only views that span the
  screen's width are widened (RT64 keeps four-player split screen 4:3), and
  each within its own view's height, so markers stay inside their player's
  view.
- **Text bleed.** Scaled, filtered rectangles (the in-game font) blended in
  the next row of their packed texture when upscaled, leaving dots under each
  letter; `lib-patches/rt64/0005` ends the sampled range at the last row the
  RDP itself samples.
- Smaller fixes in `battlezone.us.rev0.toml`: crt0's `break` (main returns under
  the runtime), uncached KSEG1 address constants, the developers' debug-output
  call (printed to stdout, `src/game/debug_output.cpp`), stubs for the game's
  own exception and cache code.

## Known issues

- In the turret view of the first campaign mission, the ground stops about 40
  pixels above the bottom of the screen, leaving a black band with the top edge
  of the turret model along the bottom. It isn't RT64 clipping (disabling all
  near clipping changes nothing), so it's most likely the game's own view;
  not yet confirmed against real hardware.
- Once, with a Controller Pak save present, a decompress got a bad destination
  (0xA0000000) and crashed. Not reproduced since the module unload-order fix.
- The plasma rifle's bolt passes through the soldier's back when fired on
  foot: the game spawns it at the soldier's own position and draws it from
  there (as on the original; checked with interpolation off).
- Widescreen HUD anchoring covers the gameplay HUD seen so far (training,
  the first campaign and commander missions); other vehicles' or modes' HUD
  elements may still sit in the centred 4:3 area. The message box and the
  split-screen HUD stay centred.
- Target markers move in steps of two of the game's pixels, a slight wobble
  at high resolutions (as on the original).
- Only the early missions have been played.

## Next

- Android (android/README.md, android/PLAN.md): runs; next are custom GPU drivers and
  performance hints, if a device turns out slow.
- Play through more missions.
- A bigger draw distance (docs/DRAW_DISTANCE_NOTES.md).
- Frame pacing at higher framerates.

## Where things are

| Path | What |
|---|---|
| `battlezone.us.rev0.toml` | N64Recomp config; its tail is generated by `tools/update_config.py` |
| `BattlezoneSyms/` | Symbol file and jump tables (from `tools/find_functions.py`) |
| `aspMain.us.rev0.toml` | RSP audio microcode config |
| `tools/bzlayout.py` | ROM layout: segments, modules, mission blobs, known names |
| `tools/regen.sh` | Regenerate symbols, config tail and RecompiledFuncs/ |
| `src/main/` | Frontend: window, audio, input, config, crash reporting |
| `src/game/` | Game-specific code: module loading, pak HLE, debug output |
| `lib-patches/` | Patches to the submodules, applied at configure time or by `cmake/apply_lib_patches.cmake` |

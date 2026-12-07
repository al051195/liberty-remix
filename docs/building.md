# Build by hand

```bash
brew install cmake ninja sdl3 ffmpeg llvm@22 glslang spirv-cross python
git clone --branch liberty https://github.com/Awis13/x86recomp vendor/x86recomp
git -C vendor/x86recomp checkout "$(cut -d' ' -f2 X86RECOMP)"
export GTAIV_GAME_DIR="/path/to/Grand Theft Auto IV"

cmake --preset release && cmake --build --preset release   # the lifter and runtime
tools/lift.sh                                              # the game's code to C++ (generated/)
cmake --preset release && cmake --build --preset release   # the game
```

The app is `out/build/release/Liberty Pro Max.app`; the plain executable,
`out/build/release/gtaiv --game-dir "$GTAIV_GAME_DIR"`, starts without the
launcher. For the app's icon, before the last build (with Pillow):
`python3 tools/make_ios_icon.py "$GTAIV_GAME_DIR" out/icons --mac`.

Building and testing: `cmake --preset release -DGTAIV_TESTS=ON`, build, then
`ctest --test-dir out/build/release`. That runs the port's unit tests and the
tools' Python tests (`python3 -m unittest discover -s tests` runs those
alone).

For the iPad, after that: `tools/apple_deps.sh`, `cmake --preset iphoneos &&
cmake --build --preset iphoneos`, then `tools/ios_profile.sh`,
`tools/make_ios_icon.py`, `tools/ios_bundle.sh <device>` and
`tools/ios_push_game.py` (each script says what it takes; `install-ios.sh`
runs them in order). The iPhone takes the same build and the same steps.

For the Apple TV, the same with `PLATFORMS=tvos tools/apple_deps.sh`, the
preset `appletvos` and `PLATFORM=tvos` for `tools/ios_profile.sh` and
`tools/ios_bundle.sh`. Its icon is layered: after `tools/make_ios_icon.py`,
`tools/make_tvos_icon.py out/icons` (with Pillow) writes an asset catalog
to `out/icons/tvos` with the mark and the black background as separate
parallax layers (400×240 at 1× and 2×, 1280×768), the Top Shelf images
(1920×720 and 2320×720, at 1× and 2×), and a flat preview,
`out/icons/icon-tvos.png`; `tools/ios_bundle.sh` compiles the catalog into
the app. A second argument uses other artwork than `out/icons/icon1024.png`.
Like everything in `out/`, none of it is in the repository.

## How it works

- `symbols/` holds the addresses and names of the game's functions (exported
  from Ghidra), and `manifest/gtaiv.manifest` lists this port's changes to the
  game. The lifter reads both and writes the game's code as C++ into
  `generated/`, which is never committed.
- `manifest/native.list` names the hottest functions; `tools/x86n.py`
  translates them from your `GTAIV.exe` into plain C++ (registers as local
  variables, flags only where read) for speed.
- `src/` is the port: the game's settings and fixes, the launcher, the
  protection layer and Games for Windows Live answered offline, thread
  priorities, and the FusionFix and ZolikaPatch fixes.
- `src/launcher_mac.mm` and `src/launcher_ios.mm` are the two launchers;
  `src/launcher_options.h` the options they share.
- The Metal renderer, audio and Windows layer live in x86recomp, on the
  [`liberty`](https://github.com/Awis13/x86recomp/tree/liberty) branch pinned
  in `X86RECOMP`.

## Speed

Measured on an M3 Pro at 3440×1440, maximum settings, on the same street:

| Stage | fps |
|---|---|
| First build, generic SDL GPU renderer | 20–52 |
| Own Metal renderer | 34–88 |
| Native SSE math, host CRT math, PGO, ThinLTO | 71–83 |
| Physics and job threads helped by the main thread, 397 hot functions translated to plain C++ | about 90 on average |

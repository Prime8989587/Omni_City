# OMNI_VERSE v5.0 — Build Guide

A living-civilization simulation in a single `main.cpp` (C++17 + [Raylib](https://www.raylib.com/)).
No external assets — every sprite, tile, planet and UI panel is drawn procedurally.

- **Target:** 1280×720, 60 FPS (`SetTargetFPS(60)`)
- **Source:** one file, `main.cpp`
- **Dependencies:** Raylib + the C++ standard library only

---

## Windows (w64devkit + Raylib) — primary target

The exact command the project is built with:

```bat
C:\raylib\w64devkit\bin\g++.exe -O2 -std=c++17 -o omniverse.exe main.cpp ^
    -IC:\raylib\w64devkit\x86_64-w64-mingw32\include ^
    -LC:\raylib\w64devkit\x86_64-w64-mingw32\lib ^
    -lraylib -lopengl32 -lgdi32 -lwinmm
```

Or just run the helper script:

```bat
build.bat
```

`build.bat` honours two optional environment variables if your install differs:

- `RAYLIB_DIR` — the `x86_64-w64-mingw32` folder that holds `include\` and `lib\`
  (default `C:\raylib\w64devkit\x86_64-w64-mingw32`)
- `GPP` — full path to `g++.exe` (default `C:\raylib\w64devkit\bin\g++.exe`)

Then run:

```bat
omniverse.exe
```

---

## Linux (for development / verification)

Install a desktop Raylib (e.g. build it from source or use your distro's package),
then:

```sh
g++ -O2 -std=c++17 -o omniverse main.cpp \
    $(pkg-config --cflags --libs raylib) -lm
# or, linking a static raylib explicitly:
g++ -O2 -std=c++17 -o omniverse main.cpp \
    -I<raylib>/src -L<raylib>/src -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
```

The simulation core (world generation, the agent loop, ecology, A0, births/deaths)
performs **no** rendering calls, so it can be exercised headless for testing —
see the notes at the bottom.

---

## Controls

| Key | Action |
|-----|--------|
| WASD / Arrow Keys | Pan camera |
| Scroll Wheel / `+` / `-` | Zoom in/out |
| SPACE | Pause / resume the simulation |
| R | Regenerate the world (keeps settings) |
| ESC | Close panels, or step back to the menu |
| Left-click agent | Open the agent inspector panel |
| Left-click tile | Open the tile panel |
| Left-click + drag | Pan the camera |
| F1 | Toggle the debug overlay |
| T | Cycle time speed (1× / 2× / 4× / 8×) |

## Screens

`MENU → GLOBE (pick a region) → GAME`, plus a `SETTINGS` screen reachable from the menu
(population, world size, start region, effects toggles, and PERFORMANCE / BALANCED /
EXTREME presets — press **APPLY**, then PLAY).

---

## Performance notes

The architecture is built to scale to thousands of agents at 60 FPS:

- agents live in one `std::vector` and are never erased mid-frame — dead agents are
  flagged and compacted every 500 ticks;
- a chunk grid (`CHUNK_SIZE = 20`) gives O(1) neighbour queries and O(1) incremental
  moves (swap-and-pop);
- agent decisions are staggered (¼ of agents think per tick); movement is every tick;
- tiles and agents are frustum/chunk-culled to the visible camera bounds;
- ticks-per-frame are throttled by population (6 / 4 / 2).

## Headless testing (optional)

Because the simulation core never touches Raylib draw calls, you can include `main.cpp`
into a tiny harness that renames its `main`, then drive `resetSimulation()` / `stepSim()`
for many ticks under AddressSanitizer/UBSan to validate memory-safety and the chunk
spatial-index invariants without opening a window.

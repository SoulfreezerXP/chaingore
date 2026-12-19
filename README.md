# ChainGore

[Play ChainGore](https://soulfreezerxp.github.io/chaingore/) · [Builds](https://github.com/SoulfreezerXP/chaingore/actions)

Isometric 3D C++23 game prototype using Emscripten 4.0.21 and WebGL2. No external game engine. Fixed 50 Hz simulation, interpolated rendering, static GLB models, hierarchical game objects, normal mapping, collision, discrete destruction, instanced rendering and cached GPU resources.

## Build and play locally

Install Emscripten 4.0.21, CMake 3.25+, Python 3 (test fixtures), Node.js (tests) and LLVM 22 quality tools. Activate emsdk and run:

```sh
emcmake cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
python3 -m http.server 8765 --directory build
```

Open http://localhost:8765/ in a WebGL2 browser. Runtime PNG, GLB and music files are already checked in under assets/. CMake packages them without asset generation or conversion. The separate authoring workspace is not a build dependency.

## Checks

```sh
cmake --build build --target tidy-check
node build/collision-tests.js
(cd build && node static-mesh-tests.js)
node build/effects-tests.js
```

Clang-Format is advisory. Browser tests use Playwright and pngjs. See assets/models/README.md for the model package contract and assets/CREDITS.md for art credits.

## Controls

WASD/arrows move, Space attacks, Q/E adjust saw length, R resets, B emits a test particle burst, G toggles animation blending (on by default). The scene and art are work in progress. Discrete destruction is not full rigid-body physics.

# Top-down game architecture

The existing collision Object / ObjectChunk / CollisionShape model is unchanged.
The simulation composes concrete Player and Saw objects; each owns its behavior
and references its geometry by ID in the shared CollisionWorld. The Player
owns its movement intent and animation cursor. The Saw owns its motor, rotation,
chain and cut-emission policy. The CollisionHandler handles generic collision
queries and constrained pose changes, with a blocking predicate supplied by gameplay.
ParticleSystem owns live particles and stains. Scene owns level setup, environment art, and three Enemy objects. Each enemy owns a short patrol and retains the original destructible geometry. Game coordinates simulation and render order.
Renderer collects instances without updating the game. The browser uploads three
same-sized sprite-sheet layers once into a WebGL 2 texture array; frame selection
uses numeric layer and rectangle data. Canvas fallback uses the same sheets.
The original demo artwork uses two player sheets and one environment sheet, with eight walk poses. Furniture and walls sample texture regions only for surviving collision cells. The saw texture fits its original cutting envelope; chain teeth remain independently animated.
No runtime atlas packing, generic FSM, RK4, render interpolation or old engine code.

The fixed production simulation rate is 120 Hz. Input events are drained in
arrival order before each tick; held-key resolution is independent on each axis.
A complete press and release between ticks can leave no held movement intent.
One-shot gameplay actions will need their own explicit edge semantics when added.
The step API still accepts variable dt for the existing bot tests. Existing
movement and cutting algorithms, including straight drilling assistance, are
preserved. Player visual facing still follows the saw as in the previous demo;
static terrain remains scene geometry. The three humanoid targets patrol horizontally within a short range and stop on damage. The regression bot keeps the original fixed target positions. No claim of final architecture or measured performance.

## State and presentation

Player::update advances its own animation by elapsed simulation time, with a
continuous cursor into the existing preexpanded sequence (120 slots per clip
second). The original clip duration is preserved. The selected frame is stored
inside WalkAnimation; movement commands select idle/walk without advancing time.
Saw prepares its local tooth positions in update. Object draw methods are const
and accept a small rendering target API by template; no backend inheritance or
GPU dependency is required. A native test uses an alternative counting sink.
Both Player and Saw receive the same CollisionHandler by constructor reference.
Game preserves the established interleaving of movement and cutting; the objects
remain separate, and no composite actor framework is introduced.

Optional developer tools (LLVM 18 or newer recommended):

```sh
clang-format -i src/*.h src/*.cpp tests/*.cpp
clang-tidy src/experiment.cpp -- --target=wasm32 -std=c++23 -ffreestanding -fno-exceptions -fno-rtti
clang-tidy tests/collision_world.cpp tests/object_state.cpp -- -std=c++23
```

These configurations are not mandatory build steps. Existing files are not
mass-formatted; diagnostic findings can be addressed in focused changes.

## Pixel grid

The canvas drawing buffer stays at 960 x 540, independent of CSS size and device
pixel ratio. The completed frame is scaled by the browser with normal filtering.
Nearest-neighbor atlas sampling takes place at logical resolution. The Renderer
rounds the presentation camera to whole logical pixels; the shader light uses
that same origin. Simulation coordinates and collision remain unrounded.

## Visual prototype with roof and music

BuildingVisual owns a local interior region and roof visibility. Scene updates it from the final player position after simulation, and submits its roof after the world and effects. No generic render-layer framework or new building collision shape. The three texture-array sheets are now 1024 x 512; furniture artwork is mapped from its full image to the surviving geometry as before. The test MP3 is embedded in the standalone HTML and loops after user interaction, with the existing sound toggle. Simulation and collision dimensions are unchanged.

## Crowd playtest

Normal play creates 55 Enemy objects: 50 outdoor walkers, four walking indoor inhabitants and one standing inhabitant, using four shared whole-object sprite variants. Each has an independent WalkAnimation cursor, bounded patrol and geometry in the existing CollisionWorld. The conservative 2-unit mask is the union of authored poses. Intact characters draw one full frame; damaged characters freeze and draw surviving texture regions using chunk/quad offsets. Existing bot mode deliberately retains the original three stationary targets and original geometry for deterministic regression coverage. No new AI, combat, actor collision policy or general framework. Object and quad pool limits increased for the crowd; texture array has four layers (8 MiB).

## Technical playtest pass

The guide bar narrows to 20 units inside the existing 58 x 24 housing envelope; chain path and fine geometry agree. Normal Player movement blocks on surviving humanoid collision shapes, NPC motion blocks on the Player, and the original regression scenario retains its previous collision policy for historical route tests. NPC-to-NPC collision is unchanged. Remaining inhabitants are counted by surviving fine geometry; the HUD reaches LEVEL COMPLETE when none remain. ParticleSystem draws textured droplets, stains and small debris while CutEffect retains emission ownership. Renderer submits up to eight visible point lights as generic data; fragment shader applies ambient and colored radial attenuation in the existing instanced pass, without shadow occlusion or a separate light buffer. Canvas fallback does not reproduce lighting. A fifth shared atlas holds the saw, ground accents and effect sprites (10 MiB texture storage total). No final art or architecture claim.

## Effect and audio tuning

GroundDecals replaces the append-only stain pool with a bounded 24-unit world grid. Each occupied cell owns one of the existing texture patches, growing locally; rendering visits only the visible cell range. It has no indoor exclusion. Cut contact also deposits a patch independently of the short-lived particle budget. Draw order is ground, decals, terrain, airborne effects, actors, roof. Irregular emission and time-limited bursts reuse CutEffect; active particles capped at 3000. Existing atlas and instance format unchanged. Web Audio uses revised synthesized engine harmonics and chain noise, with lower pitch and gain under cutting load, and a throttled reusable impact buffer. No sampled motor, new AI, actor overlays or gameplay changes.

## Completion and ground-mark playtest

Ground marks preserve individual landing positions and the previous small dark-red atlas region. The 32-unit buckets hold up to 24 marks, merging only near-identical deposits and replacing oldest local marks when full. No large growing grid patches, no atlas changes. CutEffect schedules short irregular waves over simulation time. Normal Enemy now owns explicit defeated state, with a provisional 25%-remaining-material threshold; residual collision shapes are cleared once on defeat. Legacy bot retains exact full-material criterion. The HUD displays a congratulatory message at zero remaining enemies and reset clears it. No asset files changed; artwork can be updated independently.

## Matching liquid particles and ground marks

The three 64 x 64 liquid regions in the existing effects atlas have new irregular artwork; every texel outside those regions remains unchanged. Both moving liquid particles and settled marks use BloodMark and the same atlas variant, position, size, orientation and opacity. Motion slows and the footprint broadens gradually before conversion. Ground marks retain bounded local storage (24 per 32-unit bucket), merge only near-identical same-variant marks, expire at 120 seconds and fade during the last 35 seconds. Expiration uses an amortized sweep of 32 cells per update; drawing visits visible buckets only. No new GPU resource or draw pass; no claim of baked textures or measured FPS. Existing effect waves and defeat rules remain intact. Default completion message is English.

## Effect density and audio accents

CutEffect retains the existing shared particle system and bounded storage. Stable per-target intensity varies ordinary emissions, and four independent simulation-time wave slots schedule short irregular accents. Both moving liquid sprites and ground marks retain the same texture, orientation and opacity. Larger varied decals/particles and debris replace smaller effects; the active pool remains capped at 3000 and the previous 120-second ground-mark expiry remains. No new atlas, texture baking, draw pass or gameplay change. A monotonic pulse counter lets the Web Audio host select reusable impact variations for delayed accents; actual defeat transitions select a heavier pop. Playback is throttled and mute/reset clear pending audio. The impact sound remains procedural, not recorded. No measured hardware FPS or subjective quality guarantee.

## Optional performance diagnostics

The normal renderer and game rules are unchanged. Add ?profile=1 to the top-down URL to show frame-time p95, CPU simulation/instance-building/host submission times, peak instance count and actual dropped submissions; GPU elapsed time is optional via EXT_disjoint_timer_query_webgl2 without a blocking gl.finish (unavailable or invalid samples are not estimates). The browser software-renderer profile is diagnostic only. CI also reports real normal-scene WebAssembly CPU workloads with 55 actors, idle patrols and a fixed cutting route, including actual cut/defeat/particle/mark counts. No arbitrary machine-dependent timing threshold. No new rendering pass or gameplay change.

## Completion stabilization and build identification

Normal enemies now resolve defeat at half or less surviving fine geometry (previously a quarter). The existing collapse clears all remaining collision geometry once and removes the actor from the objective and renderer. The regression bot retains its original full-removal rule. Boundary and 55-actor residual tests verify the count and collision cleanup. A build identifier is embedded in each generated playable HTML artifact: GitHub workflow run number and retry, or a local per-build-directory counter. The HUD displays it on its first line; reset does not change it. Local counters are not globally unique and a clean build directory starts a new sequence. No new rendering pass, asset changes or future-world systems.

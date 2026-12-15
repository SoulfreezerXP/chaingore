# Texas Chainsoldier Massacre — ISO 3D experiment

Independent experimental scene, based on the Develop build/platform/timing infrastructure.
C++23 / Emscripten 4.0.21 / WebGL2. No external game engine, model imports or external art.
Procedural textured geometry and normal maps, orthographic camera, depth test, instanced mesh batches,
50 Hz simulation, interpolated presentation, destructible modular masonry and bounded particle pool.
WASD/arrows move along world axes, Space triggers a single wind-up and swing, Q/E change saw length, B emits a 7000-particle test burst, R resets.
The character is a procedural placeholder; minimap outlines and HUD spheres are presentation mockups.
Collision is a simplified XY footprint; destruction is discrete, not full rigid-body physics.
This is not a product architecture or a hardware performance claim.
Performance overlay also reports cumulative TPS, maximum frame gap/CPU time per sample, and discarded simulation time. CPU timing is not GPU timing.

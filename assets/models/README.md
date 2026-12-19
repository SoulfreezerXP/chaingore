# Runtime model packages

Each model directory contains model.json and its finished GLB (or a procedural quad declaration). Optional local PNGs stay with the package; genuinely shared PNGs are in ../shared_textures.

The manifest uses a relative geometry path or "quad". Optional texture and normalMap specify relative PNG paths. Named materials override defaultMaterial. Bindings support alphaMode (opaque, mask, blend), alphaCutoff and other material properties accepted by Model3DLoader. Optional column-major 3x3 axisCorrection applies after GLB Y-up to engine Z-up conversion. Static GLBs may contain PNG buffer views or relative PNG files. Texture pixels use top-first RGBA8 rows; upload applies the engine V convention. Normal maps contain linear OpenGL tangent-space data.

All runtime files are versioned and ready to load. Do not generate or convert model assets as part of the game build.

For static models, optional `targetHeight` sets the final height in game units after axis correction. The loader uniformly scales all parts together and places the bottom center at the origin. Omit it to preserve the original scale and pivot. Instance scale remains independent. The player export uses +Z up and +X forward, so its correction maps decoded -Y to +Z and +X to -Y.

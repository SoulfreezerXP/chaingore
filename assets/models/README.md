# Runtime model packages

Each model directory contains model.json and its finished GLB (or a procedural quad declaration). Optional local PNGs stay with the package; genuinely shared PNGs are in ../shared_textures.

The manifest uses a relative geometry path or "quad". Optional `primaryColorTexture` and `primaryNormalTexture` specify relative PNG paths. The first stores RGBA surface colors, the second stores tangent-space normal directions in RGB. Named materials override defaultMaterial. Bindings support alphaMode (opaque, mask, blend), alphaCutoff and optional `primaryNormalScale` (default 1), `keyLightSpecularStrength` (default 0.075), `pointLightSpecularStrength` (default 0.12), and `textureContentSize` (width and height of a top-left texture region in pixels). Optional column-major 3x3 axisCorrection applies after GLB Y-up to engine Z-up conversion. Static GLBs may contain PNG buffer views or relative PNG files. Texture pixels use top-first RGBA8 rows; upload applies the engine V convention. Normal maps contain linear OpenGL tangent-space data.

All runtime files are versioned and ready to load. Do not generate or convert model assets as part of the game build.

For static models, optional `targetHeight` sets the final height in game units after axis correction. The loader uniformly scales all parts together and places the bottom center at the origin. Omit it to preserve the original scale and pivot. Instance scale remains independent. The player export uses +Z up and +X forward, so its correction maps decoded -Y to +Z and +X to -Y.

## Material terminology

The manifest and C++ use the same material property names. GLB import maps glTF `baseColorTexture` to `primaryColorTexture`, `normalTexture` to `primaryNormalTexture`, `normalTexture.scale` to `primaryNormalScale`, and `baseColorFactor` to `baseColorFactor`. The last is a linear RGBA multiplier, currently imported from GLB rather than configurable in the manifest.

The secondary surface uses `secondaryColorTexture`, `secondaryNormalTexture` and `secondaryNormalScale`. `blendMaskTexture` stores the blend weight in its red channel (0 = primary, 1 = secondary). These secondary-surface properties are currently configured in C++ for terrain and vertical blends, not in model.json. The current shader blends both color and normal direction before lighting. The primary color factor and vertex color apply to the primary color before this blend. No metallic/roughness lighting model is implemented. Both specular strengths control additive reflections, not roughness. The naming migration does not change rendering or supported import features.

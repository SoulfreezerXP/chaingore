# Runtime model packages

Each model directory contains model.json and its finished GLB (or a procedural quad declaration). Every model package is self-contained: all external PNGs and geometry files belong to its own directory, or images are embedded in its GLB. Do not reference other model packages or the procedural surface/effect texture directory. The engine-wide TextureStore assigns IDs to decoded images and TextureAtlas resolves these IDs to GPU storage; this does not imply shared asset dependencies. Multiple GameObjects continue to reference one immutable Model3D. Each ModelMesh contains its geometry and Material; the optional Skeleton belongs to Model3D.

The manifest uses a relative geometry path or "quad". Named materials override defaultMaterial. GLB images may be embedded PNG buffer views or relative PNG files. Texture pixels use top-first RGBA8 rows; upload applies the engine V convention. Normal maps contain linear OpenGL tangent-space data.

All runtime files are versioned and ready to load. Do not generate or convert model assets as part of the game build.

For static models, optional `targetHeight` sets the final height in game units after axis correction. The loader uniformly scales all parts together and places the bottom center at the origin. Omit it to preserve the original scale and pivot. Instance scale remains independent. Optional column-major 3x3 `axisCorrection` applies after GLB Y-up to engine Z-up conversion. The player export uses +Z up and +X forward, so its correction maps decoded -Y to +Z and +X to -Y.

## Materials

Each ModelMesh contains one Material with an ordered vector of MaterialLayer entries. GLB import fills layer zero from glTF baseColorTexture, normalTexture and normalTexture.scale; baseColorFactor becomes Material.color. JSON can override these properties or add layers. A missing layers array preserves imported layers; a supplied nonempty array resizes the list and overrides individual existing fields at the corresponding index. A null texture clears an imported reference. The default material has one layer with no images.

Example (all paths model-local):

```json
{
  "geometry": "quad",
  "color": [1, 1, 1, 1],
  "layers": [
    {"colorTexture": "grass.png", "normalTexture": "grass-normal.png"},
    {
      "colorTexture": "soil.png",
      "normalTexture": "soil-normal.png",
      "blendMaskTexture": "paths.png",
      "blendWeight": 1,
      "textureMapping": {"projection": "ground", "frequency": 0.25},
      "blendMaskMapping": {"projection": "ground", "uvTransform": [0.5, 0.5, 0.02, 0.02], "clampU": true, "clampV": true}
    }
  ]
}
```

- Material: color (linear RGBA multiplier, defaults to white), alphaMode (opaque/mask/blend), alphaCutoff (0.5), keyLightSpecularStrength (0.075), pointLightSpecularStrength (0.12).
- MaterialLayer: colorTexture, normalTexture, blendMaskTexture (optional PNG references), normalScale (1), blendWeight (1), textureMapping, blendMaskMapping. Missing color is white; missing normal is neutral. Layer zero defines coverage and cannot have a blend mask or non-unit blend weight. For later layers, mask red multiplied by blendWeight determines the interpolation weight (no mask = 1).
- TextureMapping: projection (mesh/world/ground/scaled, default mesh), frequency (1), uvTransform (offset.xy, scale.zw, defaults to [0,0,1,1]), clampU/clampV (false). Optional textureContentSize on a layer converts a top-left pixel region into the color/normal UV transform.
- Surface RGB and mapped normals blend before lighting; Material.color and interpolated vertex color multiply the combined RGB. Layer zero alpha multiplied by material and vertex alpha determines coverage. The instance color/emission path is unchanged.
- The current OpenGL backend supports one or two layers, rejecting higher counts explicitly. The CPU representation is a vector, not two fixed material fields. Terrain and vertical wall blending use this same representation, with existing procedural weight rules. Geometry organization of terrain is unchanged.
- No metallic/roughness lighting model is implemented. No new animation or instance-color behavior is introduced.


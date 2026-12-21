# ChainGore native assets — version 1

The asset root is passed to ModelLoader. Coordinate system: Y up, metres,
right-handed (glTF convention: +Y up, +Z model front; XZ ground plane). UVs and PNG row order use top-left origin.

## Generated reference players

Both models were freshly compiled from unchanged source GLBs using
SoulfreezerXP/chaingore_asset_generation@ce79e37c63801cb01bd30f508db6fbc12ad3d173.
The TripoSR material reference was subsequently migrated to the mandatory
material contract (compiler revision 1ad5aa23f07020532b304e46eb778894b2f08f21);
its mesh binary is unchanged. No GLB is needed at runtime.

```text
assets/
├── models/player_ext/
│   ├── model.json
│   ├── meshes/mesh_0.bin
│   ├── meshes/mesh_1.bin
│   ├── bones.bin
│   ├── animations.bin
│   └── LICENSE.txt
├── models/player_triposr/
│   ├── model.json
│   └── meshes/mesh_0.bin
├── materials/
│   ├── player_ext_material_0/material.json
│   ├── player_ext_material_1/material.json
│   └── player_triposr_material_default/material.json
└── textures/  (empty)
```

- player_ext: Quaternius Universal Animation Library Standard (CC0,
  see LICENSE.txt); default sourceUp Y, scale 1.0, normals smooth
  (existing normals preserved); 2 parts, 67 bone/node records, 43 animations.
- player_triposr: existing library/models/imported-player/source.glb
  (Git blob 14a3b3d875415d002cc3f76fde84451a8bb4d5eb);
  explicit sourceUp Z, default scale 1.0 and normals smooth.
  1 part, 23,185 vertices with vertex colors and generated normals.
  No explicit source material, textures, rig or animations. A neutral
  white material is supplied at import; vertex colors are preserved.
  No automatic height normalization or pivot adjustment.

The import verified mesh lengths and indices, unit normals, XYZ bounds,
material references, and bone/animation counts. The automated C++ test
loads both models. Visual orientation, rendering and animation playback
are separate future checks. The external model has a Y extent of about
1.829 m in its T-pose; the TripoSR source has a Y extent of about 0.938 m
after axis correction at scale 1.0.

Actual player_ext/model.json:

```json
{
  "version": 1,
  "id": "player_ext",
  "parts": [
    {
      "mesh": "meshes/mesh_0.bin",
      "material": "/materials/player_ext_material_0/",
      "boneIndex": 65
    },
    {
      "mesh": "meshes/mesh_1.bin",
      "material": "/materials/player_ext_material_1/",
      "boneIndex": 65
    }
  ],
  "bones": "bones.bin",
  "animations": "animations.bin",
  "collisionShapes": []
}
```

Actual player_triposr/model.json:

```json
{
  "version": 1,
  "id": "player_triposr",
  "parts": [
    {
      "mesh": "meshes/mesh_0.bin",
      "material": "/materials/player_triposr_material_default/",
      "boneIndex": -1
    }
  ],
  "bones": null,
  "animations": null,
  "collisionShapes": []
}
```

## Terrain material and texture density

`materials/terrain/material.json` uses grass as the base layer and soil as
the overlay. Both have shared 512 x 512 color and normal maps. Both masks
are initially null. Grass has blendWeight 1 and soil has blendWeight 0.

Experimental terrain: 10 x 10 instances of one shared 32 x 0.1 x 32
metre box model, spanning X and Z from 0 to 320. Top surface at Y = 0.
The top-face mesh UVs span 0..1. Both surface layers use UV scale
[32, 32] and repeat, retaining 512 texels/metre in both directions.
Blend masks use [1, 1] and clampToEdge, yielding 16 texels/metre.

Game initialization creates four reusable 512 x 512 RGBA8 soil masks
(4 MiB total CPU pixel data), and randomly selects one of their material
overrides or the unpainted base material per tile at startup.
The masks fade to zero before the tile borders. All variants share the
same color and normal maps. The 32 metre size and patch generation are
experimental, not a final terrain design.

Source and licensing notes: `textures/TERRAIN_CREDITS.md`.
Placement and experimental mask assignment are implemented. GPU
rendering, cross-tile painting, streaming and collision response remain
pending.

## Experimental farmhouse

The house is assembled from generated box models in the game layer, with
independent wall, floor, roof and chimney entities. The 12 x 12 metre layout
is based on the previous farmhouse on develop (7cc7cc3). Existing PNGs
from that revision's assets/shared_textures are reused unchanged, including
the two original roof panels and masonry for the chimney. Wall materials
share the same textures; each wall span sets its own surface UV scale.
The wall repeat density assumes one texture period per metre as a first
visual test. Box end faces use the same material scale.

Bed, cabinet, couch, table, stool and tree are native imports produced
by the external asset compiler (asset-generation revision 1ad5aa2).
The source units and Y-up orientation are preserved. The imports use
their original material colors; they contain no image texture references.
The game places five furniture entities on the house floor and six
tree entities outside. Trees share a single loaded model.

Roof visibility, gable infills, smoke, collision response and destruction
are not implemented by this scene.

## Layout and references

```text
assets/
├── models/player/
│   ├── model.json
│   ├── meshes/mesh_0.bin
│   ├── meshes/mesh_1.bin
│   ├── bones.bin       (optional)
│   └── animations.bin  (optional)
├── materials/
│   ├── skin/material.json
│   └── clothes/material.json
└── textures/
    ├── skin_color.png
    └── skin_normal.png
```

All manifest references are paths. A leading slash means the virtual
asset root, not the operating system root. Without a leading slash,
a reference is relative to the directory containing the manifest.
Use forward slashes; dot and parent components are forbidden.
A directory reference ends with a slash; a file reference names the file.
Null represents an absent optional reference; a part material is mandatory. IDs remain case-sensitive identifiers
(1–128 ASCII letters, digits, underscores or hyphens), unique per resource
type, not a second manifest reference mechanism.

The current native layout stores all shared materials in /materials/
and all textures in /textures/. No embedded or model-local textures.
Models own their meshes, bones and animations. Every part requires a
material, even without textures. The compiler emits a white RGBA
(1, 1, 1, 1) default material with one untextured layer when the source
primitive has no explicit material. No runtime fallback. A material directory
contains material.json; a texture is one PNG file. The loader's public
ID-based entry points continue to select resources from these directories.

Example model.json (illustrative, not a generated asset):

```json
{
  "id": "player",
  "version": 1,
  "parts": [
    {
      "mesh": "meshes/mesh_0.bin",
      "material": "/materials/skin/",
      "boneIndex": -1
    },
    {
      "mesh": "meshes/mesh_1.bin",
      "material": "/materials/clothes/",
      "boneIndex": -1
    }
  ],
  "bones": null,
  "animations": null,
  "collisionShapes": []
}
```

Each parts entry is a C++ Model::Part: one Mesh binary, one Material
reference (required), and one bone index (-1 means no associated bone).
Bones and animations are file paths (e.g. "bones.bin", "animations.bin")
or null. Collision shapes are inline objects with offset, halfExtent and
rotation arrays.

Example materials/skin/material.json:

```json
{
  "id": "skin",
  "version": 1,
  "color": [1.0, 1.0, 1.0, 1.0],
  "alphaMode": 0,
  "alphaCutoff": 0.5,
  "specularStrength": 0.1,
  "roughness": 0.5,
  "layers": [
    {
      "colorTexture": "/textures/skin_color.png",
      "normalTexture": "/textures/skin_normal.png",
      "surfaceUvScale": [1.0, 1.0],
      "surfaceWrap": "clampToEdge",
      "normalScale": 1.0,
      "blendMaskTexture": null,
      "blendMaskUvScale": [1.0, 1.0],
      "blendMaskWrap": "clampToEdge",
      "blendWeight": 1.0
    }
  ]
}
```

Alpha modes: 0 opaque, 1 mask, 2 blend. Each layers entry is a
Material::Layer. Texture references can be null. All images decode to RGBA8;
suffixes are naming conventions only. Sharing is optional.
Layer sampling fields: `surfaceUvScale` (two positive finite floats,
default [1, 1]) and `surfaceWrap` (`clampToEdge` by default, or `repeat`)
apply to both color and normal textures. `blendMaskUvScale` and
`blendMaskWrap` have the same defaults and apply independently to the
linear blend mask. Multiply original mesh UVs by the appropriate scale
before sampling. The writer emits all four fields explicitly. The loader
accepts missing fields in older manifests using the stated defaults.
These fields describe renderer behavior; GPU sampling is not implemented.

Binary version 1 uses explicit little-endian uint32 and IEEE754 float32;
never C++ object memory. All streams start with four ASCII magic bytes
and uint32 version 1. Strings are uint32 UTF-8 byte length then bytes.
No padding.
- CMSH: vertex count, index count; each vertex 12 floats
  (position XYZ, normal XYZ, UV, RGBA), 4 uint32 joint indices,
  4 float weights; then uint32 triangle indices. 80 bytes per vertex.
  Zero weights denote rigid geometry.
- CGBN (bones.bin): count; each name string, signed int32 parent (-1
  root), translation XYZ, rotation quaternion XYZW, scale XYZ,
  16 float inverse bind matrix (column-major).
- CGAN (animations.bin): count; each name string, track count; each
  track bone index, path (0 translation, 1 rotation, 2 scale), interpolation
  (0 linear, 1 step, 2 cubic spline), time count, float seconds,
  value count, float4 values. XYZ channels use zero W; cubic uses
  in-tangent/value/out-tangent triples.

ModelLoader loads and saves native data, reuses live material and texture
instances by ID within one loader, and rejects conflicting shared-resource
writes. Existing model manifests are not overwritten. The caller must use
distinct IDs for different resources. Save is not transactional; review
output before publishing. Animation playback/skinning/rendering are not
implemented by this storage contract.

External GLB import belongs in the asset-generation repository, not the
runtime. Only native runtime assets belong here. Original GLBs belong in the authoring workspace.

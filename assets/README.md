# ChainGore native assets — version 1

The asset root is passed to ModelLoader. Coordinate system: Z up, metres,
right-handed. UVs and PNG row order use top-left origin.

## Generated reference player

The checked-in player is the actual output of the asset compiler at
SoulfreezerXP/chaingore_asset_generation@785efee2c1c955aaf9301fd11f04e25894390368,
using the original Quaternius Universal Animation Library Standard GLB.
The material array key was subsequently renamed from layers to
materialLayers (compiler revision 4d1ce25974540adaa32d25c4e154bb45defd2184);
all binary output is unchanged.
See models/player/LICENSE.txt (CC0). It has two native ModelMesh entries,
67 bone/node records and 43 animations. The source has no image textures;
both materials use constant colors. Collision shapes are not authored yet.

```text
assets/
├── models/player/
│   ├── model.json
│   ├── meshes/mesh_0.bin
│   ├── meshes/mesh_1.bin
│   ├── bones.bin
│   ├── animations.bin
│   └── LICENSE.txt
├── materials/
│   ├── player_material_0/material.json
│   └── player_material_1/material.json
└── textures/  (empty)
```

Actual models/player/model.json:

```json
{
  "version": 1,
  "id": "player",
  "modelMeshes": [
    {
      "mesh": "meshes/mesh_0.bin",
      "material": "/materials/player_material_0/",
      "boneIndex": 65
    },
    {
      "mesh": "meshes/mesh_1.bin",
      "material": "/materials/player_material_1/",
      "boneIndex": 65
    }
  ],
  "bones": "bones.bin",
  "animations": "animations.bin",
  "collisionShapes": []
}
```

Actual materials/player_material_0/material.json:

```json
{
  "version": 1,
  "id": "player_material_0",
  "color": [
    0.7990983128547668,
    0.40197819471359253,
    0.042311523109674454,
    1
  ],
  "alphaMode": 0,
  "alphaCutoff": 0.5,
  "specularStrength": 0.1,
  "roughness": 0.5,
  "materialLayers": [
    {
      "colorTexture": null,
      "normalTexture": null,
      "blendMaskTexture": null,
      "normalScale": 1.0,
      "blendWeight": 1.0
    }
  ]
}
```

The import run verified the native mesh headers and lengths, material
references, absent texture references and bone/animation counts.
This is not a rendering or animation playback test.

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
Null represents an absent reference. IDs remain case-sensitive identifiers
(1–128 ASCII letters, digits, underscores or hyphens), unique per resource
type, not a second manifest reference mechanism.

The current native layout stores all shared materials in /materials/
and all textures in /textures/. No embedded or model-local textures.
Models own their meshes, bones and animations. A material directory
contains material.json; a texture is one PNG file. The loader's public
ID-based entry points continue to select resources from these directories.

Example model.json (illustrative, not a generated asset):

```json
{
  "id": "player",
  "version": 1,
  "modelMeshes": [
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

Each modelMeshes entry is a C++ ModelMesh: one Mesh binary, one Material
reference (or null), and one bone index (-1 means no associated bone).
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
  "materialLayers": [
    {
      "colorTexture": "/textures/skin_color.png",
      "normalTexture": "/textures/skin_normal.png",
      "blendMaskTexture": null,
      "normalScale": 1.0,
      "blendWeight": 1.0
    }
  ]
}
```

Alpha modes: 0 opaque, 1 mask, 2 blend. Each materialLayers entry is a
MaterialLayer. Texture references can be null. All images decode to RGBA8;
suffixes are naming conventions only. Sharing is optional.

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

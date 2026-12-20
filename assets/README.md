# ChainGore native assets — version 1

All references are case-sensitive IDs, not absolute paths. IDs contain 1–128
ASCII letters, digits, underscores or hyphens; unique per resource type.
The asset root is passed to ModelLoader. Coordinate system: Z up, metres,
right-handed. UVs and PNG row order use top-left origin.

- models/<id>/model.json: version, id, meshes (geometry ID, material ID or
  null, bone index or -1), bones/animations presence flags, collisionShapes
  (offset, halfExtent, rotation). Geometry is models/<id>/meshes/<geometry>.bin.
- materials/<id>/material.json: version, id, color RGBA, alphaMode
  (0 opaque, 1 mask, 2 blend), alphaCutoff, specularStrength, roughness,
  layers (colorTexture, normalTexture, blendMaskTexture IDs or null,
  normalScale, blendWeight).
- textures/<id>.png: all images, RGBA8 when decoded. No embedded or local
  texture files. Suggested suffixes: _color, _normal, _mask. References
  determine semantic usage, not suffixes. Independent AI assets may have
  independent materials/textures; sharing is optional.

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

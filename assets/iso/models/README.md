# Original ISO model assets — A7

Eight self-generated GLB 2.0 models: tree, stool, couch, bed, cabinet, table, shrub, grass. No third-party model artwork. Geometry, normals and UVs are stored in the files. Named material slots bind to the existing game color and normal texture arrays. Furniture has rounded geometry, distinct surface parts and preserved prototype placement. Vegetation uses genuine mesh geometry, not camera-facing impostors. These are experimental procedural assets, not final artist-authored art. Embedded image import, skeletal animation, external placement manifest and a reusable asset authoring compiler remain open. No new dependencies.

Build 70 adds twelve original articulated actor/tool part GLBs, sharing existing material slots. Existing per-part transform animation remains in C++; no skinning, embedded textures, collision or gameplay changes. Parts are independently replaceable. These are geometric prototype models, not final character artwork.

## Build 83 A11 art trial

Fifteen original replacement GLB files: player/enemy articulated parts, four
saw parts, tree, shrub and grass. The character parts now have shaped
profiles, modeled facial features, clothing folds and straps, and formed
hands and boots. The saw housing has vent details, handles and a narrower
guide bar. Trees and shrubs use tapered branches and individual volumetric
leaf forms instead of spherical crowns. Existing material slot names,
model IDs, animation transforms, collision shapes and gameplay are retained.
These are still procedural art experiments, not rigged artist-sculpted models.
Regenerate explicitly with `node tools/author_a11_models.mjs assets/iso/models`.
The original material pairs in `assets/iso/materials/a11` are generated
with `node tools/author_a11_surfaces.mjs assets/iso/materials/a11`.
Both scripts are offline authoring tools, never CI source-writing steps.

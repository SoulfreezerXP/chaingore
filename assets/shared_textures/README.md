# Procedural surface and effect textures

These finished PNGs are used by the game's separate procedural surface and effect material setup. The legacy directory name is retained for compatibility. Model packages keep their own images in their respective directories or embedded in GLB; they do not depend on this directory.

TextureStore registers both kinds of resources using engine-wide TextureIDs. The renderer manages their GPU placement independently. Asset authoring and conversion are performed separately, never during the game build.

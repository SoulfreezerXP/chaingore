# Shared runtime textures

Finished PNG color maps, normal maps and effect textures, checked into Git. Multiple model packages reference these files with ordinary relative paths. Model-local textures remain in the corresponding model directory. TextureStore loads both through the same CPU resource path.

Asset authoring and conversion are performed separately, never during the game build.

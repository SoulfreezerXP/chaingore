# Shared textures

The existing material preparation script produces the shared PNG pairs into the build directory, mounted here at runtime. Model manifests use ordinary relative paths into this directory. Model-local PNGs can remain beside their manifest and use exactly the same CPU texture store.

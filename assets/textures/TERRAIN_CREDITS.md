# Terrain texture provenance

- grass-color.png and grass-normal.png: reused unchanged from the ChainGore `develop` branch, `assets/shared_textures/`. Poly Haven `grass_ground` (CC0 1.0), as documented in that branch's `assets/CREDITS.md`.
- soil-color.png and soil-normal.png: reused unchanged from the same legacy `assets/shared_textures/` directory. The old credits do not identify their original source separately.
- blend-black.png: newly created 1 × 1 RGBA8 black mask, with opaque alpha.

The four surface maps are 512 × 512 pixels. The terrain material uses the grass as its base and soil as its initially masked overlay.

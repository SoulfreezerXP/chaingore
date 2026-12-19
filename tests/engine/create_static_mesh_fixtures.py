"""Small glTF 2.0 fixtures; no external model or Python dependency."""
import json
from pathlib import Path
import struct
import sys


def make(path, indexed=True, normals=False, uvs=False, colors=False, material=False, embedded=None):
    points = [(0., 0., 0.), (1., 0., 0.), (0., 1., 0.), (0., 0., 1.)]
    indices = [0, 1, 2, 0, 3, 1]
    if not indexed:
        points = [points[i] for i in indices]
    data = bytearray()
    views, accessors = [], []

    def add(payload, component, count, shape, target, **extra):
        data.extend(b"\0" * (-len(data) % 4))
        views.append({"buffer": 0, "byteOffset": len(data),
                      "byteLength": len(payload), "target": target})
        data.extend(payload)
        accessors.append({"bufferView": len(views)-1, "componentType": component,
                          "count": count, "type": shape, **extra})
        return len(accessors)-1

    n = len(points)
    attrs = {"POSITION": add(b"".join(struct.pack("<3f", *p) for p in points),
                             5126, n, "VEC3", 34962, min=[0, 0, 0], max=[1, 1, 1])}
    if normals:
        attrs["NORMAL"] = add(struct.pack("<3f", 0., 1., 0.) * n, 5126, n, "VEC3", 34962)
    if uvs:
        attrs["TEXCOORD_0"] = add(struct.pack("<2f", .25, .75) * n, 5126, n, "VEC2", 34962)
    if colors:
        attrs["COLOR_0"] = add(bytes((255, 128, 0, 255)) * n, 5121, n, "VEC4", 34962,
                               normalized=True)
    primitive = {"attributes": attrs, "mode": 4}
    if indexed:
        primitive["indices"] = add(struct.pack("<6H", *indices), 5123, 6, "SCALAR", 34963)
    doc = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}],
           "nodes": [{"mesh": 0}], "meshes": [{"primitives": [primitive]}],
           "bufferViews": views, "accessors": accessors}
    if material:
        primitive["material"] = 0
        doc["materials"] = [{"pbrMetallicRoughness": {"baseColorFactor": [.2, .4, .6, 1.]}}]
    data.extend(b"\0" * (-len(data) % 4))
    if embedded:
        views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(embedded)})
        data.extend(embedded)
        data.extend(b"\0" * (-len(data) % 4))
        doc["images"] = [{"bufferView": len(views)-1, "mimeType": "image/png"}, {"uri": "texture.png"}]
        doc["textures"] = [{"source": 0}, {"source": 1}]
        mat = doc["materials"][0]
        mat.update(alphaMode="MASK", alphaCutoff=.35, normalTexture={"index": 1})
        mat["pbrMetallicRoughness"]["baseColorTexture"] = {"index": 0}
        doc["nodes"] = [{"children": [1], "translation": [1,2,3]}, {"mesh":0, "scale":[-2,1,1]}]
    doc["buffers"] = [{"byteLength": len(data)}]
    meta = json.dumps(doc, separators=(",", ":")).encode()
    meta += b" " * (-len(meta) % 4)
    path.write_bytes(struct.pack("<4sII", b"glTF", 2, 28 + len(meta) + len(data))
                     + struct.pack("<I4s", len(meta), b"JSON") + meta
                     + struct.pack("<I4s", len(data), b"BIN\0") + data)


root = Path(sys.argv[1])
root.mkdir(parents=True, exist_ok=True)
make(root / "position.glb")
make(root / "nonindexed.glb", indexed=False)
make(root / "color.glb", colors=True)
make(root / "complete.glb", normals=True, uvs=True, colors=True, material=True)
make(root / "material.glb", material=True)

# Exercise both paths through the same CPU texture store, including alpha.
import zlib

def png(path, rgba):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" +
                     chunk(b"IHDR", struct.pack(">IIBBBBB", 1, 1, 8, 6, 0, 0, 0)) +
                     chunk(b"IDAT", zlib.compress(b"\x00" + bytes(rgba))) + chunk(b"IEND", b""))

png(root / "shared_textures" / "wood.png", (50, 90, 120, 128))
for name in ("chair", "table", "cabinet"):
    directory = root / "models" / name
    directory.mkdir(parents=True, exist_ok=True)
    png(directory / "wood.png", (50, 90, 120, 128))
    manifest = {"geometry": "quad", "layers": [{"colorTexture": "wood.png"}]}
    if name == "cabinet":
        png(directory / "texture.png", (50, 90, 120, 255))
        manifest["layers"][0]["colorTexture"] = "texture.png"
        manifest["axisCorrection"] = [-1, 0, 0, 0, 1, 0, 0, 0, 1]
    (directory / "model.json").write_text(json.dumps(manifest), encoding="utf-8")

directory = root / "models" / "embedded"
png(directory / "texture.png", (128,128,255,255))
make(directory / "sample.glb", normals=True, uvs=True, colors=True, material=True,
     embedded=(root / "shared_textures" / "wood.png").read_bytes())
(directory / "model.json").write_text('{"geometry":"sample.glb"}')
(root / "model.json").write_text('{"geometry":"position.glb"}')

# Two ordered layers, independent mapping and a material-wide color override.
directory = root / "models" / "layered"
png(directory / "grass.png", (10, 200, 30, 255))
png(directory / "soil.png", (120, 60, 30, 255))
png(directory / "normal.png", (128, 128, 255, 255))
png(directory / "mask.png", (64, 0, 0, 255))
manifest = {
    "geometry": "quad",
    "color": [0.2, 0.4, 0.6, 0.8],
    "layers": [
        {"colorTexture": "grass.png", "normalTexture": "normal.png"},
        {"colorTexture": "soil.png", "normalTexture": "normal.png",
         "normalScale": 0.5, "blendMaskTexture": "mask.png", "blendWeight": 0.75,
         "textureMapping": {"projection": "ground", "frequency": 0.25},
         "blendMaskMapping": {"projection": "world", "uvTransform": [0, 0, 0.1, 0.2],
                              "clampU": True, "clampV": True}}
    ]
}
(directory / "model.json").write_text(json.dumps(manifest), encoding="utf-8")

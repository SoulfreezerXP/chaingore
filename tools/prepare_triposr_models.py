"""Offline conversion of the two experimental TripoSR source meshes.

Preserve topology and source files. Output ordinary Y-up GLB with linear
COLOR_0 and area-weighted vertex normals. Asset-specific transforms are
intentionally confined to this authoring tool, not the engine.
"""
import json
import math
from pathlib import Path
import struct
import sys


def require(condition, message):
    if not condition:
        raise ValueError(message)


def cross(a, b):
    return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2],
            a[0]*b[1]-a[1]*b[0])


def subtract(a, b):
    return tuple(x-y for x, y in zip(a, b))


def normalize(v):
    length = math.sqrt(sum(x*x for x in v))
    require(length > 1e-20 and math.isfinite(length), "Invalid normal")
    return tuple(x/length for x in v)


def read_source(path):
    data = path.read_bytes()
    require(struct.unpack_from("<4sII", data) == (b"glTF", 2, len(data)),
            "Invalid GLB header")
    size, kind = struct.unpack_from("<I4s", data, 12)
    require(kind == b"JSON", "Missing JSON chunk")
    doc = json.loads(data[20:20+size])
    length, kind = struct.unpack_from("<I4s", data, 20+size)
    require(kind == b"BIN\0" and 28+size+length == len(data), "Missing BIN chunk")
    binary = data[28+size:]
    require(len(doc["meshes"]) == 1 and len(doc["meshes"][0]["primitives"]) == 1,
            "Expected one TripoSR primitive")
    primitive = doc["meshes"][0]["primitives"][0]
    require(primitive.get("mode", 4) == 4, "Expected triangle list")
    require(all(not any(key in node for key in ("matrix", "translation", "rotation", "scale", "skin"))
                for node in doc["nodes"]), "Expected untransformed static source")
    def accessor(index, fmt, component, shape):
        acc = doc["accessors"][index]
        view = doc["bufferViews"][acc["bufferView"]]
        stride = struct.calcsize(fmt)
        require(acc["componentType"] == component and acc["type"] == shape
                and view.get("byteStride", stride) == stride, "Unexpected accessor")
        start = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
        end = start + stride*acc["count"]
        require(end <= len(binary), "Accessor outside binary chunk")
        return list(struct.iter_unpack(fmt, binary[start:end]))
    attrs = primitive["attributes"]
    positions = accessor(attrs["POSITION"], "<3f", 5126, "VEC3")
    indices = [v[0] for v in accessor(primitive["indices"], "<I", 5125, "SCALAR")]
    colors = accessor(attrs["COLOR_0"], "<4B", 5121, "VEC4")
    require(doc["accessors"][attrs["COLOR_0"]].get("normalized") is True
            and len(positions) == len(colors) and all(c[3] == 255 for c in colors),
            "Expected opaque normalized RGBA")
    require(len(indices) % 3 == 0 and min(indices) >= 0 and max(indices) < len(positions),
            "Invalid triangle indices")
    require(all(math.isfinite(v) for p in positions for v in p), "Nonfinite position")
    return positions, indices, colors


def orient(name, positions):
    # Work in engine-style Z-up first. Player faces +X. The saw's blade
    # points diagonally toward (+X,-Y,-Z) in the source.
    if name == "player":
        points = positions
    else:
        forward = normalize((.49, -.85, -.16))
        right = normalize(cross((0, 0, 1), forward))
        up = cross(forward, right)
        points = [tuple(sum(a*b for a, b in zip(p, axis))
                        for axis in (forward, right, up)) for p in positions]
    lo = tuple(min(p[k] for p in points) for k in range(3))
    hi = tuple(max(p[k] for p in points) for k in range(3))
    if name == "player":
        origin = ((lo[0]+hi[0])/2, (lo[1]+hi[1])/2, lo[2])
        factor = 1.73/(hi[2]-lo[2])
    else:
        origin = (lo[0], (lo[1]+hi[1])/2, (lo[2]+hi[2])/2)
        factor = 1/(hi[0]-lo[0])
    # Inverse of the engine's regular glTF Y-up -> world Z-up conversion.
    return [((p[0]-origin[0])*factor, (p[2]-origin[2])*factor,
             -(p[1]-origin[1])*factor) for p in points]


def normals_for(points, indices):
    sums = [[0., 0., 0.] for _ in points]
    for i in range(0, len(indices), 3):
        a, b, c = indices[i:i+3]
        normal = cross(subtract(points[b], points[a]), subtract(points[c], points[a]))
        for index in (a, b, c):
            for k in range(3):
                sums[index][k] += normal[k]
    # Isolated or degenerate vertices are not visible; give them a finite normal.
    return [normalize(v) if sum(x*x for x in v) > 1e-40 else (0., 1., 0.) for v in sums]


def linear(byte):
    # TripoSR writes image-space RGB to bytes; glTF COLOR_0 is linear.
    v = byte/255
    return v/12.92 if v <= .04045 else ((v+.055)/1.055)**2.4


def convert(name, source, destination):
    points, indices, colors = read_source(source)
    points = orient(name, points)
    normals = normals_for(points, indices)
    binary = bytearray()
    views, accessors = [], []
    def add(data, component, shape, count, target, bounds=None):
        while len(binary) % 4:
            binary.append(0)
        views.append({"buffer": 0, "byteOffset": len(binary),
                      "byteLength": len(data), "target": target})
        binary.extend(data)
        acc = {"bufferView": len(views)-1, "componentType": component,
               "count": count, "type": shape}
        if bounds is not None:
            acc["min"], acc["max"] = bounds
        accessors.append(acc)
        return len(accessors)-1
    bounds = [[fn(p[k] for p in points) for k in range(3)] for fn in (min, max)]
    pos = add(b"".join(struct.pack("<3f", *p) for p in points),
              5126, "VEC3", len(points), 34962, bounds)
    normal = add(b"".join(struct.pack("<3f", *n) for n in normals),
                 5126, "VEC3", len(points), 34962)
    color = add(b"".join(struct.pack("<3f", *(linear(v) for v in c[:3])) for c in colors),
                5126, "VEC3", len(points), 34962)
    index = add(struct.pack("<"+"I"*len(indices), *indices),
                5125, "SCALAR", len(indices), 34963, [[min(indices)], [max(indices)]])
    doc = {"asset": {"version": "2.0", "generator": "ISO offline mesh preparation"},
           "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0}],
           "meshes": [{"primitives": [{"attributes": {"POSITION": pos,
                       "NORMAL": normal, "COLOR_0": color}, "indices": index}]}],
           "accessors": accessors, "bufferViews": views,
           "buffers": [{"byteLength": len(binary)}]}
    metadata = json.dumps(doc, separators=(",", ":")).encode()
    metadata += b" "*(-len(metadata)%4)
    binary.extend(b"\0"*(-len(binary)%4))
    destination.write_bytes(struct.pack("<4sII", b"glTF", 2, 28+len(metadata)+len(binary))
                            + struct.pack("<I4s", len(metadata), b"JSON") + metadata
                            + struct.pack("<I4s", len(binary), b"BIN\0") + binary)
    print(f"Prepared {name}: {len(points)} vertices, {len(indices)//3} triangles; Y-up, NORMAL, linear COLOR_0")


def main():
    directory = Path(sys.argv[1])
    directory.mkdir(parents=True, exist_ok=True)
    source = Path(__file__).resolve().parents[1]/"assets"/"models"
    for name in ("player", "chainsaw"):
        convert(name, source/("imported-player" if name == "player" else "imported-saw")/"source.glb", directory/(name+".glb"))


if __name__ == "__main__":
    main()

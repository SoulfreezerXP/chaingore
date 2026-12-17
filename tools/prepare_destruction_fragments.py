"""A9: extract authored rounded-box components without modifying their geometry or UVs."""
import json
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1] / "assets/models"
def read(name):
    data = (ROOT / name / (name + ".glb")).read_bytes()
    size = struct.unpack_from("<I", data, 12)[0]
    return json.loads(data[20:20+size]), data[28+size:]
def write(name, source, binary, selections, output=ROOT):
    views, accessors, primitives = [], [], []
    out = bytearray()
    def accessor(data, kind, component, count, target):
        while len(out) % 4:
            out.append(0)
        views.append(dict(buffer=0, byteOffset=len(out), byteLength=len(data), target=target))
        out.extend(data)
        accessors.append(dict(bufferView=len(views)-1, componentType=component, count=count, type=kind))
        return len(accessors)-1
    for pi, groups in selections:
        p = source["meshes"][0]["primitives"][pi]
        attrs = {}
        for key, width in (("POSITION", 3), ("NORMAL", 3), ("TEXCOORD_0", 2)):
            a = source["accessors"][p["attributes"][key]]
            v = source["bufferViews"][a["bufferView"]]
            assert a["count"] % 486 == 0 and a["componentType"] == 5126
            chunks = [binary[v["byteOffset"]+g*486*width*4:v["byteOffset"]+(g+1)*486*width*4] for g in groups]
            attrs[key] = accessor(b"".join(chunks), "VEC"+str(width), 5126, len(groups)*486, 34962)
        a = source["accessors"][p["indices"]]
        v = source["bufferViews"][a["bufferView"]]
        indices = []
        for new, old in enumerate(groups):
            values = struct.unpack_from("<2304H", binary, v["byteOffset"]+old*2304*2)
            assert all(old*486 <= x < (old+1)*486 for x in values)
            indices.extend(x-old*486+new*486 for x in values)
        idx = accessor(struct.pack("<"+"H"*len(indices), *indices), "SCALAR", 5123, len(indices), 34963)
        primitives.append(dict(attributes=attrs, indices=idx, material=p["material"], mode=4))
    while len(out)%4:
        out.append(0)
    doc = dict(asset=dict(version="2.0", generator="TCM A9 original fragment extraction"),
               scene=0, scenes=[dict(nodes=[0])], nodes=[dict(mesh=0)], meshes=[dict(primitives=primitives)],
               materials=source["materials"], buffers=[dict(byteLength=len(out))], bufferViews=views, accessors=accessors)
    text = json.dumps(doc,separators=(",",":")).encode()
    text += b" " * (-len(text)%4)
    (output/(name+".glb")).write_bytes(struct.pack("<4sII",b"glTF",2,28+len(text)+len(out))+
          struct.pack("<I4s",len(text),b"JSON")+text+struct.pack("<I4s",len(out),b"BIN\0")+out)
def main():
    source, binary = read("table")
    write("table-fragment-top",source,binary,[(0,[0,5]),(1,[0])])
    for i in range(4):
        write("table-fragment-leg"+str(i),source,binary,[(0,[i+1])])
    source,binary=read("couch")
    for p, count in enumerate([4,1,2,2,2]):
        for i in range(count):
            write("couch-fragment-"+str(p)+"-"+str(i),source,binary,[(p,[i])])
def extended(output):
    output.mkdir(parents=True, exist_ok=True)
    for name, counts in (("bed", [7,1,2]), ("cabinet", [4,2,2]), ("stool", [7])):
        source, binary = read(name)
        for p, count in enumerate(counts):
            for i in range(count):
                write(f"{name}-fragment-{p}-{i}",source,binary,[(p,[i])],output)

if __name__=="__main__":
    if len(sys.argv)==2:
        extended(Path(sys.argv[1]))
    else:
        main()

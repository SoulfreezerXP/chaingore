"""Place generated GLBs into the same runtime model directories as manifests."""
from pathlib import Path
import shutil
import sys

fragments, imported, output = map(Path, sys.argv[1:4])
for source in sorted(fragments.glob("*.glb")):
    destination = output / source.stem / source.name
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, destination)
for filename, model in (("player.glb", "imported-player"),
                        ("chainsaw.glb", "imported-saw")):
    destination = output / model / filename
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(imported / filename, destination)

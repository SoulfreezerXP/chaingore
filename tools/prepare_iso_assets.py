from pathlib import Path
import sys
from PIL import Image

source = Path(__file__).resolve().parents[1] / "assets" / "iso" / "materials"
output = Path(sys.argv[1])
output.mkdir(parents=True, exist_ok=True)
for name in ("wall-color", "wall-normal"):
    with Image.open(source / (name + ".jpg")) as image:
        image.convert("RGB").resize((256, 256), Image.Resampling.LANCZOS).save(output / (name + ".png"))
with Image.open(source / "trees-source.png") as image:
    atlas = Image.new("RGBA", (1024, 256))
    for index in range(4):
        x = 1536 + index * 384
        tree = image.crop((x, 1056, x + 384, 1504)).convert("RGBA")
        atlas.paste(tree.resize((256, 256), Image.Resampling.LANCZOS), (index * 256, 0))
    atlas.save(output / "trees.png")

from pathlib import Path
import sys
from PIL import Image

source = Path(__file__).resolve().parents[1] / "assets" / "iso" / "materials"
output = Path(sys.argv[1])
output.mkdir(parents=True, exist_ok=True)
for name in ("wall-color", "wall-normal"):
    with Image.open(source / (name + ".jpg")) as image:
        image.convert("RGB").resize((256, 256), Image.Resampling.LANCZOS).save(output / (name + ".png"))

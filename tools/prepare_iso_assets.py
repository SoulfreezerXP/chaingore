from pathlib import Path
import sys
from PIL import Image, ImageOps, ImageEnhance, ImageFilter

source = Path(__file__).resolve().parents[1] / "assets" / "iso" / "materials"
output = Path(sys.argv[1])
output.mkdir(parents=True, exist_ok=True)
size = (512, 512)
names = ("wall", "roof", "floor", "bark", "metal", "housing", "cloth", "grass", "wood")
for name in names:
    with Image.open(source / (name + "-color.jpg")) as image:
        color = image.convert("RGB").resize(size, Image.Resampling.LANCZOS)
    with Image.open(source / (name + "-normal.jpg")) as image:
        normal = image.convert("RGB").resize(size, Image.Resampling.LANCZOS)
    if name != "wall":
        smooth = color.filter(ImageFilter.MedianFilter(3))
        color = Image.blend(color, ImageOps.posterize(smooth, 5), .55)
        color = ImageEnhance.Color(color).enhance(.78)
        color = ImageEnhance.Contrast(color).enhance(.92)
        if name == "housing":
            color = ImageOps.colorize(ImageOps.grayscale(color), "#4d271b", "#e5aa6b")
        elif name == "cloth":
            color = ImageOps.colorize(ImageOps.grayscale(color), "#68676b", "#e7e1d1")
        elif name == "metal":
            color = ImageOps.colorize(ImageOps.grayscale(color), "#343b41", "#d9d4c7")
    color.save(output / (name + "-color.png"))
    normal.save(output / (name + "-normal.png"))
    if name == "roof":
        ImageEnhance.Color(color).enhance(.85).save(output / "roof-back-color.png")
        normal.save(output / "roof-back-normal.png")
    if name == "grass":
        ImageOps.colorize(ImageOps.grayscale(color), "#273322", "#a4ad69").save(output / "foliage-color.png")
        normal.save(output / "foliage-normal.png")
Image.new("RGB", size, (221, 193, 159)).save(output / "skin-color.png")
Image.new("RGB", size, (128, 128, 255)).save(output / "skin-normal.png")

from pathlib import Path
import sys
from PIL import Image, ImageOps, ImageEnhance, ImageFilter, ImageDraw

source = Path(__file__).resolve().parents[1] / "assets" / "iso" / "materials"
output = Path(sys.argv[1])
output.mkdir(parents=True, exist_ok=True)
size = (512, 512)
names = ("bark", "metal", "housing", "cloth")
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
Image.new("RGB", size, (221, 193, 159)).save(output / "skin-color.png")
Image.new("RGB", size, (128, 128, 255)).save(output / "skin-normal.png")

# Object-specific artwork from the preserved Goldstandard environment atlas.
# Rectangular art occupies the lower-left of each square GPU array layer;
# the shader samples the authored rectangle, not a stretched square.
from math import sqrt

with Image.open(source.parent / "environment.png") as atlas:
    art = atlas.convert("RGB")

def height_normal(color, strength):
    height = color.convert("L").filter(ImageFilter.GaussianBlur(.8))
    w, h = height.size
    px = height.load()
    result = Image.new("RGB", (w, h))
    normal = result.load()
    for y in range(h):
        for x in range(w):
            dx = (px[max(x-1, 0), y] - px[min(x+1, w-1), y]) * strength / 255
            dy = (px[x, min(y+1, h-1)] - px[x, max(y-1, 0)]) * strength / 255
            z = sqrt(1 + dx*dx + dy*dy)
            normal[x, y] = tuple(round((v/z*.5+.5)*255) for v in (dx, dy, 1))
    return result

def padded(image):
    w, h = image.size
    if w > 512 or h > 512:
        raise ValueError("Material exceeds array layer dimensions")
    result = Image.new("RGB", size)
    result.paste(image, (0, 512-h))
    if w < 512:
        result.paste(image.crop((w-1, 0, w, h)).resize((512-w, h)), (w, 512-h))
    if h < 512:
        result.paste(result.crop((0, 512-h, 512, 513-h)).resize((512, 512-h)), (0, 0))
    return result

def save_art(name, color, strength=.85):
    normal = height_normal(color, strength)
    padded(color).save(output / (name + "-color.png"))
    padded(normal).save(output / (name + "-normal.png"))

def crop(rect, dimensions):
    return art.crop(rect).resize(dimensions, Image.Resampling.LANCZOS)

# A3: new, separately stored painted source artwork. Keep source proportions.
def painted(name, dimensions):
    with Image.open(source / "a3" / (name + "-color.jpg")) as image:
        if abs(image.width / image.height - dimensions[0] / dimensions[1]) > .015:
            raise ValueError(f"Unexpected aspect ratio for {name}: {image.size}")
        return image.convert("RGB").resize(dimensions, Image.Resampling.LANCZOS)

save_art("wall", painted("wall", size), 1.15)
save_art("grass", painted("grass", size), 1.05)
save_art("floor", painted("floor", size), .8)
save_art("wood", painted("floor", size), .8)
save_art("foliage", ImageEnhance.Color(crop((4, 4, 188, 188), size)).enhance(1.15), .8)
save_art("roof-large-front", painted("roof-large-front", (512, 268)), .95)
save_art("roof-large-back", painted("roof-large-back", (512, 268)), .95)

# Separate upholstery pieces rather than pasting a complete couch sprite.
save_art("couch-back", crop((187, 260, 321, 295), (144, 52)), .9)
save_art("couch-seat", crop((191, 296, 321, 343), (144, 61)), .65)
save_art("couch-arm-side", crop((170, 286, 187, 345), (64, 32)).transpose(Image.Transpose.ROTATE_180), .6)
save_art("couch-front", crop((195, 330, 319, 346), (144, 26)), .65)
save_art("couch-arm-top", art.crop((170, 286, 188, 344)).resize((16, 64), Image.Resampling.LANCZOS), .65)
save_art("bed-top", crop((202, 357, 398, 419), (144, 75)), .7)
# Individual cabinet artwork, with the original volumetric geometry unchanged.
save_art("cabinet-front", painted("cabinet-front", (256, 512)), .85)

# A4: separate secondary materials and independent grayscale spatial masks.
def a4_image(name, extension):
    with Image.open(source / "a4" / (name + extension)) as image:
        if image.width != image.height:
            raise ValueError(f"Expected square A4 asset: {name}")
        return image.convert("RGB").resize(size, Image.Resampling.LANCZOS)

save_art("soil", a4_image("soil-color", ".jpg"), .9)
save_art("plaster", a4_image("plaster-color", ".jpg"), .55)

for name in ("ground-mask", "wall-mask"):
    mask = a4_image(name, ".png")
    lo, hi = mask.getchannel("R").getextrema()
    if lo > 4 or hi < 180:
        raise ValueError(f"Blend mask has insufficient coverage: {name}")
    mask.save(output / (name + "-color.png"))
    Image.new("RGB", size, (128, 128, 255)).save(output / (name + "-normal.png"))

# A5: reusable surface decals. Four independent RGBA sources share one layer.
# Leave a transparent gutter; OpenGL uploads the image bottom-to-top.
decal_atlas = Image.new("RGBA", size)
for index, name in enumerate(("leaf-litter", "gravel", "dirt-wear", "floor-scuffs")):
    with Image.open(source / "a5" / (name + ".png")) as image:
        detail = image.convert("RGBA")
        if detail.getchannel("A").getextrema()[0] != 0:
            raise ValueError(f"Missing transparency: {name}")
        detail = detail.resize((240, 240), Image.Resampling.LANCZOS)
        decal_atlas.paste(detail, ((index % 2)*256+8, (1-index//2)*256+8))
decal_atlas.save(output / "surface-decals-color.png")
Image.new("RGB", size, (128, 128, 255)).save(output / "surface-decals-normal.png")

# Temporary A5 diagnostic decal: real RGBA pixels through the same quad path.
probe = Image.new("RGBA", size)
brush = ImageDraw.Draw(probe)
brush.ellipse((26, 26, 485, 485), outline=(255, 0, 255, 255), width=52)
brush.polygon(((256, 91), (145, 245), (213, 245), (213, 416),
               (299, 416), (299, 245), (367, 245)), fill=(255, 0, 255, 255))
probe.save(output / "decal-probe-color.png")
Image.new("RGB", size, (128, 128, 255)).save(output / "decal-probe-normal.png")

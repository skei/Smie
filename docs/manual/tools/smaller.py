# fewer colors in the pictures, so the folder isn't larger than it must be: python3 docs/manual/tools/smaller.py
import glob, os
from concurrent.futures import ProcessPoolExecutor
from PIL import Image, ImageChops, ImageStat
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def one(path):
    im = Image.open(path)
    if im.mode == "P": return 0
    before = os.path.getsize(path)
    im = im.convert("RGB")
    im.thumbnail((2300, 2300), Image.LANCZOS)
    few = im.quantize(255, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    if max(ImageStat.Stat(ImageChops.difference(im, few.convert("RGB"))).mean) > 2.0: few = im.quantize(255, dither=Image.Dither.NONE)     # like a photo
    few.save(path, optimize=True)
    return before - os.path.getsize(path)
if __name__ == "__main__":
    with ProcessPoolExecutor() as pool: print("%.1f MB less" % (sum(pool.map(one, glob.glob(HERE + "/pictures/*/*.png") + glob.glob(HERE + "/pictures/*.png"))) / 1e6))

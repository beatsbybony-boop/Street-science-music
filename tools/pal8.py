"""Shared by the texture generators: an image as 8-bit pixels plus a 256-colour RGBA8888 palette (PSP T8)."""
import numpy as np
from PIL import Image
def emit(name, img):
    img = img.convert("RGB")
    base = img.quantize(256, method=Image.Quantize.MEDIANCUT, kmeans=4)
    q = img.quantize(palette=base, dither=Image.Dither.FLOYDSTEINBERG)
    p = (q.getpalette() + [0]*768)[:768]
    pal = [p[i] | p[i+1] << 8 | p[i+2] << 16 | 0xFF000000 for i in range(0, 768, 3)]
    px = np.asarray(q).ravel()
    def rows(v, f, n): return ",\n".join(",".join(f % x for x in v[i:i+n]) for i in range(0, len(v), n))
    return ("const uint32_t __attribute__((aligned(16))) %s_pal[256]={\n%s};\n" % (name, rows(pal, "0x%08x", 8))
          + "const uint8_t __attribute__((aligned(16))) %s[%d*%d]={\n%s};\n" % (name, img.width, img.height, rows(px, "%d", 32)))

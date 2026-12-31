# makes the pictures in this folder. it needs python, numpy and pillow. smie doesn't use it: it is here
# in case you want the same knob in another color, or with more frames
#
#   python3 make_pictures.py [folder]

import sys
import numpy as np
from PIL import Image

OUT = sys.argv[1] if len(sys.argv) > 1 else "."
FINE = 4                                          # drawn this many times larger, and then made smaller
LIGHT = np.array([-0.45, -0.65, 0.75]); LIGHT = LIGHT / np.linalg.norm(LIGHT)


def grid(w, h):
    y, x = np.mgrid[0:h * FINE, 0:w * FINE]
    return (x + 0.5) / FINE, (y + 0.5) / FINE


class Layer:
    """colors with alpha. each shape is put on top of what is there"""

    def __init__(self, w, h):
        self.x, self.y = grid(w, h)
        self.rgb = np.zeros(self.x.shape + (3,))
        self.a = np.zeros(self.x.shape)

    def put(self, mask, color, alpha=1.0):
        a = np.clip(mask, 0, 1) * alpha
        color = np.broadcast_to(np.asarray(color, float), self.rgb.shape)
        new = a + self.a * (1 - a)
        safe = np.where(new > 0, new, 1)
        self.rgb = (color * a[..., None] + self.rgb * (self.a * (1 - a))[..., None]) / safe[..., None]
        self.a = new

    def get(self):
        h, w = self.a.shape
        rgba = np.dstack([self.rgb * self.a[..., None], self.a])
        rgba = rgba.reshape(h // FINE, FINE, w // FINE, FINE, 4).mean(axis=(1, 3))
        a = np.where(rgba[..., 3:] > 0, rgba[..., 3:], 1)
        rgba[..., :3] = rgba[..., :3] / a
        return (np.clip(rgba, 0, 1) * 255 + 0.5).astype(np.uint8)


def edge(d, soft=0.5):                            # 1 inside, where the distance d is below 0
    return np.clip(0.5 - d / (2 * soft), 0, 1)


def box(x, y, w, h, r):                           # the distance to a box with round corners, around 0,0
    dx, dy = np.abs(x) - w / 2 + r, np.abs(y) - h / 2 + r
    return np.hypot(np.maximum(dx, 0), np.maximum(dy, 0)) + np.minimum(np.maximum(dx, dy), 0) - r


def shade(color, light):
    return np.clip(np.asarray(color) * light[..., None], 0, 1)


def knob(size, angle, body, cap, mark, ridges, brushed):
    """angle: 0 is up, and to the right is more. the light stays where it is, and the rest turns"""
    k = Layer(size, size)
    c = size / 2
    x, y = k.x - c, k.y - c
    r, t = np.hypot(x, y), np.arctan2(y, x)
    big = size * 0.42
    shadow = np.hypot(x - size * 0.02, y - size * 0.05)
    k.put(np.clip((big * 1.13 - shadow) / (size * 0.09), 0, 1) ** 1.5, (0, 0, 0), 0.45)
    side = big * (1 + 0.025 * np.cos((t - angle) * ridges)) if ridges else big
    facing = np.cos(t) * LIGHT[0] + np.sin(t) * LIGHT[1]
    k.put(edge(r - side, 0.3), shade(body, 0.75 + 0.75 * facing))
    inner = big * 0.84
    k.put(edge(r - inner * 1.03, 0.3), shade(cap, 0.55 - 0.45 * facing))
    if brushed:                                   # turned metal: bright in two directions
        gleam = 0.72 + 0.34 * np.cos(2 * (t - 0.75 * np.pi)) + 0.12 * np.cos(4 * t + 0.6)
        rings = np.random.default_rng(3).normal(0, 0.02, 4096)[(r * 9).astype(int) % 4096]
        light = gleam + rings
    else:
        light = 0.98 - 0.32 * (x * -LIGHT[0] + y * -LIGHT[1]) / inner
    k.put(edge(r - inner, 0.3), shade(cap, light))
    along = x * np.sin(angle) - y * np.cos(angle)                    # from the middle to where it points
    across = x * np.cos(angle) + y * np.sin(angle)
    line = box(across, along - inner * 0.66, size * 0.045, inner * 0.52, size * 0.02)
    k.put(edge(line - size * 0.008, 0.4), (0, 0, 0), 0.45)
    k.put(edge(line, 0.4), mark)
    return k.get()


def strip(frames, make):
    return np.vstack([make(i / (frames - 1)) for i in range(frames)])


def handle(w, h):                                 # the line is across it. for a slider that goes up
    k = Layer(w, h)
    x, y = k.x - w / 2, k.y - h / 2
    k.put(np.clip(-box(x, y - 1.5, w - 1, h - 1, 5) / 4, 0, 1), (0, 0, 0), 0.5)
    d = box(x, y, w - 8, h - 8, 3)
    v = y / (h - 8)
    light = np.where(np.abs(v) < 0.28, 0.95 - 0.5 * v, np.where(v < 0, 1.5, 0.55))
    k.put(edge(d, 0.4), shade((0.36, 0.37, 0.40), light))
    k.put(edge(np.abs(y) - 1.4, 0.4) * edge(d + 1, 0.4), (0.95, 0.96, 0.98))
    return k.get()


def lever(on):
    k = Layer(64, 64)
    x, y = k.x - 32, k.y - 32
    r, t = np.hypot(x, y), np.arctan2(y, x)
    k.put(np.clip((22 - np.hypot(x - 1, y - 2)) / 4, 0, 1), (0, 0, 0), 0.4)
    nut = np.max([x * np.cos(i * np.pi / 3) + y * np.sin(i * np.pi / 3) for i in range(6)], axis=0)
    facing = np.cos(t) * LIGHT[0] + np.sin(t) * LIGHT[1]
    k.put(edge(nut - 15, 0.3), shade((0.62, 0.63, 0.66), 0.85 + 0.35 * facing))
    k.put(edge(r - 11, 0.3), shade((0.75, 0.76, 0.80), 0.80 - 0.40 * facing))
    k.put(edge(r - 7.5, 0.3), (0.10, 0.10, 0.12))
    end = -18.0 if on else 18.0
    v = np.clip(y / end, 0, 1)
    wide = 3.6 + 3.2 * v
    d = np.hypot(x, y - v * end) - wide
    k.put(np.clip(-(np.hypot(x - 2, y - 3 - v * end) - wide - 1) / 3, 0, 1), (0, 0, 0), 0.35)
    k.put(edge(d, 0.4), shade((0.80, 0.81, 0.85), 1.0 - 0.75 * np.clip((x / wide + 0.35) ** 2, 0, 1) + 0.15))
    return k.get()


def button(on):
    k = Layer(64, 64)
    x, y = k.x - 32, k.y - 32
    v = y / 24
    k.put(np.clip(-box(x, y - 2, 54, 54, 9) / 4, 0, 1), (0, 0, 0), 0.5)
    k.put(edge(box(x, y, 48, 48, 7), 0.4), shade((0.20, 0.20, 0.23), 1.15 - 0.5 * v))
    inside = edge(box(x, y, 40, 40, 5), 0.4)
    if on:
        glow = np.exp(-(x ** 2 + y ** 2) / 420)
        k.put(inside, np.clip(np.dstack([0.85 + 0.3 * glow, 0.25 + 0.6 * glow, 0.10 + 0.35 * glow]), 0, 1))
    else:
        k.put(inside, shade((0.36, 0.13, 0.10), 1.15 - 0.35 * v))
    k.put(edge(box(x, y + 14, 34, 6, 3), 1.5), (1, 1, 1), 0.16)
    return k.get()


def record(size):                                 # it can turn: the light is the same from two sides
    k = Layer(size, size)
    x, y = k.x - size / 2, k.y - size / 2
    r, t = np.hypot(x, y) / (size / 2), np.arctan2(y, x)
    soft = 1.0 / size
    gleam = np.abs(np.cos(t - 0.8)) ** 14 * 0.30 + np.abs(np.cos(t + 0.5)) ** 40 * 0.12
    lines = 0.5 + 0.5 * np.sin(r * size * 0.9)
    songs = np.min([np.abs(r - at) for at in (0.52, 0.66, 0.83)], axis=0) < 0.006
    k.put(edge(r - 0.98, soft * 2), shade((0.75, 0.75, 0.80), np.where(songs, 0.05, 0.07 + gleam * (0.5 + 0.5 * lines) + 0.03 * lines)))
    k.put(edge(r - 0.40, soft * 2), (0.93, 0.52, 0.14))
    k.put(edge(np.abs(r - 0.36) - 0.006, soft * 2), (0.35, 0.12, 0.05))
    k.put(edge(box(x / size, y / size + 0.09, 0.20, 0.035, 0.01), soft), (0.30, 0.10, 0.05))
    for i in range(3):
        k.put(edge(box(x / size, y / size - 0.075 - i * 0.028, 0.17 - i * 0.04, 0.010, 0.004), soft), (0.30, 0.10, 0.05))
    k.put(edge(r - 0.03, soft * 2), (0.05, 0.05, 0.06))
    return k.get()


def smooth(noise, length):
    kernel = np.hanning(length + 2)[1:-1]
    return np.apply_along_axis(lambda line: np.convolve(np.concatenate([line, line[:length]]), kernel / kernel.sum(), "same")[:len(line)], 1, noise)


def metal(w, h):
    rng = np.random.default_rng(5)
    x, y = np.meshgrid(np.linspace(0, 1, w), np.linspace(0, 1, h))
    lines = smooth(rng.normal(0, 1, (h, w)), 160)
    light = 1.0 + lines / lines.std() * 0.035 + 0.16 * np.exp(-((y - 0.2 + x * 0.12) / 0.22) ** 2) - 0.14 * y
    return (np.clip(np.array([0.235, 0.245, 0.27]) * light[..., None], 0, 1) * 255).astype(np.uint8)


def wood(w, h):
    rng = np.random.default_rng(11)
    x, y = np.meshgrid(np.arange(w) / h, np.arange(h) / h)
    bend = sum(a * np.sin(x * f + p) for a, f, p in ((0.030, 2.1, 0.5), (0.012, 5.3, 2.0), (0.004, 13.0, 1.0)))
    far = np.hypot((x - 0.9) * 0.16, y + bend - 0.55)
    rings = np.sin(far * 95 + 2.5 * np.sin(far * 17))
    grain = smooth(rng.normal(0, 1, (h, w)), 90)
    light = 0.86 + 0.13 * rings + 0.07 * grain / grain.std()
    return (np.clip(np.array([0.40, 0.235, 0.135]) * light[..., None], 0, 1) * 255).astype(np.uint8)


# the next ones are for making sound of: picture_land, picture_tones and picture_filter

def coast(size):
    """islands with mountains, and the edges fit, so it can go around"""
    rng = np.random.default_rng(23)
    f = np.hypot(*np.meshgrid(np.fft.fftfreq(size, 1 / size), np.fft.fftfreq(size, 1 / size)))
    f[0, 0] = 1
    ground = np.fft.ifft2(np.fft.fft2(rng.normal(0, 1, (size, size))) * f ** -2.1 * (f > 1.5)).real
    ground /= np.abs(ground).max()
    ground = np.clip(0.42 + 0.62 * ground, 0, 1)
    where = [0.0, 0.36, 0.42, 0.45, 0.60, 0.78, 1.0]
    colors = [(0.02, 0.07, 0.25), (0.05, 0.30, 0.52), (0.55, 0.62, 0.45), (0.25, 0.48, 0.18), (0.45, 0.42, 0.22), (0.70, 0.62, 0.55), (1.0, 1.0, 1.0)]
    rgb = np.stack([np.interp(ground, where, [c[i] for c in colors]) for i in range(3)], -1)
    return (rgb * 255).astype(np.uint8)


def drawing(w, h):
    """lines and dots on black, to play from the left to the right"""
    x, y = np.meshgrid((np.arange(w) + 0.5) / w, 1 - (np.arange(h) + 0.5) / h)
    rgb = np.zeros((h, w, 3))

    def add(mask, color):
        nonlocal rgb
        rgb = np.maximum(rgb, np.clip(mask, 0, 1)[..., None] * np.array(color))

    def line(up, thick, color, much=1.0):
        add(np.exp(-((y - up) / thick) ** 2) * much, color)
    line(0.07 + 0.02 * np.sin(6.283 * x), 0.018, (0.9, 0.75, 0.9), 0.55 + 0.45 * np.cos(6.283 * 2 * x))
    line(0.30 + 0.16 * np.sin(6.283 * x), 0.012, (1.0, 0.25, 0.10))
    line(0.42 - 0.18 * np.sin(6.283 * x + 0.6), 0.012, (0.10, 0.45, 1.0))
    line(0.55 + 0.10 * np.sin(6.283 * 2 * x), 0.009, (0.3, 0.9, 0.35), np.clip(np.sin(6.283 * (x - 0.2)), 0, 1))
    rng = np.random.default_rng(4)
    for i in range(34):                                       # stars that ring: they begin at once, and fade away
        at, up = (i + 0.3 * rng.random()) / 34, 0.55 + 0.4 * rng.random()
        side = rng.random()
        far = (x - at) % 1.0
        add(np.exp(-far / 0.035) * np.exp(-((y - up) / 0.009) ** 2), (1.0 - 0.8 * side, 0.55, 0.2 + 0.8 * side))
    return (rgb * 255).astype(np.uint8)


def window(w, h):
    """a round window with colored glass"""
    x, y = np.meshgrid((np.arange(w) + 0.5) / w * 2 - 1, (np.arange(h) + 0.5) / h * 2 - 1)
    far, way = np.hypot(x, y), np.arctan2(y, x) / 6.2832 + 0.5
    rng = np.random.default_rng(8)
    rgb = np.zeros((h, w, 3))
    edges, parts = [0.0, 0.18, 0.42, 0.68, 0.96], [1, 6, 12, 18]
    glass = [(0.95, 0.20, 0.10), (0.10, 0.25, 0.95), (0.95, 0.75, 0.20), (0.15, 0.70, 0.35), (0.60, 0.15, 0.75), (0.95, 0.95, 0.85)]
    for i, many in enumerate(parts):
        piece = np.floor(way * many + 0.5 * i).astype(int) % many
        near = np.abs((way * many + 0.5 * i) % 1.0 - 0.5) * 2                 # 1 is at the edge
        inside = np.clip((far - edges[i] - 0.012) / 0.03, 0, 1) if i else 1.0
        inside = inside * np.clip((edges[i + 1] - 0.012 - far) / 0.03, 0, 1)
        if many > 1:
            inside = inside * np.clip((1 - near) * far * 6.2832 / many / 0.05 - 0.3, 0, 1)
        for j in range(many):
            color = np.array(glass[(j * 2 + i + (j // 3)) % 6 if many > 1 else 5]) * (0.75 + 0.25 * rng.random())
            rgb += ((piece == j) * inside)[..., None] * color
    return (np.clip(rgb, 0, 1) * 255).astype(np.uint8)


# and these are for the widgets: xy_pad, range and film_meter

def eye(size, value):                             # the tube with a green eye in old radios. the shadow closes when it is loud
    k = Layer(size, size)
    x, y = k.x - size / 2, k.y - size / 2
    r, t = np.hypot(x, y) / (size / 2), np.arctan2(x, y)
    soft = 2.0 / size
    k.put(edge(r - 0.97, soft), shade((0.16, 0.15, 0.14), 1.2 - 0.5 * y / size * 2))
    k.put(edge(r - 0.88, soft), (0.01, 0.03, 0.02))
    open_ = (1 - value) * 0.95 + 0.04
    lit = np.clip((np.abs(t) - open_) / 0.05, 0, 1)
    glow = 0.55 + 0.45 * np.cos(r * 1.4)
    k.put(edge(r - 0.84, soft * 2), np.dstack([0.10 * glow, 0.30 * glow, 0.16 * glow]))
    k.put(edge(r - 0.84, soft * 2) * lit, np.dstack([0.25 * glow + 0.15 * (r < 0.5), 1.0 * glow, 0.48 * glow]))
    k.put(edge(r - 0.27, soft), (0.03, 0.03, 0.03))
    k.put(np.clip(1 - np.hypot(x + size * 0.13, (y + size * 0.23) * 1.7) / (size * 0.14), 0, 1), (1, 1, 1), 0.35)
    return k.get()


def ball(size):
    k = Layer(size, size)
    x, y = (k.x - size / 2) / (size * 0.42), (k.y - size / 2) / (size * 0.42)
    r = np.hypot(x, y)
    k.put(np.clip((1.18 - np.hypot(x, y - 0.12)) / 0.3, 0, 1), (0, 0, 0), 0.5)
    z = np.sqrt(np.clip(1 - r * r, 0, 1))
    light = np.clip(x * LIGHT[0] + y * LIGHT[1] + z * LIGHT[2], 0, 1)
    k.put(edge((r - 1) * size * 0.42, 0.5), np.clip(np.dstack([0.25 + 0.75 * light, 0.10 + 0.42 * light, 0.05 + 0.10 * light]), 0, 1))
    k.put(light ** 40, (1, 1, 1), 0.9)
    return k.get()


def night(w, h):
    """a dark sky, with a little light where the sun was. for a pad"""
    rng = np.random.default_rng(31)
    x, y = np.meshgrid((np.arange(w) + 0.5) / w, (np.arange(h) + 0.5) / h)
    rgb = np.stack([0.05 + 0.50 * y ** 5 + 0.10 * y * x, 0.06 + 0.22 * y ** 5, 0.16 + 0.16 * y + 0.10 * (1 - x)], -1)
    for i in range(170):
        a, b = rng.random(), rng.random() ** 1.5 * 0.85
        rgb += (np.exp(-(((x - a) * w) ** 2 + ((y - b) * h) ** 2) / (0.5 + rng.random())) * (0.2 + 0.8 * rng.random() ** 3))[..., None]
    hills = 0.90 - 0.03 * np.sin(x * 9 + 1) - 0.02 * np.sin(x * 23) - 0.008 * np.sin(x * 61)
    rgb = np.where((y > hills)[..., None], np.array([0.03, 0.03, 0.05]), rgb)
    return (np.clip(rgb, 0, 1) * 255).astype(np.uint8)


def scale(w, h):
    """a glass scale with a lamp behind it, from 20 Hz to 20 kHz"""
    from PIL import ImageDraw, ImageFont
    x, y = np.meshgrid((np.arange(w) + 0.5) / w, (np.arange(h) + 0.5) / h)
    light = 0.72 + 0.28 * np.exp(-((x - 0.5) / 0.38) ** 2 - ((y - 0.6) / 0.7) ** 2)
    picture = Image.fromarray((np.stack([0.98 * light, 0.86 * light, 0.60 * light ** 1.3], -1) * 255).astype(np.uint8))
    draw = ImageDraw.Draw(picture)
    dark = (70, 34, 12)
    for power in (10, 100, 1000, 10000):
        for i in range(1, 10):
            hz = power * i
            if hz < 20 or hz > 20000:
                continue
            at = np.log10(hz / 20) / 3 * w
            tall = 0.42 if i == 1 else 0.30 if i in (2, 5) else 0.18
            draw.line([(at, h), (at, h * (1 - tall))], fill=dark, width=3)
            if i in (1, 2, 5) and 20 < hz < 20000:
                text = "%d" % hz if hz < 1000 else "%dk" % (hz // 1000)
                draw.text((at, h * 0.32), text, fill=dark, anchor="mm", font=ImageFont.load_default(h * 0.30))
    return np.array(picture)


def pointer(w, h):
    k = Layer(w, h)
    x, y = k.x - w / 2, k.y - h / 2
    k.put(np.clip(1 - np.abs(x - 1.5) / 4, 0, 1), (0, 0, 0), 0.4)
    k.put(edge(box(x, y, 3, h - 2, 1), 0.5), (0.80, 0.10, 0.06))
    k.put(edge(np.abs(x + 0.6) - 0.4, 0.4), (1.0, 0.45, 0.35), 0.8)
    return k.get()


TURN = np.pi * 1.5
UP = lambda value: TURN * (value - 0.5)

files = {
    "knob_metal.png":   strip(64, lambda v: knob(96, UP(v), (0.20, 0.21, 0.23), (0.70, 0.72, 0.76), (0.05, 0.05, 0.06), 0, True)),
    "knob_black.png":   strip(64, lambda v: knob(96, UP(v), (0.17, 0.17, 0.19), (0.15, 0.15, 0.17), (0.96, 0.96, 0.94), 22, False)),
    "knob_cream.png":   knob(128, 0.0, (0.80, 0.74, 0.62), (0.93, 0.88, 0.77), (0.42, 0.16, 0.10), 0, False),
    "handle_up.png":    handle(64, 36),
    "handle_right.png": np.rot90(handle(64, 36), -1),
    "switch_lever.png": np.vstack([lever(False), lever(True)]),
    "button_light.png": np.vstack([button(False), button(True)]),
    "record.png":       record(320),
    "coast.png":        coast(256),
    "drawing.png":      drawing(512, 256),
    "window.png":       window(256, 256),
    "eye.png":          strip(48, lambda v: eye(96, v)),
    "ball.png":         ball(64),
    "pointer.png":      pointer(16, 64),
    "scale.png":        scale(1200, 96),
    "night.jpg":        night(720, 540),
    "panel_metal.jpg":  metal(1200, 800),
    "panel_wood.jpg":   wood(1200, 800),
}
for name, pixels in files.items():
    Image.fromarray(pixels).save(OUT + "/" + name, **({"quality": 82} if name.endswith("jpg") else {"optimize": True}))

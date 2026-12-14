"""Tiny, unfiltered 240 × 160 drawing primitives for the PixelPom backgrounds."""

from functools import lru_cache
from math import pi, sin
from pathlib import Path
import random

from PIL import Image, ImageDraw

W, H = 240, 160
DEST = Path(__file__).resolve().parents[2] / 'web' / 'public' / 'scenes'


@lru_cache(maxsize=None)
def rgb(hex_color):
    return tuple(bytes.fromhex(hex_color))


def mix(a, b, t):
    return tuple(int(x + (y - x) * t) for x, y in zip(a, b))


class Canvas:
    def __init__(self, seed, size=(W, H)):
        self.random = random.Random(seed)
        self.image = Image.new('RGB', size)
        self.draw = ImageDraw.Draw(self.image)

    def gradient(self, *stops):
        for (start, a), (end, b) in zip(stops, stops[1:]):
            for y in range(start, end):
                t = (y - start) / (end - start)
                self.draw.line((0, y, self.image.width, y), fill=mix(rgb(a), rgb(b), t))

    def glow(self, x, y, rx, ry, color, strength=.5):
        """Tint pixels near a light, keeping the edges of drawn shapes sharp."""
        px = self.image.load()
        for yy in range(max(0, y - ry), min(self.image.height, y + ry + 1)):
            for xx in range(max(0, x - rx), min(self.image.width, x + rx + 1)):
                dist = ((xx-x) / rx) ** 2 + ((yy-y) / ry) ** 2
                if dist < 1:
                    px[xx, yy] = mix(px[xx, yy], rgb(color), strength * (1-dist)**3)

    def rect(self, x, y, width, height, color):
        if width > 0 and height > 0:
            self.draw.rectangle((x, y, x+width-1, y+height-1), fill=rgb(color))

    def poly(self, points, color):
        self.draw.polygon(points, fill=rgb(color))

    def line(self, points, color, width=1):
        self.draw.line(points, fill=rgb(color), width=width)

    def oval(self, x, y, rx, ry, color):
        self.draw.ellipse((x-rx, y-ry, x+rx, y+ry), fill=rgb(color))

    def disk(self, x, y, radius, color):
        self.oval(x, y, radius, radius, color)

    def star(self, x, y, color, size=2):
        self.rect(x-size, y, 2*size+1, 1, color)
        self.rect(x, y-size, 1, 2*size+1, color)

    def stars(self, n, colors, ymax=70):
        r = self.random
        for _ in range(n):
            x, y = r.randrange(W), r.randint(1, ymax)
            if 40 < x < 200 and 12 < y < 67:
                continue
            self.rect(x, y, 1, 1, r.choice(colors))

    def sprite(self, x, y, rows, palette):
        for dy, row in enumerate(rows):
            for dx, c in enumerate(row):
                if c in palette:
                    self.rect(x+dx, y+dy, 1, 1, palette[c])

    def cable(self, x1, y1, x2, y2, sag, color, width=1):
        path = []
        for x in range(x1, x2 + 1):
            u = (x-x1) / (x2-x1)
            y = round(y1 + u*(y2-y1) + 4*sag*u*(1-u))
            path.append((x, y))
        self.line(path, color, width)
        return path

    def cloud(self, x, y, width, height, colors, *, edge=True):
        r = self.random
        top, middle, base = colors
        for _ in range(width // 4):
            cx = r.randint(x, x + width)
            h = max(1, int(height * sin(pi*(cx-x)/width) * r.uniform(.45, 1.1)))
            w = r.randint(3, 9)
            self.oval(cx, y - h//2, w, max(1, h//2), top)
            self.rect(cx-w, y - h//2, 2*w, h//2 + 1, middle)
        if edge:
            self.rect(x, y, width, 1, base)
            for _ in range(width//7):
                self.rect(r.randint(x-6, x+width), y+r.randint(-1, 3), r.randint(3, 15), 1, base)

    def save(self, scene_id):
        DEST.mkdir(parents=True, exist_ok=True)
        self.image.save(DEST / (scene_id + '.png'), optimize=True)

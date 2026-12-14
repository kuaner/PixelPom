"""Repaint the six built-in 240 × 160 backgrounds with Python 3 and Pillow.

Run `python3 -B tools/art/generate.py` in the firmware directory. Times and all
other changing information are drawn separately by the clock and its web demo.
"""

from PIL import Image

import alpine
import cafe
import city
import desert
import lighthouse
import moon
from canvas import DEST, H, W


def main():
    for scene in (lighthouse, city, alpine, moon, desert, cafe):
        scene.render()
        path = DEST / f'{scene.__name__}.png'
        with Image.open(path) as image:
            if image.size != (W, H) or image.mode != 'RGB':
                raise ValueError(f'Expected a {W} × {H} RGB bitmap for {path.name}')
            image.verify()
        print(f'Generated {path.name}')


if __name__ == '__main__':
    main()

"""The coastal panorama behind the installation page, drawn at 560 × 210."""

from PIL import Image

from canvas import Canvas, DEST, mix, rgb

WIDTH, HEIGHT = 560, 210
HORIZON = 161


def cloudbank(p, x, y, lobes, shade, light, edge):
    """An uneven line of lit, overlapping cloud tops on one flat base."""
    r = p.random
    below = p.image.crop((0, y + 1, WIDTH, HEIGHT))
    for step, w, h in lobes:
        xx = x + step
        p.oval(xx, y, w, h, light)
        p.oval(xx - 2, y + max(1, h // 5), w, h, shade)
    p.image.paste(below, (0, y + 1))
    left = x + min(step - w for step, w, h in lobes) - 2
    right = x + max(step + w for step, w, h in lobes)
    p.rect(left - 2, y - 1, right - left + 7, 2, shade)
    p.rect(left + 3, y, right - left + 2, 1, edge)
    for _ in range((right - left) // 7):
        xx = r.randint(left - 6, right)
        w = r.randint(3, 15)
        if r.random() < .44:
            p.rect(xx, y - r.randint(1, 4), w, 1, light)


def clouds(p):
    # Only the top half of each lobe is visible above the cloud base.
    pale = ('ffecd3', 'fffdf0', 'ffdfb8')
    warm = ('ffcfaa', 'fff6d8', 'ffbc93')
    for x, y, shape, palette in [
        (0, 37, [(-4,18,17), (10,12,11), (20,10,8), (29,9,4)], pale),
        (246, 19, [(0,9,3), (12,12,7), (26,15,12), (39,9,6), (49,13,4)], pale),
        (259, 67, [(0,14,3), (14,10,7), (26,9,12), (40,15,18), (54,13,11)], pale),
        (524, 36, [(0,11,3),(14,10,7), (27,15,16), (43,14,18)], warm),
        (468, 74, [(0,12,4), (13,10,9), (26,11,6), (39,10,3)], warm),
        (536, 82, [(0,10,3), (14,11,8), (28,15,13)], warm),
        (4, 107, [(-9,18,17), (7,12,10), (18,11,5), (31,8,3)], pale),
        (224, 125, [(0,18,3), (17,13,8), (33,11,11), (46,13,8), (62,10,4)], pale),
        (244, 133, [(0,9,3), (10,11,5), (18,12,4)], warm),
    ]:
        cloudbank(p, x, y, shape, *palette)
        for _ in range(4):
            xx = x + p.random.randint(-6, 43)
            p.rect(xx, y + p.random.randint(2, 5), p.random.randint(3, 15), 1, palette[2])
    for x, y, w, c in [
        (0, 43, 18, 'ffddb3'), (38, 34, 11, 'ffecd3'), (213, 16, 17, 'fffdf0'),
        (228, 22, 12, 'ffe5c5'), (245, 71, 20, 'ffe4c2'), (239, 73, 9, 'ffe5c8'),
        (211, 126, 20, 'fff7dc'), (268, 105, 22, 'ffeed0'), (259, 107, 14, 'fff4dc'),
        (516, 32, 8, 'fff7df'), (530, 43, 25, 'fff0c7'), (499, 72, 18, 'ffce9f'),
    ]:
        p.rect(x, y, w, 1, c)


def sky(p):
    # The text side gradually warms into the apricot light over the water.
    p.gradient((0, 'ffdfbd'), (58, 'ffcfab'), (115, 'ffac81'),
               (147, 'ffda95'), (HORIZON, 'fff0ae'))
    ivory = rgb('fff4df')
    pixels = p.image.load()
    for y in range(HORIZON):
        for x in range(470):
            t = max(0.0, min(1.0, (x - 180 + abs(y - 15) * .43) / 287))
            pixels[x, y] = mix(ivory, pixels[x, y], t * t * (3 - 2 * t))
    p.glow(505, 126, 114, 101, 'ffed9b', .79)
    clouds(p)
    for rad, c in [(30, 'ffda81'), (28, 'ffe69a'), (27, 'fffabf'), (25, 'ffffdb')]:
        p.disk(504, 122, rad, c)
    for x, y, w, c in [
        (453, 107, 35, 'ffe39d'), (460, 109, 21, 'ffe9a3'), (472, 110, 12, 'fff0ac'),
        (513, 115, 19, 'ffe99c'), (519, 117, 28, 'fff4b7'), (464, 128, 30, 'ffcf83'),
        (479, 129, 19, 'ffec9d'), (461, 132, 27, 'fff5bc'), (504, 137, 26, 'ffdc8c'),
    ]:
        p.rect(x, y, w, 1, c)
    for x, y, s, c in [
        (24, 63, 2, 'ffcd8a'), (172, 10, 1, 'ffe7bb'), (225, 38, 2, 'ffca87'),
        (259, 87, 1, 'ffc68c'), (280, 33, 1, 'fffce6'), (271, 96, 3, 'ffb476'),
        (487, 21, 2, 'fffbd8'), (539, 61, 2, 'fff4bd'), (516, 85, 1, 'fff4b3'),
    ]:
        p.star(x, y, c, s)
    # Tiny gulls with stepped wingtips.
    for x, y, w, c in [(252, 51, 3, 'd99d7a'), (265, 45, 5, 'c78567'), (277, 50, 3, 'c78567'),
                       (497, 52, 4, '9c6263'), (510, 45, 6, '7e5362'), (522, 52, 3, 'b27060'),
                       (489, 85, 3, 'a5665e'), (500, 89, 2, 'a5665e')]:
        dy = max(1, w // 2)
        p.line([(x-w, y-dy), (x-dy, y-dy), (x, y), (x+dy, y-dy), (x+w, y-dy)], c)


def mountains(p):
    # Successive folded headlands, with the sun tracing the left of the eastern cliffs.
    p.poly([(0, 129), (13, 133), (22, 139), (30, 137), (49, 149), (71, 148), (81, 152),
            (94, 149), (106, 153), (117, 152), (143, 158), (160, 157), (174, 160),
            (192, 155), (200, 155), (215, 148), (235, 152), (246, 144), (255, 145),
            (267, 137), (284, 146), (299, 131), (324, 143), (341, 138), (375, 145),
            (384, 143), (414, 155), (432, 143), (449, 151), (463, 146), (473, 152),
            (487, 155), (506, 152), (518, 141), (524, 142), (551, 117), (560, 126),
            (560, 164), (0, 164)], 'ffcfac')
    p.poly([(0, 137), (18, 144), (25, 143), (34, 149), (55, 151), (67, 154), (97, 155),
            (131, 161), (0, 161)], 'f6b99c')
    p.poly([(179, 161), (209, 157), (227, 158), (247, 151), (264, 153), (284, 140),
            (290, 144), (320, 128), (354, 143), (361, 141), (394, 154), (426, 156),
            (449, 152), (466, 158), (488, 160), (508, 152), (526, 136), (532, 133),
            (544, 119), (560, 128), (560, 163), (179, 163)], 'dd9fa0')
    p.poly([(0, 139), (19, 146), (34, 150), (45, 155), (58, 156), (68, 159),
            (94, 161), (0, 161)], 'cf94a1')
    p.poly([(226, 161), (254, 157), (273, 158), (288, 151), (294, 151), (307, 147),
            (339, 156), (358, 151), (376, 153), (403, 144), (418, 151), (429, 150),
            (443, 152), (451, 156), (463, 157), (468, 161)], 'b08199')
    p.poly([(475, 161), (492, 157), (506, 155), (516, 144), (522, 142), (538, 125),
            (555, 103), (560, 105), (560, 161)], 'be8492')
    p.poly([(502, 157), (513, 150), (522, 149), (534, 135), (540, 132),
            (558, 113), (542, 134), (538, 143), (520, 154)], 'ec9c88')
    p.poly([(483, 161), (497, 159), (503, 159), (518, 154), (525, 150), (530, 148),
            (539, 138), (547, 136), (558, 121), (560, 121), (560, 161)], '8b7394')
    for x, y, w in [(0, 151, 31), (24, 148, 9), (54, 154, 27), (222, 154, 23),
                    (246, 149, 18), (480, 155, 29), (522, 140, 14)]:
        p.rect(x, y, w, 1, 'ffd39c')


def sea(p):
    r = p.random
    p.gradient((HORIZON, '99ded6'), (170, '70c8ce'), (184, '50b0c6'),
               (195, '3696b4'), (HEIGHT, '227497'))
    p.glow(501, 162, 118, 55, 'ffce8b', .70)
    p.rect(0, 161, WIDTH, 1, 'ffedae')
    for _ in range(630):
        x, y = r.randrange(WIDTH), r.randrange(162, HEIGHT)
        if y <= 168:
            palette = ['fcdf9a', 'cef2cc', 'fff7d3', '9ae0d6', '70c3cf']
        elif y < 181:
            palette = ['c5eec7', '80d6cf', '589fc3', 'ffedc3', '77cacf']
        elif y < 193:
            palette = ['89dbd6', '5eb8c6', 'aee8db', '2d87aa', '3c9bb4']
        else:
            palette = ['4ca9ba', '306c94', '3394ae', '2e7794', '5bbaca']
        p.rect(x, y, r.randint(2, 16), 1, r.choice(palette))
    for y in range(162, HEIGHT):
        spread = 31 - (y - 161) // 3
        x = 501 + r.randint(-8, 3)
        for _ in range(r.randint(2, 5)):
            xx = x + r.randint(-spread, spread)
            w = r.randint(2, 17)
            palette = ['ffdf88', 'fff9c4', 'ffae63', 'ffeb91', 'ffe1a0']
            p.rect(xx - w // 2, y, w, 1, r.choice(palette))
    for x, y in [(82, 174), (128, 189), (191, 179), (266, 187), (449, 172), (471, 194)]:
        p.star(x, y, 'fff3ae', 1)


def pine(p, x, y, h, bark, tip):
    r = p.random
    p.rect(x - h // 38, y - h, 1 + 2 * (h // 38), h, bark)
    for j in range(6):
        y0 = y - h + round(h * (.02 + j * .115))
        yy = y0 + max(1, round(h * .23))
        w = max(1, int(h * (.057 + .019 * j)))
        p.poly([(x, y0), (x-w, yy), (x, yy-w//3), (x+w, yy)], bark)
        if h > 13:
            side = 1 if x < 280 else -1
            for _ in range(1 + h // 14):
                k = r.randint(0, w)
                xx = x + side * k
                y1 = yy - int((w-k) * .56) - r.randint(0, max(1, h // 12))
                p.line([(xx, y1), (xx + side * 2, y1 + 2)], tip)
                p.rect(xx, yy, 1, r.randint(1, 3), bark)


def forest(p):
    r = p.random
    p.poly([(0, 146), (23, 153), (35, 154), (46, 159), (66, 161), (74, 164),
            (91, 165), (96, 167), (68, 168), (54, 166), (28, 169), (0, 167)], '537b92')
    p.poly([(560, 125), (545, 140), (530, 151), (521, 158), (510, 160),
            (508, 162), (560, 163)], '3f6983')
    for _ in range(116):
        x = r.randrange(78)
        y = int(151 + x * .19)
        h = r.randint(4, 12) if x < 27 else r.randint(2, 7)
        pine(p, x, y + 2, h, '537b92', '739299')
        x = r.randrange(517, 560)
        y = int(161 - (x - 517) * .6)
        pine(p, x, y + 2, r.randint(3, 10), '3f6983', '517589')
    p.poly([(0, 151), (34, 160), (45, 164), (58, 164), (61, 166), (72, 168),
            (60, 170), (41, 170), (33, 172), (32, 177), (0, 179)], '28546b')
    p.poly([(560, 143), (542, 155), (535, 157), (531, 162), (519, 164),
            (516, 166), (531, 167), (560, 164)], '244b64')
    for _ in range(45):
        x = r.randrange(57)
        y = 155 + x // 4
        pine(p, x, y + 1, r.randint(4, 17) if x < 21 else r.randint(3, 8), '28546b', '4a838a')
        x = r.randrange(526, 560)
        y = 164 - (x - 526) // 2
        pine(p, x, y + 1, r.randint(4, 14), '244b64', '517589')
    for side in [0, 1]:
        for _ in range(86):
            t = r.randrange(1, 76 if not side else 39)
            x = t if not side else 560 - t
            y = r.randint(168, 179) if not side else r.randint(168, 173)
            p.rect(x, y, r.randint(1, 10), 1, r.choice(['376780','306a82','44839a','5eacc0']))
    # Dark close trees and warm sunlit flecks at the water's edge.
    p.poly([(0, 164), (32, 177), (38, 176), (47, 180), (62, 181), (67, 185),
            (84, 190), (108, 194), (115, 198), (137, 206), (165, 210), (0, 210)], '174258')
    p.poly([(560, 156), (541, 166), (535, 174), (526, 174), (521, 182),
            (510, 186), (504, 192), (485, 197), (476, 202), (449, 205),
            (431, 210), (560, 210)], '174258')
    for x, y, h in [(0, 173, 57), (11, 177, 53), (22, 181, 29), (32, 181, 23),
                    (37, 184, 16), (55, 185, 16), (506, 193, 14), (515, 187, 22),
                    (526, 183, 30), (537, 178, 43), (550, 174, 71), (558, 170, 59)]:
        pine(p, x, y, h, '174258', '337173')
    p.poly([(0, 165), (19, 182), (40, 187), (69, 191), (84, 198), (109, 200),
            (114, 204), (139, 210), (0, 210)], '102f48')
    p.poly([(560, 169), (532, 185), (519, 191), (510, 199), (490, 201),
            (486, 204), (464, 210), (560, 210)], '102f48')
    for x, y, h in [(0, 204, 78), (13, 202, 54), (28, 204, 43), (45, 207, 38),
                    (58, 206, 36), (72, 208, 27), (85, 210, 21), (101, 210, 13),
                    (479, 210, 10), (496, 211, 26), (506, 210, 18), (517, 209, 43),
                    (534, 206, 52), (551, 205, 73), (560, 200, 88)]:
        pine(p, x, y, h, '102f48', '195060')
    for _ in range(320):
        t = r.randrange(0, 136)
        x = t if r.random() < .6 else 556 - int(t * .62)
        y = 192 + t // 7 + r.randint(-3, 9)
        w, h = r.randint(1, 5), r.randint(2, 9)
        p.poly([(x-1, y), (x + r.choice([-1, 1]) * w, y-h), (x+1, y)],
               r.choice(['0d2c41', '174656', '276564', '337968']))
        if r.random() < .20:
            p.rect(x, y-h, 2, 1, r.choice(['ff974f', 'f7c86a', 'ffdca9']))


def render():
    p = Canvas(804, (WIDTH, HEIGHT))
    sky(p)
    mountains(p)
    sea(p)
    forest(p)
    image = p.image.resize((3 * WIDTH, 3 * HEIGHT), Image.Resampling.NEAREST)
    image.save(DEST.parent / 'coast.png', optimize=True)


if __name__ == '__main__':
    render()

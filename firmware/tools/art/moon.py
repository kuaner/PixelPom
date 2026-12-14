"""The floating vermilion gate at spring high tide."""

from canvas import Canvas


def blossoms(p, x, y, rx, ry, colors):
    dark, mid, light, gleam = colors
    r = p.random
    for _ in range(rx * ry // 2):
        dx, dy = (r.randint(-rx, rx), r.randint(-ry, ry))
        if (dx / rx) ** 2 + (dy / ry) ** 2 > 1:
            continue
        p.oval(x + dx, y + dy, r.randint(1, 5), r.randint(1, 3), dark if dy < 0 else mid)
    for _ in range(rx * ry // 2):
        dx, dy = (r.randint(-rx, rx), r.randint(-ry, ry))
        if (dx / rx) ** 2 + (dy / ry) ** 2 > 1:
            continue
        if dy > 1:
            c = r.choice([mid, light, light, gleam])
        else:
            c = r.choice([dark, dark, mid, mid, light])
        p.rect(x + dx, y + dy, r.randint(1, 3), r.randint(1, 2), c)


def render():
    p = Canvas(721)
    r, rect, poly, line, disk = (p.random, p.rect, p.poly, p.line, p.disk)
    ink = '09122f'
    p.gradient((0, '100e33'), (48, '202960'), (79, '3765a1'), (109, '58d0cf'))
    p.glow(67, 90, 59, 74, '6ad2eb', 0.44)
    p.stars(175, ['a0cae2', '73acd9', '5b6bc0', '5369b2', 'dfe8d7'], 93)
    for x, y, s in [(140, 13, 1), (212, 31, 2), (73, 18, 1), (124, 67, 1), (31, 78, 1), (31, 45, 2)]:
        p.star(x, y, 'd9f4ed', s)

    # Layered wisps of high cloud.
    for x, y, width in [
        (5, 60, 48), (15, 63, 21), (65, 70, 42), (178, 64, 51), (166, 68, 35), (102, 90, 72),
        (81, 92, 35), (9, 85, 38), (175, 81, 54),
    ]:
        for _ in range(8):
            rect(
                r.randint(x, x + width), y - r.randint(-1, 2), r.randint(2, 15), 1,
                r.choice(['5189b8', '608cc1'] if y < 80 else ['87d3db', '80c4df']),
            )
    p.glow(67, 90, 41, 40, 'aaf6ee', 0.68)
    disk(67, 90, 20, '86efe6')
    disk(67, 90, 19, 'c7fff1')
    disk(67, 90, 18, 'fff9dd')
    for x, y, w, h in [(56, 87, 7, 3), (60, 82, 3, 2), (72, 97, 6, 2), (75, 94, 3, 4), (58, 94, 3, 3)]:
        p.oval(x, y, w // 2, h // 2, 'e4f9df')
    rect(79, 83, 20, 1, 'c5f5e9')
    rect(77, 85, 30, 1, 'd8f9de')
    rect(47, 81, 12, 1, 'c7f9ec')
    for x, y, s in [(86, 69, 3), (99, 73, 4), (107, 69, 2)]:
        line([(x - s, y - 1), (x - 1, y), (x, y + 1), (x + 1, y), (x + s, y - 1)], '263568')

    # Mountain layers and distant silhouettes.
    poly([
        (0, 64), (15, 72), (21, 81), (36, 84), (46, 92), (53, 94), (67, 101), (79, 97), (91, 98),
        (112, 89), (124, 95), (147, 89), (165, 88), (179, 84), (190, 87), (221, 68), (240, 72),
        (240, 109), (0, 109),
    ], '4373a3')
    poly([
        (0, 78), (12, 76), (19, 84), (26, 85), (34, 91), (50, 97), (53, 101), (61, 105), (79, 104),
        (104, 98), (108, 95), (124, 99), (145, 94), (166, 97), (186, 89), (201, 93), (224, 77),
        (240, 72), (240, 109), (0, 109),
    ], '284880')
    poly([
        (0, 76), (9, 83), (31, 96), (41, 102), (68, 108), (96, 106), (107, 102), (118, 103),
        (129, 98), (145, 106), (153, 107), (171, 101), (184, 99), (199, 92), (211, 92), (229, 86),
        (240, 79), (240, 109), (0, 109),
    ], '172c5e')
    for _ in range(130):
        x = r.randrange(0, 244)
        y = min(109, round(102 - abs(x - 119) * 0.025))
        if x < 48 or x >= 173:
            y -= int(abs(x - 120) * 0.18) - 15
            rect(x, y, r.randint(2, 6), 13, '14275a')
            if _ % 3 == 0:
                rect(x, y + 2, r.choice([1, 2]), 1, r.choice(['f38e84', 'ffce97', '5f73c8']))

    # Low three-storey pagoda on the far shore.
    rect(31, 78, 1, 8, '172757')
    for j in range(3):
        y = 85 + j * 5
        w = 6 + j
        poly([
            (31, y - 3), (31 + w - 1, y), (31 + w, y - 1), (31 + w - 1, y + 1), (31 - w + 1, y + 1),
            (31 - w, y - 1), (31 - w + 1, y),
        ], '131c43')
        rect(27, y + 1, 9, 4, '141f46')
        rect(31, y + 2, 4, 1, 'ff9f71')
        rect(32, y + 2, 1, 1, '481e46')
    p.gradient((109, '408dba'), (116, '326da3'), (132, '1c4382'), (160, '101a49'))
    rect(0, 108, 240, 1, '60b9da')
    for _ in range(285):
        x, y = (r.randrange(240), r.randint(109, 159))
        c = r.choice([
            '56c3d9', '76c7e0', '4896c0', '284588',
        ] if y < 124 else ['244c8a', '3662a7', '0d2552', '29639a'])
        rect(x, y, r.randint(1, 12), 1, c)
    for y in range(109, 160):
        spread = int(13 + (y - 109) * 0.28)
        for _ in range(r.randint(1, 4)):
            x = 67 + r.randint(-spread, spread)
            rect(
                x - r.randint(1, 6), y, r.randint(2, 16), 1,
                r.choice(['7df1e9', 'f9fce7', 'b5f6e2'] if y < 127 else ['67ced6', '77d3ed', '46adc7']),
            )

    # Vermilion torii and its broken reflection.
    for y in range(124, 160):
        for x in (128, 165):
            rect(
                x + r.randint(-5, 2), y, r.randint(3, 9), 1,
                r.choice(['311c45', '0c1c43', '971d47', '66345a']),
            )
    for x in (128, 165):
        p.oval(x, 125, 12, 2, '122353')
        rect(x - 7, 127, 15, 1, '4888be')
        rect(x - 3, 86, 7, 39, '431635')
        rect(x - 2, 89, 5, 31, 'c02b3f')
        rect(x - 3, 92, 2, 28, 'f05440')
        rect(x - 3, 102, 1, 13, 'ffae6b')
        rect(x - 4, 118, 9, 6, '111638')
        rect(x - 4, 118, 9, 1, 'f05b4a')
        rect(x - 2, 120, 2, 3, '47234a')
        for lean in [-1, 1]:
            xx = x + lean * 7
            poly([(xx - 1, 110), (xx + 1, 110), (xx + 2, 125), (xx - 2, 125)], '8b203d')
            rect(xx - 1, 111, 1, 11, 'fc613a')
            rect(xx - 2, 121, 5, 4, '131739')
        rect(x - 10, 109, 21, 3, '6c1838')
        rect(x - 10, 109, 21, 1, 'f63934')
        rect(x - 11, 108, 23, 1, 'ff9e5d')
    rect(117, 98, 60, 4, '8f2037')
    rect(117, 98, 60, 1, 'ff9861')
    rect(117, 99, 60, 1, 'e93d33')
    rect(116, 98, 2, 4, '3a1840')
    rect(176, 98, 2, 4, '3a1840')
    rect(143, 88, 7, 11, '9a2741')
    rect(144, 89, 5, 9, 'ffbc76')
    rect(145, 90, 3, 7, '352449')
    rect(146, 91, 1, 4, 'ffd875')
    for x in (127, 164):
        rect(x - 4, 87, 11, 4, '76213d')
        rect(x - 3, 90, 9, 1, 'df4432')
    roof = [
        (109, 79), (113, 81), (124, 83), (168, 83), (179, 81), (184, 79), (181, 86), (170, 89),
        (123, 89), (112, 86),
    ]
    poly(roof, 'a91f38')
    line([(111, 84), (123, 87), (170, 87), (182, 84)], 'f45531')
    poly([
        (108, 78), (112, 80), (125, 82), (167, 82), (180, 80), (185, 78), (182, 83), (168, 86),
        (125, 86), (111, 83),
    ], '101735')
    line([(109, 79), (112, 80), (125, 82), (167, 82), (180, 80), (184, 79)], '708bb3')

    # Floating lanterns glow in water.
    for x, y, k in [
        (91, 130, 1), (51, 141, 2), (102, 119, 1), (71, 114, 1), (183, 136, 2), (113, 147, 2),
        (152, 116, 1),
    ]:
        p.glow(x, y, 10 * k, 9 * k, 'ff5e62', 0.31)
        for i in range(2, 4 * k + 2):
            rect(
                x - r.randint(0, k + 1), y + i, r.randint(1, 2 * k + 1), 1,
                r.choice(['f88359', 'e95650', 'ec9687']),
            )
        rect(x - k - 1, y, 2 * k + 3, 1, '451934')
        rect(x - k, y - 2 * k, 2 * k + 1, 2 * k, 'ff804a')
        rect(x - k + 1, y - 2 * k, 2 * k - 1, 2 * k, 'fff6a3')
        rect(x - k, y - 2 * k, 2 * k + 1, 1, 'ffbd78')

    # Boughs and spring blossom framing.
    poly([
        (240, 11), (225, 23), (208, 63), (208, 78), (200, 95), (197, 118), (208, 132), (219, 133),
        (210, 116), (212, 95), (223, 68), (224, 44), (240, 28),
    ], ink)
    for path in [
        [(214, 91), (224, 84), (228, 75), (237, 68)], [(210, 74), (198, 64), (184, 61)],
        [(219, 41), (203, 38), (192, 31)], [(222, 74), (229, 65), (230, 55)],
        [(238, 23), (199, 15), (182, 8)], [(240, 29), (213, 18), (193, 20)],
    ]:
        line(path, ink, 3)
    poly([(0, 26), (22, 20), (40, 4), (54, -1), (59, -1), (26, 24), (0, 33)], ink)
    line([(0, 13), (25, 31), (35, 33), (44, 32)], ink, 2)
    colors = ('602553', '9c3966', 'ec668b', 'ffc7b1')
    for x, y, rx, ry in [
        (0, 5, 28, 10), (35, 5, 23, 6), (1, 19, 20, 7), (25, 28, 12, 5), (6, 38, 8, 4),
        (238, 15, 18, 14), (207, 6, 26, 8), (189, 10, 12, 5), (225, 28, 17, 6), (196, 32, 13, 4),
        (234, 52, 21, 9), (225, 67, 10, 6), (195, 61, 12, 6), (208, 65, 14, 5), (232, 74, 10, 6),
    ]:
        blossoms(p, x, y, rx, ry, colors)
    poly([
        (0, 109), (11, 113), (25, 128), (41, 132), (24, 134), (34, 138), (41, 146), (78, 155),
        (91, 160), (0, 160),
    ], ink)
    poly([
        (240, 104), (218, 107), (200, 118), (190, 128), (224, 130), (217, 135), (195, 139),
        (187, 146), (164, 147), (157, 154), (127, 160), (240, 160),
    ], ink)
    for x, y, rx, ry in [
        (4, 112, 20, 11), (21, 120, 8, 6), (7, 133, 17, 8), (22, 138, 10, 5), (231, 104, 23, 9),
        (210, 122, 14, 7), (227, 119, 22, 10), (201, 142, 16, 7),
    ]:
        blossoms(p, x, y, rx, ry, ('30184c', '6d245b', 'af406c', 'f4789a'))
    for _ in range(94):
        x, y = (r.randrange(240), r.randrange(160))
        if 40 < x < 198 and 13 < y < 70:
            continue
        c = r.choice(['f19cad', 'ec5a8b', 'ffcfba', 'db5686'])
        rect(x, y, r.choice([1, 1, 2, 3]), 1, c)
        if _ % 4 == 0:
            rect(x + 1, y - 1, 1, 1, c)
    p.save('moon')


if __name__ == '__main__':
    render()

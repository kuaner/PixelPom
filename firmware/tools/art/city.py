"""An after-hours noodle shop above a neon sea of office windows."""

from canvas import Canvas, W


def render():
    p = Canvas(78)
    r, rect, line, poly = p.random, p.rect, p.line, p.poly
    ink = '0f0e2a'
    p.gradient(
        (0, '141337'), (46, '352875'), (69, '663894'), (91, 'dc578b'), (108, 'ff945d'),
        (160, 'd44689'),
    )
    p.glow(107, 93, 94, 46, 'ffae6c', 0.42)
    p.stars(145, ['8470c8', '7065bb', 'ffb0c2', '58b6ed', '584ca1'])
    for x, y in [(43, 10), (198, 17), (27, 43), (154, 7), (84, 70)]:
        p.star(x, y, 'ffc8af', 1)
    p.glow(204, 37, 26, 22, 'e861e8', 0.35)
    p.disk(204, 37, 8, 'ffd2c1')
    p.disk(202, 34, 7, '7141a0')
    p.star(213, 26, 'ffe2be')

    # Closing cloud banks and a small jet contrail.
    for x, y, w, h in [
        (-8, 67, 60, 11), (27, 72, 35, 6), (152, 79, 28, 5), (58, 82, 34, 4), (93, 88, 51, 4),
        (186, 67, 69, 12), (177, 73, 51, 5),
    ]:
        p.cloud(x, y, w, h, ('643687', '884194', 'e762a0'))
    line([(118, 82), (133, 78), (140, 77)], 'ffac98')
    rect(138, 76, 4, 1, 'ffddaa')
    rect(139, 75, 1, 1, 'fff4cd')

    def tower(x, y, w, front, side, glow, lit):
        rect(x, y, w, 145 - y, front)
        left = max(2, w // 4)
        rect(x, y, left, 145 - y, side)
        rect(x + left, y, w - left, 1, glow)
        if r.random() < 0.6:
            rect(x + 1, y - 3, w // 2, 3, side)
            rect(x + 2, y - r.randint(4, 9), 1, 6, side)
        pitch = r.choice([3, 4])
        step = r.choice([3, 4])
        for yy in range(y + 2, 140, pitch):
            for xx in range(x + left + 1, x + w - 1, step):
                if r.random() < 0.65:
                    rect(xx, yy, step - 1, r.choice([1, 1, 2]), r.choice(lit))
        rect(x + w - 1, y + 2, 1, r.randint(5, 14), glow)

    # Distant skyline, then several distinct overlapping silhouettes.
    for x in range(-4, 244, 4):
        y = r.randint(88, 107) + max(0, 10 - abs(x - 115) // 5)
        rect(x, y, r.randint(3, 9), 54, 'c04a87')
        rect(x + 2, y - r.randint(1, 5), 1, 5, 'c04a87')
    for x in range(0, W, 8):
        y = r.randint(89, 105) + max(0, 10 - abs(x - 120) // 4)
        tower(
            x, y, r.randint(8, 14), '813581', '9c4088', 'fc8996',
            ['ffb87d', 'ed7292', 'dc5888', 'cd57a3', '843f8b'],
        )

    # A communications tower with a red beacon.
    x = 171
    poly([(x - 12, 124), (x - 4, 88), (x - 2, 81), (x, 66), (x + 3, 86), (x + 10, 116)], '46266e')
    rect(x, 62, 1, 36, '732965')
    for y0, half in [(70, 1), (76, 2), (82, 4), (84, 5), (91, 3), (96, 7), (99, 8)]:
        rect(x - half, y0, 2 * half + 1, 3, '342159')
        rect(x - half, y0, half + 1, 1, 'ff5c86')
        rect(x + 1, y0, half, 1, '51d9f6')
    p.glow(x, 62, 7, 7, 'ff379b', 0.6)
    rect(x, 61, 1, 2, 'fff1bc')
    for x, y, w in [
        (4, 88, 18), (16, 71, 14), (28, 82, 17), (47, 95, 19), (89, 85, 13), (102, 98, 8),
        (119, 106, 11), (136, 94, 18), (152, 103, 16), (177, 83, 14), (187, 71, 17), (201, 78, 20),
    ]:
        tower(
            x, y, w, '422365', '2b2058', 'b649a6',
            ['693283', '864da6', 'f280ac', '8063ce', 'ffbd88', '8da2ef'],
        )
    rect(94, 90, 2, 23, '55cfee')
    rect(98, 93, 1, 15, 'b453da')
    for y in range(78, 112, 4):
        rect(188, y, 13, 1, '705bcb')
        rect(194, y, 5, 1, '45c2f5')
    for x, y, w in [
        (9, 100, 18), (37, 88, 12), (51, 108, 16), (81, 103, 15), (98, 110, 19), (113, 118, 23),
        (132, 104, 17), (153, 110, 15), (169, 101, 14), (186, 99, 15),
    ]:
        tower(
            x, y, w, '231c50', '151732', '6559c9',
            ['3275b2', '044989', '4595da', '3d417a', '49368c', 'ff629a', 'f9a396'],
        )
    for y in (92, 95, 98, 101):
        rect(40, y, 5, 1, '57eeff')
    rect(135, 106, 12, 6, '6137a2')
    rect(136, 107, 10, 4, 'df509e')
    rect(137, 108, 7, 1, 'fff1bc')
    p.glow(141, 108, 17, 11, 'fa4bbb', 0.33)
    for y in (107, 114):
        rect(171, y, 10, 4, '0c355b')
        rect(172, y, 8, 1, '62cbee')

    # Foreground apartment towers on both sides frame the view.
    rect(0, 34, 12, 126, ink)
    rect(6, 41, 10, 83, '272061')
    rect(0, 45, 16, 4, '161738')
    rect(11, 22, 2, 23, ink)
    rect(7, 23, 12, 1, ink)
    rect(8, 25, 10, 1, '1b1941')
    rect(0, 51, 20, 3, ink)
    rect(0, 54, 18, 84, '121637')
    rect(15, 54, 3, 74, '2659a6')
    for y in range(57, 118, 14):
        rect(0, y, 12, 9, '32346d')
        rect(1, y, 10, 8, '177ab2')
        rect(1, y + 1, 10, 2, '8feafd')
        rect(1, y + 3, 3, 4, '4cdcf9')
        rect(5, y, 1, 8, ink)
        rect(0, y + 7, 14, 1, '487bc2')
        rect(0, y + 8, 14, 1, ink)
    rect(220, 30, 20, 102, ink)
    rect(221, 32, 5, 113, '4f245e')
    rect(225, 35, 2, 113, '29214e')
    rect(225, 10, 1, 20, ink)
    rect(233, -1, 8, 40, ink)
    rect(216, 29, 24, 3, ink)
    rect(216, 32, 24, 1, 'f056ac')
    for y in range(38, 120, 13):
        rect(230, y, 11, 9, '702c80')
        rect(231, y + 1, 10, 6, 'ee4583')
        rect(231, y + 1, 8, 2, 'ff999d')
        rect(236, y, 1, 8, ink)
        rect(228, y + 8, 12, 1, '8c4e98')
        rect(227, y + 9, 13, 2, ink)

    # Neon ramen sign, hand-drawn on a night-blue enamel lightbox.
    rect(203, 59, 20, 2, ink)
    rect(202, 89, 23, 2, ink)
    rect(199, 55, 22, 42, '151837')
    rect(199, 55, 19, 42, '82356f')
    rect(200, 56, 17, 39, 'ff459a')
    rect(201, 57, 15, 37, '271341')
    rect(202, 58, 13, 35, '431849')
    rect(199, 56, 1, 39, 'fcc0ac')
    for x in (205, 209, 213):
        line([(x, 70), (x, 68), (x - 1, 67), (x - 1, 65), (x, 64), (x, 62)], 'ff7dbb')
    rect(203, 73, 11, 1, 'ff998b')
    rect(203, 74, 11, 1, 'fff5c4')
    line([(203, 75), (206, 80), (211, 80), (214, 75)], 'ff7daa', 2)
    rect(206, 82, 6, 1, 'fff9b3')
    rect(204, 87, 9, 2, '58e6ef')
    p.glow(210, 76, 29, 37, 'ff2890', 0.2)
    p.cable(-1, 36, 57, 87, 9, '331c5e')
    p.cable(165, 93, 248, 53, 11, '272047')
    p.cable(187, 92, 247, 72, 8, '552162')
    p.cable(-1, 38, 54, 81, 7, '161637')

    # Terrace handrail and reflections.
    for x in (27, 63, 101, 139, 177, 215):
        rect(x, 115, 3, 31, ink)
        rect(x + 3, 118, 1, 17, '484290')
    rect(0, 113, 240, 1, 'ed6fa8')
    rect(0, 114, 240, 3, '181535')
    rect(0, 117, 240, 1, '3a347d')
    rect(0, 125, 240, 2, '181535')
    rect(0, 134, 240, 26, '141435')
    rect(0, 134, 240, 1, '5d4b99')
    rect(0, 135, 240, 4, '292359')
    for _ in range(53):
        x, y = (r.randint(-4, 239), r.randint(134, 137))
        rect(x, y, r.randint(1, 10), 1, r.choice(['2a438c', '3f4bb5', 'e25ca5', 'ea83ac', '413378']))
    rect(0, 139, 240, 2, '2d2464')
    rect(0, 141, 240, 1, '443a83')
    for x in range(-13, 240, 35):
        rect(x, 142, 1, 17, '242351')
        rect(x, 142, 34, 2, '171538')

    # A cat watches the skyline with its tail hanging over the edge.
    rect(40, 126, 59, 34, '0b0d29')
    rect(42, 128, 55, 31, '292551')
    rect(44, 130, 50, 30, '111431')
    rect(44, 130, 51, 2, '1c173f')
    for y in range(135, 158, 4):
        rect(49, y, 40, 1, '282758')
        rect(84, y, 5, 1, '3e3872')
    rect(37, 122, 64, 5, '12112e')
    rect(37, 120, 64, 2, '353a79')
    rect(54, 120, 47, 1, 'e883b9')
    rect(37, 120, 15, 1, '5dc9fd')
    cat = '100f26'
    line([(71, 119), (63, 122), (58, 127), (57, 134), (54, 140), (49, 142), (45, 141)], '382454', 6)
    line([(71, 119), (63, 122), (58, 127), (57, 134), (54, 140), (49, 142), (45, 141)], cat, 5)
    rect(43, 139, 4, 4, cat)
    rect(55, 129, 2, 5, '271c47')
    poly([
        (68, 120), (64, 118), (64, 111), (66, 105), (70, 101), (70, 99), (67, 97), (66, 93),
        (66, 85), (72, 90), (79, 89), (84, 85), (84, 94), (85, 96), (83, 99), (80, 101), (81, 109),
        (84, 116), (86, 118), (86, 120),
    ], 'ff889e')
    poly([
        (68, 120), (64, 118), (64, 111), (66, 104), (70, 101), (70, 99), (67, 97), (66, 93),
        (66, 85), (72, 90), (79, 90), (83, 86), (83, 94), (84, 96), (82, 99), (79, 100), (80, 109),
        (83, 116), (85, 118), (85, 120),
    ], cat)
    rect(70, 100, 10, 2, 'd13275')
    rect(76, 100, 4, 1, 'ff657e')
    rect(79, 101, 2, 2, 'ffd88f')
    rect(81, 94, 1, 2, 'ffe3aa')
    rect(67, 91, 1, 5, '47317f')
    for x in [0, 8, 19, 25, 111, 206, 215, 234, 238]:
        y = 135 if x < 80 else 143
        if x == 111:
            y = 145
        for _ in range(12):
            dx, dy = (r.randint(-10, 10), r.randint(3, 23))
            poly(
                [
                    (x, y), (x + dx // 2 + 2, y - dy // 2), (x + dx, y - dy),
                    (x + dx // 2 - 2, y - dy // 2),
                ],
                r.choice(['0c0f2b', '16153b', '26194c']),
            )
        rect(x - 4, y, 10, 22, ink)
        rect(x - 5, y - 2, 12, 2, '2c2151')
    p.save('city')


if __name__ == '__main__':
    render()

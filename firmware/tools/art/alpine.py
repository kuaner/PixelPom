"""An alpine local glides over a stone viaduct in the morning light."""

from canvas import Canvas


def pine(p, x, y, h, dark, light):
    r = p.random
    p.rect(x, y - h + 1, max(1, h // 25), h, dark)
    for j in range(5):
        top = y - h + round(h * j * 0.15)
        w = max(1, round(h * (0.07 + 0.022 * j)))
        bottom = top + max(3, h // 4)
        p.poly([(x, top), (x + w, bottom), (x, bottom - w // 3), (x - w, bottom)], dark)
        if light:
            p.poly([(x, top), (x - 1, top + h // 8), (x - w, bottom), (x - w // 2, bottom - 1)], light)
            for _ in range(w // 2):
                p.rect(x - r.randint(1, w), bottom - r.randint(0, 2), 2, 1, light)


def mountain(p, x, y, size, colors):
    face, shadow, snow, cold = colors

    def shape(points, c):
        p.poly([(x + round(a * size), y + round(b * size)) for a, b in points], c)

    shape([
        (-50, 42), (-26, 23), (-22, 16), (-15, 18), (-8, 7), (-5, 7), (0, 0), (9, 11), (13, 10),
        (19, 18), (23, 19), (31, 27), (43, 32), (66, 53), (-62, 53),
    ], face)
    shape([
        (0, 0), (9, 11), (13, 10), (19, 18), (22, 19), (34, 30), (44, 33), (65, 53), (28, 53),
        (14, 34), (9, 29), (11, 36), (0, 21), (4, 20), (-1, 13), (1, 7),
    ], shadow)
    shape([
        (-20, 32), (-10, 16), (-13, 18), (-7, 10), (-8, 17), (-2, 13), (-8, 25), (-9, 25), (-8, 20),
    ], shadow)
    shape([(-2, 14), (1, 10), (4, 19), (2, 17), (8, 25), (6, 24), (11, 31), (4, 25), (-1, 19)], cold)
    shape([
        (-23, 19), (-15, 18), (-8, 7), (-5, 7), (0, 0), (9, 11), (13, 10), (19, 18), (10, 14),
        (9, 18), (4, 10), (5, 15), (-1, 8), (-3, 13), (-2, 8), (-8, 14), (-7, 10), (-15, 21),
        (-14, 19), (-27, 26),
    ], snow)
    shape([
        (0, 0), (9, 11), (13, 10), (19, 18), (13, 12), (10, 14), (9, 18), (8, 13), (5, 12), (4, 9),
        (4, 12), (0, 7),
    ], cold)
    shape([(-20, 15), (-14, 19), (-22, 18), (-24, 22), (-29, 24)], snow)
    shape([(13, 16), (19, 19), (21, 20), (28, 27), (23, 24), (24, 28)], face)


def render():
    p = Canvas(258)
    rect, line, poly, r = p.rect, p.line, p.poly, p.random
    p.gradient(
        (0, '0a3558'), (46, '137397'), (69, '63bfc4'), (87, 'ffebbd'), (140, '4fae9e'),
        (160, '266881'),
    )
    p.glow(195, 72, 65, 38, 'ffdeb0', 0.45)
    for x, y, w, h in [
        (13, 12, 16, 2), (140, 7, 30, 1), (-10, 57, 39, 18), (18, 66, 31, 6), (181, 68, 41, 6),
        (199, 56, 50, 14), (110, 77, 42, 7), (38, 79, 30, 9),
    ]:
        cs = ('ffe9c2', 'f7b79c', 'fff6cc') if y > 30 else ('20749c', '2887ae', '2b80a9')
        p.cloud(x, y, w, h, cs)
    for x, y in [(34, 21), (222, 25), (158, 17)]:
        p.star(x, y, 'c8f4da', 1)
    for x, y, s in [(45, 58, 4), (56, 61, 2), (63, 57, 2)]:
        line([(x - s, y), (x - 1, y + 1), (x, y + 2), (x + 2, y), (x + s, y)], '154c70')
    mountain(p, 225, 50, 1.35, ('649db1', '547fa2', 'ffe5c1', '94b6c5'))
    mountain(p, 94, 73, 0.83, ('659fad', '467697', 'eff8d9', 'a1d6cc'))
    mountain(p, 146, 62, 1.1, ('649ba6', '435e89', 'fff6d1', 'a5d7df'))
    mountain(p, 58, 67, 1, ('6396a3', '406a8c', 'fff9d8', 'afd8d9'))
    mountain(p, 12, 53, 1.35, ('6596a8', '385a7c', 'fff9cc', '9ed4d6'))

    # Slopes, patches of sunlight and distant pines.
    poly([
        (0, 71), (20, 79), (39, 83), (62, 97), (84, 102), (103, 109), (153, 98), (210, 85),
        (240, 71), (240, 137), (0, 137),
    ], '377787')
    poly([
        (0, 91), (45, 98), (82, 110), (122, 104), (162, 93), (169, 94), (196, 83), (240, 78),
        (240, 130), (0, 130),
    ], '3b937f')
    poly([(109, 107), (155, 91), (182, 87), (166, 94), (182, 91), (151, 103)], '60ab77')
    for _ in range(130):
        x = r.randrange(240)
        y = int(115 - abs(121 - x) * 0.29) + r.randint(0, 6)
        pine(p, x, y, r.randint(3, 10), '285d6c', None)
    poly([
        (0, 80), (44, 95), (70, 108), (96, 114), (128, 110), (158, 106), (199, 94), (240, 80),
        (240, 132), (0, 132),
    ], '2e6760')
    poly([
        (0, 92), (25, 98), (82, 117), (109, 123), (139, 118), (171, 110), (196, 98), (240, 85),
        (240, 135), (0, 135),
    ], '69a957')
    for _ in range(82):
        x = r.randrange(240)
        y = int(129 - abs(125 - x) * 0.38) + r.randint(-2, 4)
        pine(p, x, y, r.randint(4, 12), '24565a', None)

    # The turquoise river catches the light through each arch.
    p.gradient((119, '77ccb2'), (133, '369791'), (160, '18416b'))
    for _ in range(100):
        x, y = (r.randint(10, 210), r.randint(120, 159))
        rect(x, y, r.randint(1, 9), 1, r.choice(['8ce0b6', '84c999', '297a85', '387f83', '1a607a']))
    poly([
        (0, 103), (38, 116), (80, 124), (121, 126), (106, 128), (131, 129), (125, 130), (0, 150),
    ], '408b57')
    poly([
        (240, 107), (209, 119), (183, 121), (149, 126), (167, 126), (161, 129), (204, 134),
        (240, 133),
    ], '3b825e')

    # Bridge. Carve visible semicircles in screen space, retaining the water.
    for center in (34, 72, 110, 148, 186, 224):
        for a in range(-19, 19):
            inner = 141 - round(max(0, 15 ** 2 - a ** 2) ** 0.5) if abs(a) <= 15 else 142
            outer = 141 - round(max(0, 17 ** 2 - a ** 2) ** 0.5) if abs(a) <= 17 else 142
            x = center + a
            rect(x, 120, 1, inner - 119, '8b8171')
            rect(x, outer, 1, inner - outer, 'd7bd8a')
            if abs(a) in [0, 7, 13]:
                rect(x, outer, 1, inner - outer, 'b68f6f')
            rect(x, inner, 1, 1, '5b5662')
            if a > -17:
                reveal = 141 - round(max(0, 15 ** 2 - (a - 4) ** 2) ** 0.5) if abs(a - 4) <= 15 else 142
                rect(x, inner, 1, reveal - inner, '3d4451')
        rect(center + 16, 139, 7, 10, '605867')
        rect(center + 15, 143, 9, 8, '4d4a54')
        rect(center + 16, 139, 3, 6, 'b19b7c')
        rect(center + 15, 143, 8, 1, 'c6a67d')
        rect(center + 14, 149, 11, 2, '253e4f')
        rect(center + 16, 129, 3, 1, 'c0a07a')
        rect(center + 19, 134, 3, 1, '554e56')
    rect(0, 121, 240, 2, '615768')
    rect(0, 118, 240, 3, 'b6a887')
    rect(0, 117, 240, 2, '243543')
    rect(0, 120, 240, 1, 'f6c481')
    for x in range(5, 240, 5):
        rect(x, 118, 1, 2, '84634f')
    for x in (38, 117, 195):
        rect(x, 86, 2, 32, '243d53')
        rect(x - 6, 89, 13, 2, '2c4856')
        rect(x - 3, 88, 1, 2, 'edd287')
        line([(x, 95), (x + 6, 90)], '163a4c')
    for start, end in [(-20, 38), (38, 117), (117, 195), (195, 253)]:
        p.cable(start, 91, end, 91, 1, '446371')
        p.cable(start, 89, end, 89, 1, '3b6072')
    line([(80, 99), (85, 96), (79, 93), (87, 93), (92, 96), (86, 99)], '233949')

    # Four scarlet cars, brass lining, cab reflections and an amber headlamp.
    for x in (14, 54, 94, 134):
        rect(x, 102, 41, 13, '182e3b')
        rect(x + 3, 114, 29, 3, '192d39')
        rect(x, 101, 39, 13, 'b2352d')
        rect(x + 1, 100, 36, 1, 'f4c98e')
        rect(x + 5, 99, 13, 1, '415b65')
        rect(x + 25, 99, 7, 1, '49616b')
        rect(x + 1, 101, 37, 10, 'eb5233')
        rect(x + 1, 102, 37, 7, 'ffe7ac')
        rect(x + 1, 109, 37, 1, 'fe8051')
        rect(x + 1, 111, 37, 1, 'fcb471')
        rect(x + 3, 102, 4, 11, 'ac372e')
        rect(x + 3, 103, 4, 5, '152c40')
        rect(x + 4, 104, 3, 3, '306271')
        for j in range(4):
            xx = x + 9 + j * 6
            rect(xx, 103, 5, 5, '172f47')
            rect(xx + 1, 104, 4, 3, '406b79')
            rect(xx + 1, 104, 1, 2, '83cec0')
            rect(xx + 1, 107, 4, 1, '234957')
            if r.random() < 0.4:
                rect(xx + 3, 106, 2, 2, 'ffc574')
        rect(x + 34, 102, 3, 11, 'bd352a')
        rect(x + 34, 103, 3, 5, '193b4c')
        rect(x + 35, 104, 2, 3, '396278')
        for wheel in (6, 29):
            rect(x + wheel, 115, 4, 2, '112330')
            rect(x + wheel + 1, 115, 2, 1, '57616a')
    poly([(169, 100), (174, 100), (179, 104), (180, 113), (177, 115), (168, 115)], '8d2a30')
    poly([(169, 101), (174, 101), (178, 104), (179, 112), (170, 112)], 'ed482d')
    poly([(169, 103), (176, 103), (178, 108), (169, 108)], '172c42')
    rect(170, 104, 6, 3, '78b5b6')
    rect(173, 104, 1, 4, '183740')
    rect(170, 109, 9, 1, 'ffc971')
    rect(175, 110, 4, 2, 'ffffcb')
    rect(176, 112, 4, 1, 'fa7f39')
    rect(176, 114, 5, 2, '1e3442')
    p.glow(178, 111, 12, 6, 'ffc864', 0.4)

    # Foreground meadow, rocks, wildflowers and close pines.
    poly([(0, 106), (45, 121), (74, 139), (89, 150), (82, 152), (110, 160), (0, 160)], '1d5147')
    poly([(240, 114), (218, 120), (175, 134), (158, 145), (132, 155), (129, 160), (240, 160)], '5c9144')
    for x, y, h in [
        (2, 120, 75), (25, 126, 53), (14, 134, 53), (37, 134, 40), (31, 142, 34), (201, 134, 48),
        (212, 133, 65), (227, 129, 79), (236, 136, 46), (193, 138, 37), (181, 136, 24),
    ]:
        pine(p, x, y, h, '103941', '1f5b51')
    for x in range(240):
        y = int(164 - max(0, abs(x - 113) - 17) * 0.36) + r.randint(-2, 2)
        rect(x, y, 1, 160 - y, '2a673f')
        rect(x, y, 1, 3, '87b53d')
        rect(x, y + 3, 1, 4, '5f9948')
        if y < 159 and r.random() < 0.8:
            c = r.choice(['ffcc57', 'fff4ac', 'dc8e30', 'f4834d', '8bbc43', 'bec749'])
            rect(x, y - r.randint(-3, 2), r.choice([1, 1, 2]), 1, c)
    for _ in range(290):
        x, y = (r.randrange(240), r.randint(128, 159))
        if y > 166 - max(0, abs(x - 113) - 17) * 0.36:
            rect(
                x, y, r.randint(1, 4), r.randint(1, 2),
                r.choice(['328246', '225341', '649941', '4e9c50', '396c47']),
            )
    for x, y, h in [(0, 156, 59), (14, 156, 37), (228, 160, 42), (239, 160, 68), (43, 162, 24)]:
        pine(p, x, y, h, '092c39', '154739')
    p.save('alpine')


if __name__ == '__main__':
    render()

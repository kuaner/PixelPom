"""A quiet library café in the rain, with a steaming latte and a croissant."""

from canvas import Canvas


def ivy(p, x, y, length, side):
    r = p.random
    sx, sy = x, y
    for i in range(length):
        nx, ny = x + r.randint(-4, 4), sy + r.randint(3, 7)
        p.line([(sx, sy), (nx, ny)], '112838')
        d = side if i % 2 else -side
        w, h = r.randint(4, 9), r.randint(6, 12)
        a, b, c = r.choice([
            ('0c2430', '105248', '378163'), ('0b2131', '166258', '57a665'),
            ('101d30', '114043', '31694c'), ('0b2731', '18493e', '4b9159'),
        ])
        p.poly([(nx, ny), (nx + d*3, ny-1), (nx + d*w, ny+1),
                (nx + d*w, ny+h), (nx + d*2, ny+h-3), (nx, ny+2)], a)
        p.poly([(nx, ny), (nx + d*3, ny), (nx + d*w, ny+2), (nx + d*w, ny+h)], b)
        p.line([(nx+d*2, ny), (nx+d*4, ny), (nx+d*w, ny+2)], c)
        sx, sy = nx, ny


def book(p, x, y, w, h, edge, cover, ribbon=False):
    p.rect(x-1, y-1, w+1, h+3, '231629')
    p.rect(x-2, y+1, w+1, h, '231629')
    p.rect(x, y, w, h+1, cover)
    p.rect(x+1, y, w-1, 1, edge)
    p.rect(x+5, y+2, w-6, h-3, 'b86e4b')
    p.rect(x+9, y+2, w-10, h-4, 'ffd18a')
    p.rect(x+3, y+2, 1, h-3, edge)
    for _ in range(7):
        n = p.random.randint(4, 15)
        xx = x+w-n-1 if p.random.random() > .5 else x+6
        p.rect(xx, y+p.random.randint(2, h-2), n, 1, 'd79458')
    if ribbon:
        x, y = x+w-18, y+h//2
        p.poly([(x, y), (x+6, y), (x+4, y+12), (x+2, y+10), (x-1, y+12)], 'b41d35')
        p.line([(x, y), (x+5, y), (x+5, y+4)], 'fc4e39')


def mug(p):
    # Cast shadow and upturned saucer.
    for x, y, w, h, c in [
        (118, 137, 43, 6, '4c1f29'), (126, 134, 36, 8, '30172a'),
        (125, 133, 36, 7, '9b4b48'), (126, 132, 36, 7, 'eda25e'),
        (126, 131, 36, 7, 'ffe1a0'), (125, 132, 33, 5, 'bd6341'),
        (128, 131, 31, 4, 'f0b371'), (121, 131, 27, 4, '673238'),
    ]:
        p.oval(x, y, w, h, c)
    # A thick ceramic handle, followed by the shaded cup.
    p.oval(149, 113, 11, 10, '3d2028')
    p.oval(149, 113, 10, 9, 'ffcf79')
    p.oval(149, 112, 9, 8, 'fff5c3')
    p.oval(149, 114, 7, 7, 'c47648')
    p.oval(149, 113, 5, 5, '854031')
    p.rect(103, 102, 44, 14, '371a28')
    p.oval(125, 114, 21, 18, '3d1f2e')
    p.oval(125, 129, 13, 3, '884239')
    p.oval(125, 113, 21, 17, 'a65a4f')
    p.rect(104, 101, 43, 12, 'a65a4f')
    p.oval(127, 111, 19, 18, 'ef9b58')
    p.rect(108, 102, 39, 11, 'ef9b58')
    p.oval(129, 111, 17, 16, 'ffce79')
    p.rect(112, 102, 35, 10, 'ffce79')
    p.oval(131, 110, 15, 15, 'fff2b6')
    p.rect(116, 102, 31, 10, 'fff2b6')
    p.rect(143, 107, 2, 8, 'fffbe3')
    p.oval(125, 102, 22, 6, 'ffdd8b')
    p.oval(125, 101, 22, 6, 'fffadc')
    p.oval(125, 101, 19, 4, '8c4336')
    p.oval(125, 102, 18, 3, '512129')
    p.oval(128, 102, 14, 2, 'bd6335')
    p.oval(126, 102, 6, 1, 'ffcc77')
    p.rect(133, 100, 5, 1, 'eda25b')
    p.sprite(122, 111, [
        '.aa...aa.', 'aaaa.aaaa', 'aabaaaaaa', 'aaaaaaaaa',
        '.aaaaaaa.', '..aaaaa..', '...aaa...', '....a....',
    ], {'a': 'da432d', 'b': 'ff9e4c'})
    # Wisps of steam dissolve into the blue of the window.
    for x, y, c in [(117, 93, 'b7cbac'), (127, 89, 'd7d9af'), (136, 94, 'b6c9b3')]:
        p.line([(x,y), (x+1,y-3), (x-2,y-7), (x-2,y-10), (x+1,y-14)], c)
        p.rect(x-1, y-8, 1, 3, c)
        p.rect(x+2, y-17, 1, 2, '84b4ac')


def render():
    p = Canvas(127)
    r, rect, line, poly, oval = p.random, p.rect, p.line, p.poly, p.oval
    p.gradient((0, '0d1d34'), (40, '113b56'), (79, '3b8895'),
               (105, '70b5b3'), (160, '264058'))
    # Distant windows behind the rain.
    for j, (color, lit) in enumerate([('35758a', '88adac'), ('24536f', '74aab0'),
                                       ('183851', '51869a')]):
        x = 0
        while x < 240:
            w = r.randint(9, 24)
            y = r.randint(61, 80) + j*10 - max(0, 64-min(x, 240-x))//3
            rect(x, y, w, 124-y, color)
            rect(x+2, y-4, w//2, 5, color)
            if r.random() < .3:
                rect(x+3, y-12, 1, 9, color)
            for xx in range(x+2, x+w-2, 4):
                for yy in range(y+2, 103, 5):
                    c = r.choice([lit, lit, 'edac68', 'ffe198'])
                    if r.random() < .45 and (yy > 70 or xx < 36 or xx > 201):
                        rect(xx, yy, 2, 2, c)
            x += w+r.randint(1, 5)
    for _ in range(26):
        x, y = r.randint(17, 229), r.randint(76, 102)
        c = r.choice(['ff9443', 'ffbc61', 'efa567', '4cb9be'])
        p.glow(x, y, 12, 12, c, .56)
        p.disk(x, y, r.randint(1, 2), c)
        rect(x-1, y-1, 2, 1, 'ffe8a0')
    for _ in range(290):
        x, y = r.randrange(240), r.randrange(100)
        h = r.randint(2, 14)
        c = r.choice(['236082', '255375', '317794']) if y < 64 else '5b959d'
        if 42 < x < 198 and 12 < y < 64:
            if r.random() < .67:
                continue
            c = '1e4764'
        line([(x, y), (x-h//3, y+h)], c)
        if r.random() < .22:
            rect(x-h//3, y+h, 1, 1, '75bfc5')
    # Sill, dark wood window frame and overhanging foliage.
    for x, w, c in [(0, 26, '1b192c'), (4, 9, '322232'), (19, 4, '5c3230'),
                    (25, 2, '825342'), (28, 1, '242033'), (221, 19, '221529'),
                    (222, 3, '8c472a'), (226, 6, '62292a'), (236, 2, '70332a')]:
        rect(x, 0, w, 110, c)
    for y, h, c in [(103, 2, '744234'), (105, 6, '31192b'), (110, 1, 'c06032')]:
        rect(0, y, 240, h, c)
    for x, y, size, d in [(4,-7,18,1), (15,-7,15,-1), (24,-6,16,1),
                           (33,-5,10,-1), (44,-6,6,-1), (62,-9,3,-1),
                           (183,-8,3,1), (221,-6,6,-1), (234,-8,18,-1)]:
        ivy(p, x, y, size, d)
    # Warm copper shade with a luminous exposed bulb.
    p.glow(211, 62, 63, 74, 'ff9b38', .64)
    rect(209, 0, 2, 46, '1a1326')
    rect(211, 0, 1, 41, '735039')
    rect(206, 37, 9, 11, '411e29')
    rect(208, 36, 6, 12, '893c22')
    rect(209, 39, 2, 6, 'cd612c')
    p.disk(210, 60, 8, 'ffa037')
    p.disk(210, 60, 7, 'ffffb0')
    p.disk(210, 60, 5, 'fffee0')
    poly([(189,59), (200,48), (206,44), (214,44), (220,48), (231,59)], '3e1721')
    poly([(192,58), (201,49), (206,45), (211,45), (204,58)], 'af4121')
    poly([(195,58), (204,48), (209,46), (202,58)], 'f0732d')
    poly([(214,46), (220,50), (228,58), (223,58)], '822621')
    rect(188, 58, 45, 3, '763122')
    rect(188, 60, 45, 1, 'f79b35')
    rect(191, 61, 39, 1, 'ffe077')
    p.glow(210, 64, 26, 27, 'fff171', .3)
    # Tabletop in long bands of reflected lamplight.
    p.gradient((111, '672c25'), (120, 'b4532a'), (142, '8a3b25'), (160, '361b26'))
    for y in [116, 125, 140, 152]:
        rect(0, y, 240, 1, '62212a')
        rect(0, y+1, 240, 1, 'bb5732')
    for _ in range(142):
        x, y = r.randrange(240), r.randrange(112, 160)
        rect(x, y, r.randrange(3, 34), 1, r.choice(['ad4523', 'bd5a26', '6c2626', '7d3128']))
    p.glow(185, 122, 110, 42, 'ffab36', .66)
    for _ in range(40):
        x, y = r.randrange(151, 215), r.randrange(112, 143)
        rect(x, y, r.randint(2, 15), 1, r.choice(['ffaa35', 'f6902a', 'ffc151']))
    # A stack of old books and a little brass clasp.
    oval(37, 131, 56, 6, '3a1725')
    book(p, 14, 118, 71, 11, 'ad5232', '69202b')
    book(p, 7, 108, 72, 8, '355d65', '173a46')
    book(p, 20, 96, 67, 10, '507563', '1b4f4a', True)
    book(p, 12, 87, 63, 7, 'dd6829', '9e2829')
    rect(28, 89, 6, 5, '923424')
    rect(29, 89, 4, 4, 'ffaa4d')
    mug(p)
    # A buttery croissant on a little side plate.
    for x, y, w, h, c in [(199,138,30,6,'5b2226'), (202,135,28,6,'8f412f'),
                          (202,134,27,6,'ffd377'), (202,134,23,4,'b95a32')]:
        oval(x, y, w, h, c)
    for x, y, w, h in [(185,131,4,3), (219,131,4,3), (189,128,5,5),
                        (215,128,5,5), (195,125,6,6), (209,125,6,6), (202,123,6,8)]:
        oval(x, y, w, h, '782b24')
        oval(x, y-1, w-1, h-1, 'dc621d')
        oval(x-1, y-2, w-2, h-2, 'ffac25')
        rect(x-2, y-h+1, 3, 1, 'ffe97e')
    for _ in range(11):
        rect(r.randint(193, 210), r.randint(132, 136), r.randint(1, 2), 1, '743122')
    p.save('cafe')


if __name__ == '__main__':
    render()

# Tieu de sanh cho kieu fantasy: chu CARO + thanh kiem dam xuyen + rong do nam tren "RO".
# Pixel art W x H diem anh; trong console moi o = 2 diem anh (tren/duoi) bang ky tu nua o.
#   python tools/lobby_art.py            -> lobby_art.png (xem truoc, mau Campbell)
#   python tools/lobby_art.py --c        -> in mang C de dan vao view.c (LOBBY_ART)
import sys

W, H = 88, 26
PAL = {'.': -1, 'k': 0, 'B': 1, 'G': 2, 'C': 3, 'R': 4, 'M': 5, 'Y': 6, 'W': 7,
       'K': 8, 'b': 9, 'g': 10, 'c': 11, 'r': 12, 'm': 13, 'y': 14, 'w': 15}
CAMPBELL = [(12, 12, 12), (0, 55, 218), (19, 161, 14), (58, 150, 221), (197, 15, 31), (136, 23, 152),
            (193, 156, 0), (204, 204, 204), (118, 118, 118), (59, 120, 255), (22, 198, 12),
            (97, 214, 214), (231, 72, 86), (180, 0, 158), (249, 241, 165), (242, 242, 242)]

g = [['.'] * W for _ in range(H)]


def put(x, y, c):
    if 0 <= x < W and 0 <= y < H:
        g[y][x] = c


def hline(x0, x1, y, c):
    for x in range(x0, x1 + 1):
        put(x, y, c)


def poly(pts, c):
    """To kin da giac (luat chan-le) theo tam diem anh."""
    ys = [p[1] for p in pts]
    for y in range(max(0, int(min(ys))), min(H, int(max(ys)) + 1)):
        yc = y + 0.5
        xs = []
        n = len(pts)
        for i in range(n):
            (x1, y1), (x2, y2) = pts[i], pts[(i + 1) % n]
            if (y1 <= yc < y2) or (y2 <= yc < y1):
                xs.append(x1 + (yc - y1) * (x2 - x1) / (y2 - y1))
        xs.sort()
        for i in range(0, len(xs) - 1, 2):
            for x in range(int(round(xs[i])), int(round(xs[i + 1]))):
                put(x, y, c)


# ---------------- chu CARO (16 x 15 moi chu, net day 3-4 diem) ----------------
LETTERS = {
    'C': [".....#######....",
          "...###########..",
          "..####.....####.",
          ".####.......##..",
          "####............",
          "####............",
          "####............",
          "####............",
          "####............",
          "####............",
          ".####.......##..",
          "..####.....####.",
          "...###########..",
          ".....#######....",
          "................"],
    'A': [".......##.......",
          "......####......",
          "......####......",
          ".....######.....",
          ".....###.##.....",
          "....###..###....",
          "....###..###....",
          "...###....###...",
          "...##########...",
          "..############..",
          "..###......###..",
          ".###........###.",
          ".###........###.",
          "####........####",
          "................"],
    'R': ["###########.....",
          "############....",
          ".###......####..",
          ".###.......###..",
          ".###.......###..",
          ".###......####..",
          ".############...",
          ".##########.....",
          ".###...####.....",
          ".###....####....",
          ".###.....####...",
          ".###......####..",
          ".###.......####.",
          "#####.......####",
          "................"],
    'O': [".....######.....",
          "...##########...",
          "..####....####..",
          ".####......####.",
          "####........####",
          "####........####",
          "####........####",
          "####........####",
          "####........####",
          "####........####",
          ".####......####.",
          "..####....####..",
          "...##########...",
          ".....######.....",
          "................"],
}
LW_, LX0, LY0, LGAP = 16, 12, 10, 3     # chu rong 16, bat dau x = 12, y = 10, cach nhau 3
letter_mask = [[False] * W for _ in range(H)]
for i, ch in enumerate("CARO"):
    for r, row in enumerate(LETTERS[ch]):
        for c, v in enumerate(row):
            if v == '#':
                letter_mask[LY0 + r][LX0 + i * (LW_ + LGAP) + c] = True
# than chu: vang kim - nua tren sang, nua duoi dam; vien duoi/phai mau dong (noi khoi)
for y in range(H):
    for x in range(W):
        if letter_mask[y][x]:
            rel = y - LY0
            put(x, y, 'y' if rel <= 6 else 'Y')
for y in range(H):
    for x in range(W):
        if letter_mask[y][x] and y + 1 < H and not letter_mask[y + 1][x]:
            put(x, y + 1, 'R')                 # bong do sam ngay duoi net chu
        if letter_mask[y][x] and y == LY0 and True:
            put(x, y, 'w')                     # mep tren sang

# ---------------- thanh kiem dam xuyen ngang qua chu ----------------
BY = 17                                # tam luoi kiem
hline(13, 84, BY - 1, 'W')             # canh tren (xam bac)
hline(13, 84, BY, 'w')                 # giua (trang sang)
hline(13, 84, BY + 1, 'K')             # canh duoi (toi)
put(85, BY - 1, 'W'); put(85, BY, 'w'); put(86, BY, 'w'); put(85, BY + 1, 'K'); put(87, BY, 'W')   # mui kiem
for x in range(15, 40, 8):             # ranh mau xanh tren luoi
    put(x, BY, 'c'); put(x + 1, BY, 'c')
for y in range(BY - 5, BY + 6):        # chan kiem vang
    put(10, y, 'Y'); put(11, y, 'y')
for (x, y) in ((9, BY - 5), (12, BY - 5), (9, BY + 5), (12, BY + 5), (12, BY - 4), (12, BY + 4)):
    put(x, y, 'y')
put(10, BY, 'r'); put(11, BY, 'r')     # ngoc do
for x in range(4, 10):                 # chuoi boc da quan day vang
    for y in range(BY - 1, BY + 2):
        put(x, y, 'Y' if x % 2 == 0 else 'R')
poly([(0, BY - 2), (3, BY - 3), (4, BY), (3, BY + 3), (0, BY + 2)], 'Y')    # num kiem
put(1, BY, 'c'); put(2, BY, 'c'); put(2, BY - 1, 'c')

# ---------------- rong do nam tren dau chu "RO" (R: x 50-65, O: x 69-84) ----------------
RED, DARK, BELLY, BONE = 'r', 'R', 'y', 'W'
# Toan bo con rong nam trong khoang x 50..88 (dung bang chu "RO"), dau o tren chu R, duoi o canh chu O.
# canh xep tren lung (sau than)
poly([(66, 6), (68, 1), (71, 3), (74, 0), (77, 3), (80, 1), (82, 6)], DARK)
for (x0, y0, x1, y1) in ((68, 6, 68, 1), (72, 6, 74, 0), (77, 6, 80, 1)):
    steps = max(abs(x1 - x0), abs(y1 - y0))
    for t in range(steps + 1):
        put(round(x0 + (x1 - x0) * t / steps), round(y0 + (y1 - y0) * t / steps), RED)
# than nam ngang tren dau chu R-O, bung vang, chan bam xuong mep tren chu
poly([(59, 9), (62, 6), (70, 5), (80, 5), (85, 8), (85, 10), (59, 10)], RED)
hline(61, 83, 8, BELLY)
hline(60, 84, 9, DARK)
for x in range(63, 83, 5):             # vay lung
    put(x, 5, DARK)
for cx in (61, 66, 76, 81):            # chan + vuot
    put(cx, 10, DARK); put(cx + 1, 10, DARK)
    put(cx - 1, 10, BONE); put(cx + 2, 10, BONE)
# co va dau rong (tren chu R), nhin sang trai ve phia chuoi kiem
poly([(59, 9), (57, 5), (60, 3), (63, 6), (63, 9)], RED)
poly([(50, 5), (54, 2), (59, 2), (61, 4), (60, 6), (55, 7), (50, 7)], RED)
hline(51, 57, 6, DARK)                 # ham duoi
hline(50, 53, 5, 'k')                  # mieng ha
put(50, 6, BONE)                       # rang nanh
put(57, 3, 'y'); put(58, 3, 'k')       # mat vang, con nguoi den
put(52, 3, DARK)                       # lo mui
poly([(58, 2), (61, 0), (61, 2)], BONE)   # sung
poly([(55, 2), (57, 0), (57, 2)], BONE)
# lua nho phun ra (vao khoang trong giua chu A va R)
put(48, 5, 'y'); put(49, 5, 'y'); put(47, 4, 'r'); put(46, 5, 'y'); put(47, 6, 'r'); put(45, 5, 'r')
# duoi cong xuong canh phai chu O (dung truoc mui kiem)
for (x, y) in ((84, 7), (85, 8), (86, 9), (86, 10), (87, 11), (87, 12)):
    put(x, y, RED)
poly([(85, 12), (88, 12), (87, 15)], DARK)    # mui duoi


def preview(path):
    from PIL import Image, ImageDraw
    S = 10
    img = Image.new('RGB', (W * S, H * S), CAMPBELL[0])
    d = ImageDraw.Draw(img)
    for y in range(H):
        for x in range(W):
            c = PAL[g[y][x]]
            if c >= 0:
                d.rectangle([x * S, y * S, x * S + S - 1, y * S + S - 1], fill=CAMPBELL[c])
    img.save(path)


if __name__ == '__main__':
    if '--c' in sys.argv:
        print('/* Tao boi tools/lobby_art.py - sua hinh trong script roi chay lai "python tools/lobby_art.py --c". */')
        print('static const char *const LOBBY_ART[LOBBY_ART_H] = {')
        for y in range(H):
            print('    "%s",' % ''.join(g[y]))
        print('};')
    else:
        preview(sys.argv[1] if len(sys.argv) > 1 else 'lobby_art.png')
        print('ok')

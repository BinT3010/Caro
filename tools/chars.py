# Chan dung pixel art 20 x 24 diem anh (= 20 o x 12 dong console, ky tu nua o).
# Chay: python chars.py  -> preview.png (mau Campbell cua Windows console) + portraits.inc (C)
import sys
from PIL import Image, ImageDraw

W, H = 20, 24
# chu cai -> so mau console (0..15)
PAL = {'.': -1, 'k': 0, 'B': 1, 'G': 2, 'C': 3, 'R': 4, 'M': 5, 'Y': 6, 'W': 7,
       'K': 8, 'b': 9, 'g': 10, 'c': 11, 'r': 12, 'm': 13, 'y': 14, 'w': 15}
CAMPBELL = [(12, 12, 12), (0, 55, 218), (19, 161, 14), (58, 150, 221), (197, 15, 31), (136, 23, 152),
            (193, 156, 0), (204, 204, 204), (118, 118, 118), (59, 120, 255), (22, 198, 12),
            (97, 214, 214), (231, 72, 86), (180, 0, 158), (249, 241, 165), (242, 242, 242)]
DIM = {c: (7 if c in (3, 7, 9, 10, 11, 12, 13, 14, 15) else 0) for c in range(16)}   # kieu tranh chi

SKIN = 'y'


def new():
    return [['.'] * W for _ in range(H)]


def f(g, y, x0, x1, c):
    for x in range(x0, x1 + 1):
        if 0 <= x < W and 0 <= y < H:
            g[y][x] = c


def p(g, x, y, c):
    if 0 <= x < W and 0 <= y < H:
        g[y][x] = c


def mirror(g, y, x, c):       # dat 2 diem doi xung qua truc giua (9.5)
    p(g, x, y, c)
    p(g, W - 1 - x, y, c)


# ---------- mat + co ----------
def face(g, wide=False):
    a = 4 if wide else 5
    for y in range(5, 12):
        f(g, y, a, W - 1 - a, SKIN)
    f(g, 12, a + 1, W - 2 - a, SKIN)
    f(g, 13, a + 2, W - 3 - a, SKIN)
    f(g, 14, 8, 11, SKIN)
    mirror(g, 8, a - 1, SKIN)                  # tai
    mirror(g, 9, a - 1, SKIN)
    f(g, 15, 8, 11, SKIN)
    f(g, 16, 8, 11, SKIN)


def eyes(g, kind='normal'):
    if kind == 'normal':
        for x in (6, 12):
            f(g, 8, x, x + 1, 'k'); f(g, 9, x, x + 1, 'k')
            p(g, x + 1, 8, 'w')                # dom sang
    elif kind == 'small':
        for x in (7, 12):
            f(g, 9, x, x, 'k'); f(g, 8, x, x, 'k')
    elif kind == 'closed':                     # mat nham hien tu
        f(g, 9, 6, 7, 'k'); f(g, 9, 12, 13, 'k')
    elif kind == 'happy':                      # ^ ^
        for x in (6, 12):
            p(g, x, 9, 'k'); p(g, x + 1, 8, 'k'); p(g, x + 2, 9, 'k')
    elif kind == 'angry':
        for x in (6, 12):
            f(g, 9, x, x + 1, 'k'); p(g, x + (1 if x == 6 else 0), 8, 'k')
        p(g, 5, 7, 'K'); p(g, 6, 7, 'K'); p(g, 7, 8, 'K')     # long may chau xuong
        p(g, 14, 7, 'K'); p(g, 13, 7, 'K'); p(g, 12, 8, 'K')
    elif kind == 'cold':                       # mat hep, lanh lung
        f(g, 9, 6, 7, 'k'); f(g, 9, 12, 13, 'k'); p(g, 7, 8, 'K'); p(g, 12, 8, 'K')


def glasses(g, frame='K'):
    for x0 in (5, 11):
        f(g, 7, x0, x0 + 3, frame); f(g, 10, x0, x0 + 3, frame)
        p(g, x0, 8, frame); p(g, x0, 9, frame); p(g, x0 + 3, 8, frame); p(g, x0 + 3, 9, frame)
        f(g, 8, x0 + 1, x0 + 2, 'w'); f(g, 9, x0 + 1, x0 + 2, 'w')
        p(g, x0 + 1, 9, 'k'); p(g, x0 + 2, 9, 'k')
    f(g, 8, 9, 10, frame)


def brows(g, c, y=7):
    f(g, y, 6, 7, c); f(g, y, 12, 13, c)


def blush(g):
    p(g, 5, 11, 'r'); p(g, 14, 11, 'r')


def mouth(g, kind='smile'):
    if kind == 'smile':
        p(g, 8, 12, 'R'); p(g, 11, 12, 'R'); f(g, 13, 9, 10, 'R')
    elif kind == 'grin':
        f(g, 12, 8, 11, 'R'); f(g, 13, 8, 11, 'w'); p(g, 8, 13, 'R'); p(g, 11, 13, 'R')
        f(g, 14, 9, 10, 'R')
    elif kind == 'flat':
        f(g, 12, 8, 11, 'R')
    elif kind == 'small':
        f(g, 12, 9, 10, 'R')
    elif kind == 'smirk':
        f(g, 12, 9, 10, 'R'); p(g, 11, 11, 'R')
    elif kind == 'shout':
        f(g, 12, 8, 11, 'R'); f(g, 13, 8, 11, 'R'); p(g, 9, 13, 'r'); p(g, 10, 13, 'r')


# ---------- ao ----------
def body(g, main, shade, skin_v=True):
    f(g, 17, 4, 15, main)
    f(g, 18, 2, 17, main)
    f(g, 19, 1, 18, main)
    for y in range(20, 24):
        f(g, y, 0, 19, main)
    for y in range(18, 24):                    # nep ao 2 ben
        p(g, 2 if y == 18 else 1, y, shade); p(g, 17 if y == 18 else 18, y, shade)
    p(g, 5, 21, shade); p(g, 14, 21, shade); p(g, 5, 22, shade); p(g, 14, 22, shade); p(g, 5, 23, shade); p(g, 14, 23, shade)
    if skin_v:                                 # co ao chu V
        f(g, 17, 8, 11, SKIN); f(g, 18, 9, 10, SKIN)


def school(g, tie):
    body(g, 'w', 'W')
    mirror(g, 17, 7, 'W'); mirror(g, 18, 8, 'W')          # co ao
    f(g, 19, 9, 10, tie); f(g, 20, 9, 10, tie); f(g, 21, 9, 10, tie); f(g, 22, 9, 10, tie); f(g, 23, 9, 10, tie)
    p(g, 15, 21, 'K'); f(g, 20, 14, 16, 'W')              # tui ao


# ---------- nhan vat ----------
C = {}


def you():
    g = new(); face(g); eyes(g); brows(g, 'k'); mouth(g, 'smile')
    for x, top in ((5, 2), (7, 0), (9, 1), (11, 0), (13, 1), (15, 3)):   # toc dung
        for y in range(top, 4):
            f(g, y, x - 1 if y > top else x, x + 1 if y > top else x, 'K')
    for y in (4, 5):
        f(g, y, 4, 15, 'K')
    f(g, 6, 4, 5, 'K'); f(g, 6, 14, 15, 'K'); p(g, 8, 6, 'K'); p(g, 11, 6, 'K'); p(g, 4, 7, 'K'); p(g, 15, 7, 'K')
    p(g, 8, 3, 'W'); p(g, 12, 2, 'W')                    # anh sang tren toc
    school(g, 'b')
    return g


def tuan():
    g = new(); face(g); eyes(g, 'happy'); mouth(g, 'grin'); blush(g)
    f(g, 2, 6, 13, 'Y'); f(g, 3, 4, 15, 'Y'); f(g, 4, 4, 15, 'Y'); f(g, 5, 4, 15, 'Y')
    for x in (5, 8, 11, 14):                             # toc bu xu
        p(g, x, 1, 'Y'); p(g, x, 6, 'Y')
    p(g, 4, 6, 'Y'); p(g, 15, 6, 'Y'); p(g, 7, 3, 'y'); p(g, 12, 4, 'y')
    school(g, 'r')
    return g


def hai():
    g = new(); face(g); eyes(g, 'cold'); brows(g, 'K', 7); mouth(g, 'smirk')
    f(g, 1, 6, 13, 'b'); f(g, 2, 5, 14, 'b'); f(g, 3, 4, 15, 'b'); f(g, 4, 4, 15, 'B')   # mu doi nguoc
    f(g, 3, 0, 3, 'B'); f(g, 4, 1, 3, 'B'); p(g, 9, 2, 'w')
    f(g, 5, 4, 15, 'K'); f(g, 6, 4, 12, 'K'); f(g, 7, 4, 9, 'K')      # mai lech
    p(g, 4, 8, 'K'); p(g, 15, 6, 'K'); p(g, 15, 7, 'K')
    school(g, 'B')
    return g


def lan():
    g = new()
    for y in range(4, 19):                               # toc dai xoa vai
        f(g, y, 3, 16, 'K')
    f(g, 1, 7, 12, 'K'); f(g, 2, 5, 14, 'K'); f(g, 3, 4, 15, 'K')
    face(g); f(g, 5, 5, 14, 'K'); f(g, 6, 5, 14, 'K')    # mai bang
    for y in (8, 9):
        p(g, 4, y, 'K'); p(g, 15, y, 'K')                # toc che tai
    glasses(g, 'r'); mouth(g, 'flat')
    p(g, 6, 2, 'W'); p(g, 7, 3, 'W')
    school(g, 'r')
    for y in range(17, 20):                              # toc tren vai
        f(g, y, 2, 3, 'K'); f(g, y, 16, 17, 'K')
    f(g, 20, 3, 6, 'r'); f(g, 21, 3, 6, 'r')             # bang lop truong
    p(g, 4, 20, 'y')
    return g


def khoa():
    g = new(); face(g); glasses(g, 'W'); mouth(g, 'small')
    f(g, 1, 6, 13, 'K'); f(g, 2, 5, 15, 'K'); f(g, 3, 4, 15, 'K'); f(g, 4, 4, 15, 'K')
    f(g, 5, 4, 7, 'K'); f(g, 5, 9, 15, 'K'); f(g, 6, 4, 4, 'K'); f(g, 6, 15, 15, 'K')
    f(g, 6, 10, 15, 'K'); p(g, 8, 1, 'k'); p(g, 8, 2, 'k'); p(g, 8, 3, 'k'); p(g, 8, 4, 'k')   # ngoi re
    body(g, 'b', 'B'); mirror(g, 17, 7, 'w'); mirror(g, 18, 8, 'w')
    f(g, 19, 13, 15, 'B'); p(g, 14, 18, 'y'); p(g, 14, 19, 'y')            # tui ao + but
    return g


def ducanh():
    g = new(); face(g); eyes(g); brows(g, 'k'); mouth(g, 'smile')
    f(g, 1, 6, 13, 'K'); f(g, 2, 4, 15, 'K'); f(g, 3, 4, 15, 'K')
    f(g, 4, 4, 15, 'r'); f(g, 5, 4, 15, 'r'); p(g, 16, 5, 'r'); p(g, 17, 6, 'r'); p(g, 17, 7, 'r')  # bang do
    f(g, 6, 4, 5, 'K'); f(g, 6, 14, 15, 'K'); p(g, 4, 7, 'K'); p(g, 15, 7, 'K')
    p(g, 7, 1, 'K'); p(g, 10, 0, 'K'); p(g, 12, 1, 'K')
    body(g, 'r', 'R', skin_v=False)
    f(g, 17, 8, 11, 'w'); f(g, 18, 8, 11, 'w')
    for y in range(19, 24):
        p(g, 9, y, 'w'); p(g, 10, y, 'W')                # khoa keo ao khoac
    f(g, 20, 13, 15, 'w'); f(g, 21, 13, 13, 'w'); f(g, 22, 13, 15, 'w')    # chu "C"
    return g


def ongtu():
    g = new(); face(g); eyes(g, 'closed')
    f(g, 0, 9, 10, 'Y'); f(g, 1, 8, 11, 'Y'); f(g, 2, 7, 12, 'y'); f(g, 3, 5, 14, 'Y')
    f(g, 4, 3, 16, 'y'); f(g, 5, 1, 18, 'Y')              # non la
    p(g, 9, 2, 'Y'); p(g, 8, 4, 'Y'); p(g, 11, 4, 'Y')
    f(g, 6, 5, 6, 'w'); f(g, 6, 13, 14, 'w')              # toc bac 2 ben
    f(g, 7, 5, 8, 'w'); f(g, 7, 11, 14, 'w')              # long may bac
    p(g, 4, 8, 'w'); p(g, 15, 8, 'w')
    f(g, 11, 7, 12, 'w'); f(g, 12, 6, 13, 'w'); f(g, 13, 7, 12, 'w')        # rau bac
    f(g, 14, 8, 11, 'w'); f(g, 15, 8, 11, 'w'); f(g, 16, 9, 10, 'w'); f(g, 17, 9, 10, 'W')
    f(g, 11, 8, 11, 'W'); p(g, 9, 12, 'R'); p(g, 10, 12, 'R')               # ria + mieng
    body(g, 'C', 'B', skin_v=False)
    for y in range(18, 24):
        p(g, 9, y, 'B')
    for y in (19, 21, 23):
        p(g, 10, y, 'w')                                  # khuy ao ba ba
    return g


def mai():
    g = new()
    f(g, 0, 8, 11, 'K'); f(g, 1, 7, 12, 'K'); p(g, 9, 0, 'W')   # bui toc
    f(g, 2, 9, 10, 'm')                                   # tram cai
    f(g, 3, 5, 14, 'K'); f(g, 4, 4, 15, 'K')
    face(g)
    f(g, 5, 4, 15, 'K'); f(g, 6, 4, 8, 'K'); f(g, 6, 11, 15, 'K'); f(g, 7, 4, 5, 'K'); f(g, 7, 14, 15, 'K')
    eyes(g); mouth(g, 'smile'); blush(g)
    p(g, 4, 10, 'y'); p(g, 15, 10, 'y')                  # bong tai
    body(g, 'M', 'm', skin_v=False)
    f(g, 17, 8, 11, 'M'); f(g, 17, 9, 10, SKIN)
    for y in range(18, 24):
        p(g, 12, y, 'm')                                  # vat ao dai
    p(g, 13, 18, 'm')
    return g


def phong():
    g = new(); face(g); eyes(g, 'angry'); mouth(g, 'shout')
    for x, top in ((3, 3), (5, 0), (8, 1), (11, 0), (14, 1), (16, 3)):
        for y in range(top, 5):
            f(g, y, x - (y - top) // 2, x + (y - top) // 2, 'r')
    f(g, 4, 3, 16, 'r'); f(g, 5, 4, 15, 'r'); f(g, 6, 4, 5, 'r'); f(g, 6, 14, 15, 'r')
    p(g, 7, 6, 'r'); p(g, 12, 6, 'r'); p(g, 6, 2, 'y'); p(g, 12, 1, 'y')
    body(g, 'R', 'r', skin_v=False)
    f(g, 17, 7, 12, 'k'); f(g, 18, 8, 11, 'k'); f(g, 17, 9, 10, SKIN)      # co ao the thao
    f(g, 20, 8, 11, 'w'); f(g, 21, 10, 11, 'w'); f(g, 22, 8, 11, 'w'); f(g, 23, 8, 9, 'w')   # so 2
    return g


def long_():
    g = new(); face(g)
    p(g, 12, 9, 'k'); p(g, 13, 9, 'k'); p(g, 13, 8, 'K')   # 1 mat lanh lung
    brows(g, 'B'); mouth(g, 'flat')
    f(g, 1, 6, 14, 'B'); f(g, 2, 4, 16, 'B'); f(g, 3, 4, 16, 'B'); f(g, 4, 4, 16, 'B')
    f(g, 5, 4, 15, 'B'); p(g, 4, 6, 'B'); f(g, 6, 13, 15, 'B'); p(g, 15, 7, 'B')
    for y, (x0, x1) in zip(range(6, 12), ((5, 11), (5, 10), (4, 9), (4, 8), (4, 8), (4, 7))):
        f(g, y, x0, x1, 'B')                              # mai che 1 mat
    p(g, 7, 2, 'b'); p(g, 9, 3, 'b'); p(g, 6, 7, 'b'); p(g, 7, 9, 'b')
    body(g, 'k', 'k', skin_v=False)
    f(g, 16, 6, 13, 'b'); f(g, 17, 5, 14, 'b'); f(g, 18, 6, 13, 'B')       # khan quang co
    for y in range(19, 23):
        p(g, 6, y, 'b')
    return g


def quang():
    g = new(); face(g); eyes(g, 'small'); brows(g, 'k')
    f(g, 1, 6, 13, 'G'); f(g, 2, 5, 14, 'G'); f(g, 3, 4, 15, 'G'); f(g, 4, 4, 15, 'G')
    f(g, 5, 4, 18, 'g'); p(g, 9, 3, 'w'); p(g, 10, 3, 'w')          # mu luoi trai
    p(g, 4, 6, 'K'); p(g, 15, 6, 'K')
    f(g, 11, 7, 12, 'K'); p(g, 6, 12, 'K'); p(g, 13, 12, 'K'); f(g, 12, 9, 10, 'R')   # ria
    body(g, 'G', 'g', skin_v=True)
    for y in range(17, 24):
        p(g, 3 if y > 17 else 4, y, 'w'); p(g, 16 if y > 17 else 15, y, 'w')         # soc ao
    p(g, 8, 18, 'K'); p(g, 7, 19, 'K'); p(g, 7, 20, 'K'); f(g, 21, 6, 7, 'y'); p(g, 5, 21, 'y')  # coi
    return g


def thao():
    g = new()
    for (x0, x1) in ((0, 3), (16, 19)):                  # 2 bui toc
        for y in range(4, 9):
            f(g, y, x0, x1, 'K')
    f(g, 4, 3, 3, 'm'); f(g, 5, 3, 3, 'm'); f(g, 4, 16, 16, 'm'); f(g, 5, 16, 16, 'm')   # no
    p(g, 2, 4, 'm'); p(g, 17, 4, 'm')
    f(g, 1, 7, 12, 'K'); f(g, 2, 5, 14, 'K'); f(g, 3, 4, 15, 'K'); f(g, 4, 4, 15, 'K')
    face(g); f(g, 5, 4, 15, 'K'); f(g, 6, 4, 6, 'K'); f(g, 6, 9, 10, 'K'); f(g, 6, 13, 15, 'K')
    p(g, 4, 7, 'K'); p(g, 15, 7, 'K'); p(g, 7, 2, 'W')
    eyes(g); mouth(g, 'smile'); blush(g)
    body(g, 'c', 'C', skin_v=False)
    f(g, 17, 7, 12, 'w'); f(g, 18, 8, 11, 'w'); f(g, 17, 9, 10, SKIN)      # co ao thuy thu
    p(g, 9, 19, 'r'); p(g, 10, 19, 'r'); p(g, 9, 20, 'r')
    return g


def bao():
    g = new(); face(g); eyes(g); brows(g, 'k'); mouth(g, 'grin')
    for x, top in ((4, 1), (7, 0), (10, 0), (13, 0), (16, 1)):
        for y in range(top, 4):
            f(g, y, x - (y - top), x + (y - top) - 1, 'K')
    f(g, 4, 4, 15, 'y'); f(g, 5, 4, 15, 'y')             # bang dau vang
    p(g, 9, 4, 'k'); p(g, 10, 4, 'k'); p(g, 8, 5, 'k'); p(g, 9, 5, 'k')    # tia chop
    p(g, 16, 4, 'y'); p(g, 17, 5, 'y'); p(g, 18, 5, 'y'); p(g, 19, 6, 'y')   # duoi bang bay
    f(g, 6, 4, 5, 'K'); f(g, 6, 14, 15, 'K'); p(g, 4, 7, 'K'); p(g, 15, 7, 'K')
    body(g, 'y', 'Y', skin_v=False)
    f(g, 17, 8, 11, 'k'); f(g, 17, 9, 10, SKIN)
    for (x, y) in ((11, 18), (10, 19), (9, 20), (10, 20), (11, 20), (10, 21), (9, 22), (8, 23)):
        p(g, x, y, 'k')                                   # tia chop tren ao
    return g


def khoi():
    g = new(); face(g); eyes(g, 'cold'); brows(g, 'k'); mouth(g, 'smirk')
    f(g, 1, 6, 14, 'K'); f(g, 2, 4, 15, 'K'); f(g, 3, 4, 15, 'K'); f(g, 4, 4, 15, 'K')
    f(g, 5, 4, 5, 'K'); f(g, 5, 9, 15, 'K'); f(g, 6, 13, 15, 'K'); p(g, 4, 6, 'K')
    p(g, 8, 2, 'W'); p(g, 9, 2, 'W'); p(g, 10, 2, 'W'); p(g, 11, 3, 'W')     # toc vuot bong
    body(g, 'B', 'k', skin_v=False)
    f(g, 17, 7, 12, 'w'); f(g, 18, 8, 11, 'w'); f(g, 19, 9, 10, 'w')
    p(g, 8, 17, 'r'); p(g, 11, 17, 'r'); f(g, 17, 9, 10, 'R')               # no
    f(g, 21, 13, 14, 'y'); f(g, 22, 13, 14, 'y'); p(g, 13, 20, 'r'); p(g, 14, 19, 'r')   # huy chuong
    return g


def kenji():
    g = new(); face(g); eyes(g, 'happy'); mouth(g, 'smile')
    f(g, 1, 6, 13, 'K'); f(g, 2, 5, 14, 'K'); f(g, 3, 4, 15, 'K')
    f(g, 4, 4, 15, 'w'); f(g, 5, 4, 15, 'w'); f(g, 4, 9, 10, 'r'); f(g, 5, 9, 10, 'r')    # khan hachimaki
    p(g, 16, 5, 'w'); p(g, 17, 6, 'w'); p(g, 17, 7, 'w'); p(g, 18, 8, 'w')
    f(g, 6, 4, 5, 'K'); f(g, 6, 14, 15, 'K'); p(g, 7, 6, 'K'); p(g, 12, 6, 'K')
    body(g, 'w', 'W', skin_v=False)
    f(g, 17, 8, 11, SKIN); f(g, 18, 9, 10, SKIN)
    for i in range(4):                                    # 2 vat ao cheo
        p(g, 7 + i, 17 + i, 'B'); p(g, 12 - i, 17 + i, 'B')
    for y in range(21, 24):
        p(g, 10, y, 'B')
    f(g, 22, 0, 19, 'k'); f(g, 23, 0, 19, 'k')            # dai den
    return g


def ivan():
    g = new(); face(g, wide=True); eyes(g, 'small'); mouth(g, 'flat')
    f(g, 2, 4, 15, 'W'); f(g, 3, 3, 16, 'W'); f(g, 4, 3, 16, 'W'); f(g, 1, 4, 15, 'w')   # toc bang
    f(g, 7, 5, 8, 'W'); f(g, 7, 11, 14, 'W')            # long may rau
    for y in (11, 12, 13):
        for x in range(4, 16):
            if g[y][x] == SKIN and (x + y) % 2 == 0:
                g[y][x] = 'W'                             # rau lun phun
    f(g, 12, 8, 11, 'R')
    body(g, 'G', 'k', skin_v=False)
    f(g, 16, 6, 13, 'G'); f(g, 17, 2, 17, 'G'); f(g, 18, 0, 19, 'G')       # vai rong
    for x in range(0, 20, 2):
        p(g, x, 23, 'k')                                  # gau ao len
    f(g, 16, 8, 11, 'W')
    return g


def carlos():
    g = new()
    for y in range(0, 7):
        for x in range(3, 17):
            if (x - 9.5) ** 2 / 49 + (y - 4) ** 2 / 16 <= 1:
                g[y][x] = 'K'
    for x in range(3, 17, 2):
        p(g, x, 1, 'K'); p(g, x + 1, 0, 'K') if 5 < x < 14 else None
    face(g); f(g, 5, 4, 15, 'K'); p(g, 6, 5, 'K'); p(g, 9, 5, 'K'); p(g, 13, 5, 'K')
    for (x, y) in ((6, 2), (10, 1), (13, 3), (4, 4), (15, 4)):
        p(g, x, y, 'k')                                    # xoan
    p(g, 4, 6, 'K'); p(g, 15, 6, 'K'); p(g, 4, 7, 'K'); p(g, 15, 7, 'K')
    eyes(g); brows(g, 'k'); mouth(g, 'grin')
    body(g, 'y', 'Y', skin_v=False)
    f(g, 17, 7, 12, 'G'); f(g, 18, 8, 11, 'G'); f(g, 17, 9, 10, SKIN)      # co xanh
    f(g, 20, 7, 9, 'G'); p(g, 8, 21, 'G'); p(g, 8, 22, 'G'); f(g, 23, 7, 9, 'G')  # so 1
    f(g, 20, 11, 13, 'G'); p(g, 11, 21, 'G'); p(g, 13, 21, 'G'); p(g, 11, 22, 'G'); p(g, 13, 22, 'G'); f(g, 23, 11, 13, 'G')  # so 0
    return g


def elena():
    g = new()
    for y in range(4, 20):
        f(g, y, 3, 16, 'w')                               # toc dai bach kim
    for y in range(6, 20, 3):
        p(g, 3, y, 'W'); p(g, 16, y, 'W'); p(g, 4, y + 1, 'W'); p(g, 15, y + 1, 'W')
    f(g, 3, 4, 15, 'w')
    f(g, 0, 5, 5, 'y'); f(g, 0, 9, 10, 'y'); f(g, 0, 14, 14, 'y')       # vuong mien
    f(g, 1, 5, 14, 'y'); f(g, 2, 5, 14, 'y'); p(g, 9, 1, 'r'); p(g, 10, 1, 'r'); p(g, 6, 2, 'c'); p(g, 13, 2, 'c')
    face(g); f(g, 4, 4, 15, 'w'); f(g, 5, 5, 14, 'w'); f(g, 6, 5, 7, 'w'); f(g, 6, 12, 14, 'w')
    for y in (8, 9):
        p(g, 4, y, 'w'); p(g, 15, y, 'w')
    eyes(g, 'cold'); mouth(g, 'smile'); blush(g)
    p(g, 6, 8, 'm'); p(g, 13, 8, 'm')                    # trang diem mat
    body(g, 'm', 'M', skin_v=False)
    f(g, 17, 6, 13, SKIN); f(g, 18, 7, 12, SKIN)         # co ao khoet
    f(g, 18, 8, 11, 'y'); p(g, 9, 19, 'r'); p(g, 10, 19, 'r')            # day chuyen
    for y in range(17, 22):
        f(g, y, 2, 3, 'w'); f(g, y, 16, 17, 'w')         # toc tren vai
    return g


def blackhair(fn):
    def h():
        g = fn()
        for y in range(H):
            for x in range(W):
                if g[y][x] == 'K':
                    g[y][x] = 'k'
                elif y < 7 and g[y][x] == 'W':
                    g[y][x] = 'K'
                elif y < 7 and g[y][x] == 'k' and fn is carlos:
                    g[y][x] = 'K'
        return g
    return h


for _n in ('you', 'hai', 'lan', 'khoa', 'ducanh', 'mai', 'thao', 'bao', 'khoi', 'kenji', 'carlos', 'quang'):
    globals()[_n] = blackhair(globals()[_n])

ORDER = [('YOU', you), ('TUAN', tuan), ('HAI', hai), ('LAN', lan), ('KHOA', khoa), ('DUCANH', ducanh),
         ('ONGTU', ongtu), ('MAI', mai), ('PHONG', phong), ('LONG', long_), ('QUANG', quang),
         ('THAO', thao), ('BAO', bao), ('KHOI', khoi), ('KENJI', kenji), ('IVAN', ivan),
         ('CARLOS', carlos), ('ELENA', elena)]


BG0, BG = 8, 8

def preview(path, dim=False):
    S = 6
    cols = 6
    rows = (len(ORDER) + cols - 1) // cols
    img = Image.new('RGB', (cols * (W + 4) * S, rows * (H + 6) * S), CAMPBELL[0])
    d = ImageDraw.Draw(img)
    for i, (name, fn) in enumerate(ORDER):
        g = fn()
        ox = (i % cols) * (W + 4) * S + 2 * S
        oy = (i // cols) * (H + 6) * S + S
        for y in range(H):
            for x in range(W):
                c = PAL[g[y][x]]
                if c < 0:
                    c = BG if i else BG0
                elif dim:
                    c = DIM.get(c, c)
                d.rectangle([ox + x * S, oy + y * S, ox + x * S + S - 1, oy + y * S + S - 1], fill=CAMPBELL[c])
        d.text((ox, oy + H * S + 4), name, fill=(200, 200, 200))
    img.save(path)


VS_W, VS_PX_H = 20, 8
VS_ART = [
    "yy......yy..rrrrrrr.",
    "yy......yy.rr.....rR",
    "yy......yy.rr.......",
    ".yy....yy...rrrrrr..",
    ".yy....yY........rr.",
    "..yy..yY.........rR.",
    "..yyyyY....rr....rR.",
    "...yyY......rrrrrR..",
]

ENUM = {'YOU': 'CH_YOU', 'TUAN': 'CH_TUAN', 'HAI': 'CH_HAI', 'LAN': 'CH_LAN', 'KHOA': 'CH_KHOA',
        'DUCANH': 'CH_DUCANH', 'ONGTU': 'CH_ONGTU', 'MAI': 'CH_MAI', 'PHONG': 'CH_PHONG', 'LONG': 'CH_LONG',
        'QUANG': 'CH_QUANG', 'THAO': 'CH_THAO', 'BAO': 'CH_BAO', 'KHOI': 'CH_KHOI', 'KENJI': 'CH_KENJI',
        'IVAN': 'CH_IVAN', 'CARLOS': 'CH_CARLOS', 'ELENA': 'CH_ELENA'}

C_HEAD = r'''/* ===================== PORTRAIT: chan dung pixel art =====================
 * FILE NAY DUOC TAO TU DONG - muon sua hinh thi sua tools/chars.py roi chay:
 *     python tools/chars.py portrait.c
 * (lenh tren cung tao preview.png / preview_dim.png de xem truoc.)
 * Moi chan dung: PORTRAIT_PX_H dong x PORTRAIT_W diem anh, moi chu cai = 1 mau console:
 *   '.' trong suot (mau nen cua the)   k den   B xanh dam   G xanh la dam   C xanh ngoc dam
 *   R do dam   M tim dam   Y vang dam   W xam nhat   K xam   b xanh   g xanh la   c xanh ngoc
 *   r do   m hong   y vang nhat (mau da)   w trang
 * Khong phu thuoc Windows (test_logic kiem tra kich thuoc va bang mau). */
#include <stddef.h>
#include "portrait.h"
#include "story.h"
'''

C_TAIL = r'''
const char *const *portraitPixels(int id) {
    return (id >= 0 && id < CH_COUNT) ? ALL[id] : NULL;
}

const char *const *vsPixels(void) { return VS_ART; }

int portraitColor(char c) {
    static const char LETTERS[] = "kBGCRMYWKbgcrmyw";   /* vi tri trong chuoi = so mau console 0..15 */
    for (int i = 0; LETTERS[i]; i++)
        if (LETTERS[i] == c) return i;
    return -1;                                         /* '.' (hoac chu la): trong suot */
}

/* Nhan vat dang nghe (khong noi): ve kieu tranh chi - mau sang -> xam nhat, mau toi -> den. */
int portraitDimColor(int color) {
    switch (color) {
        case 3: case 7: case 9: case 10: case 11: case 12: case 13: case 14: case 15: return 7;
        default: return 0;
    }
}
'''


def emit(path):
    o = [C_HEAD]
    for name, fn in ORDER:
        g = fn()
        o.append('static const char *const PT_%s[PORTRAIT_PX_H] = {' % name)
        for y in range(H):
            o.append('    "%s",' % ''.join(g[y]))
        o.append('};')
    o.append('')
    o.append('static const char *const VS_ART[VS_PX_H] = {')
    for r in VS_ART:
        assert len(r) == VS_W, r
        o.append('    "%s",' % r)
    o.append('};')
    o.append('')
    o.append('static const char *const *const ALL[CH_COUNT] = {')
    for name, _ in ORDER:
        o.append('    [%s] = PT_%s,' % (ENUM[name], name))
    o.append('};')
    o.append(C_TAIL)
    with open(path, 'w', encoding='utf-8', newline='\n') as fo:
        fo.write('\n'.join(o))


if __name__ == '__main__':
    preview('preview.png')
    preview('preview_dim.png', dim=True)
    if len(sys.argv) > 1:
        emit(sys.argv[1])
    print('ok')

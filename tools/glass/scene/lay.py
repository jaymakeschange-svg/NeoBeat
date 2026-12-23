# The NeoBeat glass box, laid out in the plugin window's own pixels (1440 x 900).
# Everything below the glass is placed by where it is SEEN: the 3D scene works out where that is at its depth.
import math, os

ROOM = os.environ.get("NEOBEAT_BOX") == "room"     # the box of every room but the Drums room: a tall display, and nothing wired on the right

W, H = 1440, 900
BOX = (17, 13, 1423, 880, 36)            # the box, seen from the front
WALL = 13
BOARD = (60, 46, 1380, 739, 12)          # the main board
KEYBOARD = (60, 750, 1380, 847, 10)      # the board under the levers and the keys
SCREEN = (266, 94, 1098, 734 if ROOM else 338, 20)        # the display
KEYS = (372, 754, 1380, 844)             # the keys
SCREWS = [(44, 40), (1396, 40), (44, 853), (1396, 853)]
CHIP = (112, 270, 212, 370)              # the main chip: every lane runs into it
PLAY = (1338, 59, 24)

ROW0, ROWH = 378, 22
LED_X = 254
def lane_y(i): return ROW0 + ROWH * i + 11
def pin_x(i): return 199.5 - 5.0 * i     # where lane i enters the main chip, from below

CHAIN = [(n, 818 + 57 * k) for k, n in enumerate(("KIT BUS", "COLOUR", "BUS COMP", "TRANSIENT", "DISPERSER", "MASTER EQ", "PEAK"))]
CHAIN_Y = 59
PLATE_X, PLATE_W, PLATE_Y, PLATE_H, PLATE_P = 66, 178, 94, 68, 76
START_X, START_W, START_P, START_Y, START_H = 66, 152, 164, 214, 512       # the five plates of the empty start
LEVER_X = [78 + 37 * i for i in range(8)]
LEVER_Y = (761, 821)                     # the slot
KNOB_R = 18
KNOBS = [] if ROOM else [(x, 318) for x in (1144, 1208, 1272, 1336)] + [(x, 446) for x in (1144, 1208, 1272, 1336)] + [(x, 574) for x in (1138, 1189, 1240, 1291, 1342)]

def rr(x0, y0, x1, y1, r, n=12):
    pts = []
    for cx, cy, a0 in ((x1 - r, y0 + r, -90), (x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180)):
        for k in range(n + 1):
            a = math.radians(a0 + 90 * k / n)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts

def lane_path(i):
    """Lane i's trace, from its light to the main chip."""
    y, x = lane_y(i), pin_x(i)
    R = 14 + 4.6 * i
    p = [(LED_X, y), (x + R, y)]
    # a quarter of a superellipse: softer than a circle, so sixteen of them read as one sweep
    for k in range(1, 25):
        a = math.pi / 2 * k / 24
        p.append((x + R - R * math.sin(a) ** .86, y - R + R * math.cos(a) ** .86))
    p.append((x, CHIP[3] + 3))
    return p

PAIR_X = 764                              # where the pair comes up again, above the display
def pair_path(o):
    """The stereo pair, from the main chip under the display and through the chain to the master. o: -1 or 1.
    Two pieces: what lies between them passes under the display."""
    y, x, Y = 320 + 3 * o, PAIR_X + 3 * o, CHAIN_Y + 3 * o; R = 16 - 3 * o
    q = [(x, SCREEN[1] - 6), (x, Y + R)]
    for k in range(1, 13):
        a = math.pi / 2 * k / 12
        q.append((x + R - R * math.cos(a), Y + R - R * math.sin(a)))
    q.append((PLAY[0] - PLAY[2] - 3, Y))
    return [(CHIP[2] + 3, y), (SCREEN[0] - 4, y)], q

WHITE = [n for n in range(36, 97) if n % 12 not in (1, 3, 6, 8, 10)]
def keys():
    """(note, black, x0, x1) for the 61 keys"""
    out, w, k = [], (KEYS[2] - KEYS[0]) / len(WHITE), 0
    for n in range(36, 97):
        if n % 12 in (1, 3, 6, 8, 10):
            c = KEYS[0] + k * w
            out.append((n, True, c - 8.5, c + 8.5))
        else:
            out.append((n, False, KEYS[0] + k * w + .9, KEYS[0] + (k + 1) * w - .9))
            k += 1
    return out

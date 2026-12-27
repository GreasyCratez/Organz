"""bent_spec.py - Organz BENT page (REV GC-146): royal-indigo vesper solder mask, geared tonewheel in copper.

Q-Links in COLUMNS: Bank 1 = Slip, Bleed, Arc, Clock; Bank 2 = Hum, Cross, Wheels, Bend.
"""
import math

import bent_board as bb

bb.MASKS.setdefault("vesper", dict(sub=(24, 26, 62), pour=(52, 58, 134), hi=(70, 78, 164), hi2=(94, 102, 192),
                                   hatch=(78, 86, 174), panel=(16, 18, 42), line=(244, 240, 224),
                                   dim=(216, 208, 188), edge=(20, 22, 52), bevel=(68, 74, 158)))

_mascot_mask = bb.mascot_mask


def _tonewheel_mask(kind, x, y, s=1.0):
    """A geared tonewheel disc + pickup coil etched in copper."""
    if kind != "tonewheel":
        return _mascot_mask(kind, x, y, s)
    from PIL import Image, ImageDraw
    m = Image.new("L", (bb.W * bb.K, bb.H * bb.K), 0)
    d = ImageDraw.Draw(m)
    extras, dots = [], []

    def T(px, py):
        return (x + px * s, y + py * s)

    pts = []
    for i in range(48):
        a = 2.0 * math.pi * i / 48.0
        r = 76.0 + 11.0 * math.sin(12.0 * a)
        pts.append(T(92 + r * math.cos(a), 104 + r * math.sin(a)))
    d.polygon(bb.pts(pts), fill=255)
    bb._ell(d, *T(92, 104), 22 * s, 22 * s, 0)
    for k in range(6):
        a = 2.0 * math.pi * k / 6.0
        bb._ell(d, *T(92 + 44 * math.cos(a), 104 + 44 * math.sin(a)), 10 * s, 10 * s, 0)
    extras.append(([T(172, 92), T(214, 92), T(214, 116), T(172, 116), T(172, 92)], 1.6))
    return m, extras, dots


bb.mascot_mask = _tonewheel_mask

COL_X = (40, 962)
ROW_Y = (44, 186, 328, 470)


def _slot_box(row, col):
    return COL_X[row], ROW_Y[col], bb.SLOT_W, bb.SLOT_H


def _qlink_rects():
    return ["%d %d %d %d" % (x - 6, ROW_Y[0] - 6, bb.SLOT_W + 12, ROW_Y[3] + bb.SLOT_H - ROW_Y[0] + 12) for x in COL_X]


bb.slot_box = _slot_box
bb.qlink_rects = _qlink_rects
bb.SLOT_X = list(COL_X)


def qlink_columns(spec):
    return [[c["param"] for c in spec["top"]], [c["param"] for c in spec["bottom"]]]


LPAD = bb.SLOT_W + 14
RPAD = -14


def lpad(k):
    return (COL_X[0] + LPAD, ROW_Y[k] + bb.SLOT_H + 14)


def rpad(k):
    return (COL_X[1] + RPAD, ROW_Y[k] - 14)


U1 = (470, 112)
U2 = (790, 112)
U3 = (790, 214)
MOTOR = (470, 324)
RV1 = (420, 446)
BATT = (770, 462)
JMP = (690, 412)
CONTACTS = ((868, 330), (916, 330))


def parts(d, lyr):
    _ = lyr
    bb.dip(d, U1[0], U1[1], 8, 120, 58, ["DRAWBARS", "9 FOOTAGES"], print_size=14)
    bb.silk_text(d, (U1[0] - 94, U1[1] + 20), "U1", 14)
    bb.dip(d, U2[0], U2[1], 16, 150, 58, ["SCANNER", "ROTARY"], print_size=14)
    bb.silk_text(d, (U2[0] - 110, U2[1] + 20), "U2", 14)
    bb.dip(d, U3[0], U3[1], 8, 112, 58, ["PREAMP", "BUSBAR"], print_size=14)
    bb.silk_text(d, (U3[0] - 90, U3[1] + 20), "U3", 14)
    bb.motor(d, MOTOR[0], MOTOR[1], 34, "SYNC MOTOR")
    bb.trimpot(d, RV1[0], RV1[1], 28, 55)
    bb.silk_text(d, (RV1[0] - 16, RV1[1] + 22), "RV1 ARC", 13)
    bb.battery_9v(d, BATT[0], BATT[1], 150, 84)
    bb.silk_text(d, (BATT[0] + 40, BATT[1] - 22), "BT1  9V", 14, bold=True)
    for c in CONTACTS:
        bb.body_contact(d, c[0], c[1])
    for k in range(3):
        bb.silk_rect(d, (JMP[0] - 30 + k * 34 - 12, JMP[1] - 10, JMP[0] - 30 + k * 34 + 12, JMP[1] + 10), r=3)
    bb.silk_text(d, (JMP[0] - 40, JMP[1] + 16), "JP1 STOCK WORN HOT", 12)


SPEC = dict(
    mask="vesper",
    title="ORGANZ",
    rev="REV GC-146",
    mascot=("tonewheel", 548, 224, 0.78),
    seed=146,
    top=[
        dict(kind="knob", param="Slip", name="Slip", pad_dx=LPAD, to=(MOTOR[0] - 30, MOTOR[1]),
             path=bb.route_hv(lpad(0), (MOTOR[0] - 30, MOTOR[1]))),
        dict(kind="knob", param="Bleed", name="Bleed", pad_dx=LPAD, to=(U1[0] - 58, U1[1] + 20),
             path=bb.route_hv(lpad(1), (U1[0] - 58, U1[1] + 20))),
        dict(kind="knob", param="Arc", name="Arc", pad_dx=LPAD, to=(RV1[0] - 14, RV1[1]),
             path=bb.route_hv(lpad(2), (RV1[0] - 14, RV1[1]))),
        dict(kind="knob", param="Clock", name="Clock", pad_dx=LPAD, to=(U2[0] - 74, U2[1] + 20),
             path=bb.route_hv(lpad(3), (U2[0] - 74, U2[1] + 20))),
    ],
    bottom=[
        dict(kind="knob", param="Hum", name="Hum", pad_dx=RPAD, to=(CONTACTS[1][0], CONTACTS[1][1] - 12),
             path=bb.route_hv(rpad(0), (CONTACTS[1][0], CONTACTS[1][1] - 12))),
        dict(kind="knob", param="Cross", name="Cross", pad_dx=RPAD, to=(U3[0] + 64, U3[1]),
             path=bb.route_hv(rpad(1), (U3[0] + 64, U3[1]))),
        dict(kind="seg", param="Wheels", name="Wheels", options=["Stock", "Worn", "Hot"]),
        dict(kind="toggle", param="Bend", name="BEND"),
    ],
    traces=[
        [(U1[0] + 64, U1[1]), (U2[0] - 80, U2[1])],
        [(U2[0], U2[1] + 36), (U2[0], U3[1] - 36)],
        [(U1[0], U1[1] + 36), (U1[0], 250), (MOTOR[0], MOTOR[1] - 34)],
        [(BATT[0] + 70, BATT[1]), (BATT[0] + 70, 400), (RV1[0], 400), (RV1[0], RV1[1] - 14)],
    ],
    parts=parts,
    tape=[(512, 382, 68, 20, -7, 143)],
    wires=[
        ((U1[0] + 36, U1[1] + 30), (U1[0] + 72, U1[1] + 72), (U1[0] + 120, U1[1] + 40), (U2[0] - 60, U2[1] + 28), (240, 200, 40)),
    ],
    leads=[((U3[0] + 64, U3[1] + 26), (MOTOR[0] + 34, MOTOR[1] + 4), -20, 150, (220, 44, 44), 50)],
    glue=[(RV1[0] + 18, RV1[1] + 8, 18, 12)],
    kapton=[(JMP[0] + 6, JMP[1] - 28, 56, 14, 7, 21)],
    sticker=(450, 216),
    notes=[
        (394, 168, "91 gears spinning", 19, -3),
        (560, 164, "busbar crosstalk", 19, 3),
        (370, 488, "dirty contacts", 19, 4),
        (860, 290, "mains 60hz", 19, -3),
        (760, 366, "cross drawbars", 19, 4),
    ],
    arrows=[[(900, 560), (920, 552), (944, 540)]],
    skulls=[(1150, 120, 10)],
    stars=[(360, 250), (944, 500)],
    tag=(840, 395),
    legend=(360, 560),
)

PRODUCT = "Organz"
TABS = ["PEDAL", "BENT"]
ACTIVE = 1
DEMO = {"Slip": (0.30, "30 %"), "Bleed": (0.25, "25 %"), "Arc": (0.40, "40 %"), "Clock": (0.0, "Off"),
        "Hum": (0.15, "15 %"), "Cross": (0.45, "45 %"), "Wheels": (2, ""), "Bend": (1, "")}

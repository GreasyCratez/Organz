"""Organz face geometry, shared by face_paint.py, render_pedal.py and make_skin.py. No dependencies."""
FW, FH = 492, 616
PED_W = 4.0
PED_L = PED_W * FH / FW
PED_H = 1.45
UNIT = PED_W / FW
ENAMEL = (231, 233, 229)

KNOBS = {"Dry": (69.0, 98.0), "Organ": (187.0, 98.0), "Mod": (305.0, 98.0), "Click": (423.0, 98.0)}
KNOB_R = 41.0
KNOB_H = 0.46
NAME_V = 160.0
VOICE_C = (374.0, 266.0)
VOICE_R = 33.0
VOICE_H = 0.40
VOICE_NUM_R = 57.0
VOICE_SWEEP = 240.0

LED = (274.0, 264.0)          # to the right of the tall 9, ringed by concentric circles (B9 placement)
LED_R = 9.5
FOOTSWITCH = (248.0, 474.0)

LIST_U, LIST_V, LIST_PITCH, LIST_W, LIST_H = 290.0, 320.0, 23.0, 160.0, 23.0
PIPS = [(LIST_U + LIST_W - 10.0, LIST_V + k * LIST_PITCH + LIST_H / 2.0 - 0.5) for k in range(9)]
PIP_S = 10.5

MARK_V, MARK_W = 524.0, 108.0
TAG_V = 577.0

JACKS_LEFT = (294.0, 480.0)
JACKS_RIGHT = (394.0,)


def model_xy(u, v):
    return (u - FW / 2.0) * UNIT, (FH / 2.0 - v) * UNIT

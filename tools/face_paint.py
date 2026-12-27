"""Organz: flat print for the 3D pedal's top face (modeled on the classic 60s black/gold/violet organ pedal).

    python tools/face_paint.py -> tools/chassis/face.png

White powder-coat outer margin around a black faceplate with cream-gold border and rules, diagonal cobalt-violet
blueprint line-art of a dual-manual tonewheel organ console (with twin vinyl-record tonewheel discs as our spin),
concentric circles around the orange-red LED to the right of the tall outlined 9, our ORGANZ / organ machine lettering,
the ruled 1..9 voice list, and the Greasy.wtf mark (tools/gc_mark.py).
"""
import math
import os

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

import face_geom as G
import gc_mark

HERE = os.path.dirname(os.path.abspath(__file__))
FONT_GEO = os.path.join(HERE, "fonts", "Montserrat-VF.ttf")
FONT_JURA = os.path.join(HERE, "fonts", "Jura-VF.ttf")
OUT = os.path.join(HERE, "chassis")

PS = 5
FACE_BG = (16, 16, 20)
WHITE = (244, 242, 236)
GOLD = (224, 198, 140)
GOLD_DIM = (166, 146, 102)
BLUEPRINT = (84, 96, 196)
BLUEPRINT_HI = (128, 138, 224)
BLUEPRINT_DK = (48, 56, 128)

LIST_TEXT = ["FAT & FULL", "JAZZ", "GOSPEL", "CLASSIC ROCK", "BOTTOM END", "OCTAVES", "CATHEDRAL", "COMBO 60S", "BELL ORGAN"]


def vfont(path, size, wght=None):
    f = ImageFont.truetype(path, int(round(size)))
    if wght is not None:
        f.set_variation_by_axes([wght])
    return f


def rgba(rgb, a=255):
    return tuple(rgb) + (a,)


def draw_organ_blueprint(im, bx0, by0, bx1, by1):
    """Diagonal cobalt-violet blueprint engraving of a dual-manual organ console + twin vinyl tonewheel discs."""
    lay = Image.new("RGBA", im.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(lay, "RGBA")

    # Isometric axes running diagonally from lower-left up toward center-right (matching B9's diagonal keyboard!)
    ux, uy = 0.80, -0.58
    vx, vy = 0.52, 0.72
    ox, oy = 42.0, 412.0

    def pt(a, b):
        return ((ox + a * ux + b * vx) * PS, (oy + a * uy + b * vy) * PS)

    # Dual manual keyboards (upper & lower manuals)
    for m_off, w_len, k_depth in ((0.0, 270.0, 42.0), (54.0, 270.0, 42.0)):
        quad = [pt(0, m_off), pt(w_len, m_off), pt(w_len, m_off + k_depth), pt(0, m_off + k_depth)]
        d.polygon(quad, fill=rgba(BLUEPRINT_DK, 55), outline=rgba(BLUEPRINT, 190))
        d.line(quad + [quad[0]], fill=rgba(BLUEPRINT_HI, 210), width=int(1.6 * PS))
        step = 11.2
        nk = int(w_len / step)
        for k in range(1, nk):
            d.line([pt(k * step, m_off), pt(k * step, m_off + k_depth)], fill=rgba(BLUEPRINT, 175), width=int(1.1 * PS))
        for k in range(nk - 1):
            if k % 7 in (0, 1, 3, 4, 5):
                u0 = (k + 1) * step
                bk = [pt(u0 - 3.3, m_off), pt(u0 + 3.3, m_off), pt(u0 + 3.3, m_off + k_depth * 0.62), pt(u0 - 3.3, m_off + k_depth * 0.62)]
                d.polygon(bk, fill=rgba(BLUEPRINT, 155), outline=rgba(BLUEPRINT_HI, 200))

    # Drawbar strip & stop rail above the upper manual
    rail = [pt(0, -34), pt(270, -34), pt(270, -4), pt(0, -4)]
    d.line(rail + [rail[0]], fill=rgba(BLUEPRINT_HI, 195), width=int(1.5 * PS))
    for k in range(18):
        u = 12 + k * 14
        pull = -8 - (k % 5) * 4.5
        d.line([pt(u, -30), pt(u, pull)], fill=rgba(BLUEPRINT_HI, 200), width=int(2.2 * PS))
        d.ellipse([pt(u - 3, pull - 3)[0], pt(u - 3, pull - 3)[1], pt(u + 3, pull + 3)[0], pt(u + 3, pull + 3)[1]],
                  outline=rgba(BLUEPRINT_HI, 210), width=int(1.2 * PS))

    # GreasyCratez spin: twin geared vinyl tonewheel discs nestled in the console blueprint behind the LED
    for cx, cy, rad in ((274, 264, 48), (274, 264, 34), (274, 264, 22), (244, 218, 20), (314, 224, 16)):
        d.ellipse([(cx - rad) * PS, (cy - rad) * PS, (cx + rad) * PS, (cy + rad) * PS],
                  outline=rgba(BLUEPRINT_HI, 155), width=int(1.3 * PS))
    # Vinyl spindle & grooves at bottom-left cabinet cheek
    for r in range(10, 44, 6):
        d.ellipse([(96 - r) * PS, (470 - r) * PS, (96 + r) * PS, (470 + r) * PS],
                  outline=rgba(BLUEPRINT, 145), width=int(1.1 * PS))

    clip = Image.new("L", im.size, 0)
    ImageDraw.Draw(clip).rounded_rectangle([(bx0 + 8) * PS, (by0 + 8) * PS, (bx1 - 8) * PS, (by1 - 8) * PS],
                                           radius=22 * PS, fill=255)
    lay.putalpha(ImageChops.multiply(lay.getchannel("A"), clip))
    im.alpha_composite(lay)


def outline_mask(m, outer_r=2.5, inner_r=1.3):
    """Fast, buttery anti-aliased stroke around a binary mask."""
    dil = m.filter(ImageFilter.GaussianBlur(outer_r * PS)).point(lambda v: 0 if v < 46 else (255 if v > 96 else int((v - 46) * 255 / 50)))
    ero = m.filter(ImageFilter.GaussianBlur(inner_r * PS)).point(lambda v: 0 if v < 168 else (255 if v > 218 else int((v - 168) * 255 / 50)))
    return ImageChops.subtract(dil, ero)


def draw_hero(im):
    """Tall geometric white-outlined O-emblem + tall 9 (y=186..356) with organz / organ machine tucked cleanly beneath."""
    m = Image.new("L", im.size, 0)
    dm = ImageDraw.Draw(m)
    # Stylized tonewheel-organ 'O' (54..148, 186..356)
    dm.rounded_rectangle([54 * PS, 186 * PS, 148 * PS, 356 * PS], radius=34 * PS, fill=255)
    dm.rounded_rectangle([82 * PS, 216 * PS, 120 * PS, 326 * PS], radius=16 * PS, fill=0)
    # Tall geometric '9' (160..236, 186..356) — clean solid sweeping bottom hook (no bottom eyelet)
    nx0, nx1, ny0, ny1 = 160, 236, 186, 356
    dm.rounded_rectangle([nx0 * PS, ny0 * PS, nx1 * PS, 286 * PS], radius=30 * PS, fill=255)
    dm.rounded_rectangle([206 * PS, 240 * PS, nx1 * PS, ny1 * PS], radius=14 * PS, fill=255)
    dm.rounded_rectangle([nx0 * PS, 322 * PS, nx1 * PS, ny1 * PS], radius=18 * PS, fill=255)
    dm.rounded_rectangle([(nx0 + 22) * PS, (ny0 + 20) * PS, (nx1 - 22) * PS, (286 - 20) * PS], radius=12 * PS, fill=0)
    dm.rounded_rectangle([(nx0 - 4) * PS, 286 * PS, 206 * PS, 322 * PS], radius=6 * PS, fill=0)

    # Dark semi-transparent body so blueprint keyboards ghost cleanly through the outlined numerals
    body = Image.new("RGBA", im.size, (16, 16, 22, 130))
    body.putalpha(ImageChops.multiply(m, Image.new("L", im.size, 130)))
    im.alpha_composite(body)

    out = Image.new("RGBA", im.size, rgba(WHITE))
    out.putalpha(outline_mask(m))
    im.alpha_composite(out)

    # Clean knocked-out "organz / organ machine" plaque UNDERNEATH O9 (left of voice list — zero overlap!)
    d = ImageDraw.Draw(im, "RGBA")
    d.rounded_rectangle([52 * PS, 368 * PS, 240 * PS, 428 * PS], radius=8 * PS, fill=(16, 16, 20, 236),
                        outline=rgba(GOLD_DIM, 160), width=int(1.3 * PS))
    d.text((146 * PS, 389 * PS), "organz", font=vfont(FONT_JURA, 32 * PS, 700), fill=rgba(WHITE), anchor="mm")
    d.text((146 * PS, 415 * PS), "organ machine", font=vfont(FONT_JURA, 16.5 * PS, 600), fill=rgba(GOLD), anchor="mm")


def draw_text_rot90(im, xy, s, fnt, colour):
    pad = 8 * PS
    asc, desc = fnt.getmetrics()
    w = int(fnt.getlength(s)) + 2 * pad
    h = asc + desc + 2 * pad
    m = Image.new("L", (w, h), 0)
    ImageDraw.Draw(m).text((pad, pad + asc), s, font=fnt, fill=255, anchor="ls")
    m = m.rotate(90, expand=True, resample=Image.BICUBIC)
    lay = Image.new("RGBA", m.size, rgba(colour))
    lay.putalpha(m)
    im.alpha_composite(lay, (int(xy[0] * PS - m.width // 2), int(xy[1] * PS - m.height // 2)))


def paint():
    W, H = G.FW, G.FH
    im = Image.new("RGBA", (W * PS, H * PS), G.ENAMEL + (255,))
    d = ImageDraw.Draw(im, "RGBA")

    bx0, by0, bx1, by1 = 18, 18, W - 18, H - 18
    d.rounded_rectangle([bx0 * PS, by0 * PS, bx1 * PS, by1 * PS], radius=28 * PS, fill=rgba(FACE_BG))
    draw_organ_blueprint(im, bx0, by0, bx1, by1)

    d = ImageDraw.Draw(im, "RGBA")
    d.rounded_rectangle([(bx0 + 6) * PS, (by0 + 6) * PS, (bx1 - 6) * PS, (by1 - 6) * PS],
                        radius=24 * PS, outline=rgba(GOLD), width=int(2.4 * PS))

    f_side = vfont(FONT_GEO, 14 * PS, 800)
    for x, y, s, col in ((bx0 + 6, 294, "DRY", GOLD), (bx0 + 6, 386, "OUTPUT", GOLD),
                         (bx0 + 6, 478, "ORGAN", GOLD), (bx1 - 6, 394, "INPUT", WHITE)):
        d.rectangle([(x - 9) * PS, (y - 34) * PS, (x + 9) * PS, (y + 34) * PS], fill=rgba(FACE_BG))
        draw_text_rot90(im, (x, y), s, f_side, col)

    py = 40
    d.text((226 * PS, py * PS), "9V", font=vfont(FONT_GEO, 15 * PS, 800), fill=rgba(WHITE), anchor="rm")
    d.ellipse([236 * PS, (py - 8) * PS, 252 * PS, (py + 8) * PS], outline=rgba(WHITE), width=int(2.0 * PS))
    d.ellipse([241 * PS, (py - 3) * PS, 247 * PS, (py + 3) * PS], fill=rgba(WHITE))
    d.line([(230 * PS, py * PS), (236 * PS, py * PS)], fill=rgba(WHITE), width=int(1.8 * PS))
    d.text((259 * PS, py * PS), "+", font=vfont(FONT_GEO, 15 * PS, 800), fill=rgba(WHITE), anchor="lm")

    draw_hero(im)

    d = ImageDraw.Draw(im, "RGBA")
    fb, fg = vfont(FONT_GEO, 17 * PS, 800), vfont(FONT_GEO, 17 * PS, 700)
    xs = [G.KNOBS[n][0] for n in ("Dry", "Organ", "Mod", "Click")]
    ly = G.NAME_V
    d.text((xs[0] * PS, ly * PS), "DRY", font=fg, fill=rgba(GOLD), anchor="mm")
    d.text((((xs[0] + xs[1]) / 2.0) * PS, ly * PS), "VOL", font=fb, fill=rgba(WHITE), anchor="mm")
    d.text((xs[1] * PS, ly * PS), "ORGAN", font=fg, fill=rgba(GOLD), anchor="mm")
    d.text((xs[2] * PS, ly * PS), "MOD", font=fb, fill=rgba(GOLD), anchor="mm")
    d.text((xs[3] * PS, ly * PS), "CLICK", font=fb, fill=rgba(GOLD), anchor="mm")

    fnum = vfont(FONT_GEO, 15.5 * PS, 800)
    for k in range(9):
        ang = math.radians(-90 - G.VOICE_SWEEP / 2 + G.VOICE_SWEEP / 8 * k)
        tx = G.VOICE_C[0] + math.cos(ang) * G.VOICE_NUM_R
        ty = G.VOICE_C[1] + math.sin(ang) * G.VOICE_NUM_R
        d.ellipse([(tx - 10) * PS, (ty - 10) * PS, (tx + 10) * PS, (ty + 10) * PS], fill=(16, 16, 20, 195))
        d.text((tx * PS, ty * PS), str(k + 1), font=fnum, fill=rgba(WHITE), anchor="mm")

    d.rounded_rectangle([(G.LIST_U - 6) * PS, (G.LIST_V - 4) * PS, (G.LIST_U + G.LIST_W + 4) * PS, (G.LIST_V + 9 * G.LIST_PITCH + 2) * PS],
                        radius=6 * PS, fill=(16, 16, 20, 224))
    flist = vfont(FONT_GEO, 14.2 * PS, 700)
    fnum_l = vfont(FONT_GEO, 14.2 * PS, 800)
    for k, name in enumerate(LIST_TEXT):
        y0 = G.LIST_V + k * G.LIST_PITCH
        yc = y0 + G.LIST_H * 0.46
        d.text(((G.LIST_U + 8) * PS, yc * PS), str(k + 1), font=fnum_l, fill=rgba(GOLD), anchor="mm")
        d.text(((G.LIST_U + 22) * PS, yc * PS), name, font=flist, fill=rgba(WHITE), anchor="lm")
        px, py_ = G.PIPS[k]
        d.ellipse([(px - 3.2) * PS, (py_ - 3.2) * PS, (px + 3.2) * PS, (py_ + 3.2) * PS], fill=rgba(GOLD_DIM, 110))
        d.line([(G.LIST_U * PS, (y0 + G.LIST_H - 1.5) * PS), ((G.LIST_U + G.LIST_W - 4) * PS, (y0 + G.LIST_H - 1.5) * PS)],
               fill=rgba(GOLD_DIM, 175), width=int(1.0 * PS))

    cx0 = W / 2.0
    m = gc_mark.mask(int(G.MARK_W * PS))
    lay = Image.new("RGBA", m.size, rgba(WHITE))
    lay.putalpha(m)
    im.alpha_composite(lay, (int((cx0 - G.MARK_W / 2.0) * PS), int(G.MARK_V * PS)))
    d = ImageDraw.Draw(im, "RGBA")
    d.text((cx0 * PS, G.TAG_V * PS), "CRATE-DUG FILTH  \u00b7  MADE FOR MPC",
           font=vfont(FONT_GEO, 11.5 * PS, 600), fill=rgba(GOLD), anchor="mm")

    return im.convert("RGB")


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    paint().save(os.path.join(OUT, "face.png"))
    print("face_paint: tools/chassis/face.png")

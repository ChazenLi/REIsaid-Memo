"""Generate REIsaid Twin-Zero 00 icons with Python 3 and Pillow."""
from functools import lru_cache
from io import BytesIO
from pathlib import Path
from struct import pack

from PIL import Image, ImageChops, ImageDraw, ImageFilter

ASSETS = Path(__file__).resolve().parents[1] / 'assets'
PALETTES = {
    'reisaid': ('#ffb5b8', '#ff424b', '#b8142d'),
    'reading': ('#c4faff', '#1ec8ff', '#0072cc'),
    'done': ('#b8ffe8', '#00db9f', '#007a73'),
    'warning': ('#fff4ad', '#ffb618', '#c25a00'),
}


def hex_rgb(color):
    color = color.lstrip('#')
    return tuple(int(color[i:i + 2], 16) for i in (0, 2, 4))


def interp_stops(t, stops):
    if t <= stops[0][0]:
        return stops[0][1]
    if t >= stops[-1][0]:
        return stops[-1][1]
    for (t0, c0), (t1, c1) in zip(stops, stops[1:]):
        if t <= t1:
            u = (t - t0) / (t1 - t0)
            return tuple(int(round(c0[k] + (c1[k] - c0[k]) * u)) for k in range(3))
    return stops[-1][1]


def linear_gradient(size, p0, p1, stops):
    g = 256
    rgb_stops = [(pos, hex_rgb(col)) for pos, col in stops]
    x0, y0 = p0[0] * g, p0[1] * g
    dx, dy = (p1[0] - p0[0]) * g, (p1[1] - p0[1]) * g
    denom = dx * dx + dy * dy
    buf = bytearray(g * g * 3)
    idx = 0
    for y in range(g):
        vy = y - y0
        for x in range(g):
            r, gr, b = interp_stops(((x - x0) * dx + vy * dy) / denom, rgb_stops)
            buf[idx] = r
            buf[idx + 1] = gr
            buf[idx + 2] = b
            idx += 3
    img = Image.frombytes('RGB', (g, g), bytes(buf))
    if size != g:
        img = img.resize((size, size), Image.Resampling.BILINEAR)
    return img.convert('RGBA')


def radial_sheen(size, center, radius, color, max_alpha):
    g = 256
    cx, cy = center[0] * g, center[1] * g
    rad = radius * g
    r, gr, b = hex_rgb(color)
    buf = bytearray(g * g * 4)
    idx = 0
    for y in range(g):
        dy = y - cy
        for x in range(g):
            dx = x - cx
            dist = (dx * dx + dy * dy) ** 0.5 / rad
            a = max(0.0, 1.0 - dist) ** 1.4 * max_alpha
            buf[idx] = r
            buf[idx + 1] = gr
            buf[idx + 2] = b
            buf[idx + 3] = int(round(a * 255))
            idx += 4
    img = Image.frombytes('RGBA', (g, g), bytes(buf))
    if size != g:
        img = img.resize((size, size), Image.Resampling.BILINEAR)
    return img


def sample_cubic(p0, p1, p2, p3, steps=36):
    pts = []
    for i in range(1, steps + 1):
        t = i / steps
        mt = 1.0 - t
        x = mt**3 * p0[0] + 3 * mt**2 * t * p1[0] + 3 * mt * t**2 * p2[0] + t**3 * p3[0]
        y = mt**3 * p0[1] + 3 * mt**2 * t * p1[1] + 3 * mt * t**2 * p2[1] + t**3 * p3[1]
        pts.append((x, y))
    return pts


def ring_mask(side, scale, ox, oy, outer_cmds, inner_cmds):
    def eval_path(cmds):
        pts = [((cmds[0][0] + ox) * scale, (cmds[0][1] + oy) * scale)]
        cur = cmds[0]
        for seg in cmds[1:]:
            if len(seg) == 1:
                cur = seg[0]
                pts.append(((cur[0] + ox) * scale, (cur[1] + oy) * scale))
            else:
                p1, p2, p3 = seg
                for px, py in sample_cubic(cur, p1, p2, p3):
                    pts.append(((px + ox) * scale, (py + oy) * scale))
                cur = p3
        return pts

    outer = Image.new('L', (side, side), 0)
    ImageDraw.Draw(outer).polygon(eval_path(outer_cmds), fill=255)
    inner = Image.new('L', (side, side), 0)
    ImageDraw.Draw(inner).polygon(eval_path(inner_cmds), fill=255)
    return ImageChops.subtract(outer, inner)


def zero_geometry(tiny):
    left_outer = [
        (-44, -54), ((-24, -54), (-10, -40), (-10, -20)), ((-10, 20),),
        ((-10, 40), (-24, 54), (-44, 54)), ((-64, 54), (-78, 40), (-78, 20)),
        ((-78, -20),), ((-78, -40), (-64, -54), (-44, -54)),
    ]
    right_outer = [
        (44, -54), ((64, -54), (78, -40), (78, -20)), ((78, 24),),
        ((78, 38), (80, 49), (84, 57)), ((86, 61), (81, 65), (74, 62)),
        ((64, 57), (55, 54), (44, 54)), ((24, 54), (10, 40), (10, 20)),
        ((10, -20),), ((10, -40), (24, -54), (44, -54)),
    ]
    if tiny:
        left_inner = [
            (-44, -28), ((-36, -28), (-33, -23), (-33, -16)), ((-33, 16),),
            ((-33, 23), (-36, 28), (-44, 28)), ((-52, 28), (-55, 23), (-55, 16)),
            ((-55, -16),), ((-55, -23), (-52, -28), (-44, -28)),
        ]
        right_inner = [
            (44, -28), ((52, -28), (55, -23), (55, -16)), ((55, 16),),
            ((55, 23), (52, 28), (44, 28)), ((36, 28), (33, 23), (33, 16)),
            ((33, -16),), ((33, -23), (36, -28), (44, -28)),
        ]
    else:
        left_inner = [
            (-44, -31), ((-36, -31), (-32, -26), (-32, -18)), ((-32, 18),),
            ((-32, 26), (-36, 31), (-44, 31)), ((-52, 31), (-56, 26), (-56, 18)),
            ((-56, -18),), ((-56, -26), (-52, -31), (-44, -31)),
        ]
        right_inner = [
            (44, -31), ((52, -31), (56, -26), (56, -18)), ((56, 18),),
            ((56, 26), (52, 31), (44, 31)), ((36, 31), (32, 26), (32, 18)),
            ((32, -18),), ((32, -26), (36, -31), (44, -31)),
        ]
    return (left_outer, left_inner), (right_outer, right_inner)


@lru_cache(maxsize=2)
def base_canvas(tiny):
    scale = 4
    side = 256 * scale
    bg = linear_gradient(side, (0.12, 0.06), (0.88, 0.94),
                         [(0.0, '#1e58b8'), (0.52, '#113575'), (1.0, '#091b3f')])
    bg = Image.alpha_composite(bg, radial_sheen(side, (0.28, 0.20), 0.72, '#60a8ff', 0.22))
    tile = Image.new('L', (side, side), 0)
    ImageDraw.Draw(tile).rounded_rectangle(
        (6 * scale, 6 * scale, 250 * scale - 1, 250 * scale - 1),
        radius=56 * scale, fill=255)
    bg.putalpha(tile)
    rim = Image.new('RGBA', (side, side), (0, 0, 0, 0))
    ImageDraw.Draw(rim).rounded_rectangle(
        (7.5 * scale, 7.5 * scale, 248.5 * scale - 1, 248.5 * scale - 1),
        radius=54.5 * scale, outline=(166, 220, 255, 56), width=int(round(2.5 * scale)))
    bg = Image.alpha_composite(bg, rim)

    ox, oy = (128.0, 128.0) if tiny else (128.0, 126.0)
    left_cmds, right_cmds = zero_geometry(tiny)
    left_mask = ring_mask(side, scale, ox, oy, *left_cmds)
    right_mask = ring_mask(side, scale, ox, oy, *right_cmds)

    if not tiny:
        combined = ImageChops.lighter(left_mask, right_mask)
        shadow = Image.new('RGBA', (side, side), (4, 13, 34, 115))
        shadow.putalpha(combined.point(lambda a: int(a * 0.45)))
        shifted = Image.new('RGBA', (side, side), (0, 0, 0, 0))
        shifted.paste(shadow, (0, 6 * scale))
        bg = Image.alpha_composite(bg, shifted.filter(ImageFilter.GaussianBlur(radius=6 * scale)))

    white = linear_gradient(side, (0.18, 0.08), (0.82, 0.94),
                            [(0.0, '#ffffff'), (0.62, '#edf5ff'), (1.0, '#c6dcf7')])
    white.putalpha(left_mask)
    return bg, white, right_mask


@lru_cache(maxsize=8)
def master_render(tiny, colors):
    scale = 4
    side = 256 * scale
    light, core, dark = colors
    bg, white, right_mask = base_canvas(tiny)
    canvas = bg.copy()
    if not tiny:
        r, g, b = hex_rgb(core)
        glow = Image.new('RGBA', (side, side), (r, g, b, 255))
        glow.putalpha(right_mask.point(lambda a: int(a * 0.50)))
        canvas = Image.alpha_composite(canvas, glow.filter(ImageFilter.GaussianBlur(radius=7 * scale)))
    canvas = Image.alpha_composite(canvas, white)
    accent = linear_gradient(side, (0.18, 0.08), (0.82, 0.94),
                             [(0.0, light), (0.48, core), (1.0, dark)])
    accent.putalpha(right_mask)
    return Image.alpha_composite(canvas, accent)


def render(size, colors):
    # Use thicker strokes at <= 24 px so the twin zeroes stay crisp in the tray.
    return master_render(size <= 24, colors).resize((size, size), Image.Resampling.LANCZOS)


def make_ico(path, sizes, colors):
    # Keep each resolution as a separate transparent PNG frame.
    offset = 6 + 16 * len(sizes)
    directory = bytearray(pack('<HHH', 0, 1, len(sizes)))
    payload = bytearray()
    for size in sizes:
        frame = BytesIO()
        render(size, colors).save(frame, 'PNG')
        png = frame.getvalue()
        directory.extend(pack('<BBBBHHII', size % 256, size % 256, 0, 0, 1, 32,
                              len(png), offset + len(payload)))
        payload.extend(png)
    path.write_bytes(directory + payload)


if __name__ == '__main__':
    for name, palette in PALETTES.items():
        sizes = [16, 20, 24, 32, 40, 48, 64]
        if name == 'reisaid':
            sizes += [96, 128, 256]
            render(512, palette).save(ASSETS / 'reisaid.png')
        make_ico(ASSETS / (name + '.ico'), sizes, palette)
    strip = Image.new('RGBA', (4 * 128, 128))
    for i, palette in enumerate(PALETTES.values()):
        strip.paste(render(108, palette), (10 + 128 * i, 10))
    strip.save(ASSETS.parent / 'tray.png')

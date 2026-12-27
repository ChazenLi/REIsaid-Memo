"""Generate sculpted ceramic and backlit-crystal REIsaid Twin-Zero 00 icons."""
from functools import lru_cache
from io import BytesIO
from pathlib import Path
from struct import pack

from PIL import Image, ImageChops, ImageDraw, ImageFilter

ASSETS = Path(__file__).resolve().parents[1] / 'assets'
# (highlight_rim, light, core, dark, deep_extrusion)
PALETTES = {
    'reisaid': ('#ffd8da', '#ff8d93', '#ff3b47', '#bf132b', '#6e0618'),
    'reading': ('#dcfeff', '#7ee8ff', '#17bfff', '#006dc9', '#003b78'),
    'done': ('#d4fff1', '#68f7cb', '#00d49a', '#007870', '#00423f'),
    'warning': ('#fff8cc', '#ffd866', '#ffb014', '#c45600', '#6e2a00'),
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


def radial_glow(size, center, radius, color, max_alpha, power=1.5):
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
            a = max(0.0, 1.0 - dist) ** power * max_alpha
            buf[idx] = r
            buf[idx + 1] = gr
            buf[idx + 2] = b
            buf[idx + 3] = int(round(a * 255))
            idx += 4
    img = Image.frombytes('RGBA', (g, g), bytes(buf))
    if size != g:
        img = img.resize((size, size), Image.Resampling.BILINEAR)
    return img


def sample_cubic(p0, p1, p2, p3, steps=40):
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


def shift_mask(mask, dx, dy):
    out = Image.new('L', mask.size, 0)
    out.paste(mask, (int(round(dx)), int(round(dy))))
    return out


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
    bg = linear_gradient(
        side, (0.16, 0.04), (0.84, 0.96),
        [(0.0, '#235ec4'), (0.48, '#103273'), (1.0, '#06132e')],
    )
    bg = Image.alpha_composite(bg, radial_glow(side, (0.28, 0.16), 0.72, '#74bcff', 0.24, 1.5))

    if not tiny:
        sweep = linear_gradient(
            side, (0.0, 0.0), (0.72, 0.72),
            [(0.0, '#e6f4ff'), (0.55, '#8ec8ff'), (1.0, '#12367a')],
        )
        sweep_alpha = Image.new('L', (side, side), 0)
        ImageDraw.Draw(sweep_alpha).polygon(
            [(0, 0), (side, 0), (int(side * 0.44), int(side * 0.56)), (0, int(side * 0.76))],
            fill=26,
        )
        sweep.putalpha(sweep_alpha.filter(ImageFilter.GaussianBlur(radius=14 * scale)))
        bg = Image.alpha_composite(bg, sweep)

    tile = Image.new('L', (side, side), 0)
    ImageDraw.Draw(tile).rounded_rectangle(
        (6 * scale, 6 * scale, 250 * scale - 1, 250 * scale - 1),
        radius=56 * scale, fill=255,
    )
    bg.putalpha(tile)

    # Flush directional sapphire bezel catch-light.
    outer_rim_mask = Image.new('L', (side, side), 0)
    ImageDraw.Draw(outer_rim_mask).rounded_rectangle(
        (6.0 * scale, 6.0 * scale, 250.0 * scale - 1, 250.0 * scale - 1),
        radius=56.0 * scale, outline=255, width=int(round(2.4 * scale)),
    )
    rim_grad = linear_gradient(
        side, (0.18, 0.0), (0.82, 1.0),
        [(0.0, '#dcf1ff'), (0.38, '#6cb2f5'), (1.0, '#102857')],
    )
    rim_alpha = linear_gradient(
        side, (0.18, 0.0), (0.82, 1.0),
        [(0.0, '#b0b0b0'), (0.42, '#464646'), (1.0, '#101010')],
    ).convert('L')
    rim_grad.putalpha(ImageChops.multiply(outer_rim_mask, rim_alpha))
    bg = Image.alpha_composite(bg, rim_grad)

    ox, oy = (128.0, 128.0) if tiny else (128.0, 125.5)
    left_cmds, right_cmds = zero_geometry(tiny)
    left_mask = ring_mask(side, scale, ox, oy, *left_cmds)
    right_mask = ring_mask(side, scale, ox, oy, *right_cmds)

    if not tiny:
        combined = ImageChops.lighter(left_mask, right_mask)
        contact = Image.new('RGBA', (side, side), (2, 7, 20, 255))
        contact.putalpha(shift_mask(combined, 0, 3.0 * scale).point(lambda a: int(a * 0.58)))
        bg = Image.alpha_composite(bg, contact.filter(ImageFilter.GaussianBlur(radius=2.2 * scale)))

        ambient = Image.new('RGBA', (side, side), (2, 8, 22, 255))
        ambient.putalpha(shift_mask(combined, 0, 9.5 * scale).point(lambda a: int(a * 0.48)))
        bg = Image.alpha_composite(bg, ambient.filter(ImageFilter.GaussianBlur(radius=8.5 * scale)))

    # Assemble the sculpted matte-ceramic Left 0 once per tiny flag.
    left_layer = Image.new('RGBA', (side, side), (0, 0, 0, 0))
    if not tiny:
        left_skirt = ImageChops.subtract(shift_mask(left_mask, 0, 2.6 * scale), left_mask)
        skirt_grad = linear_gradient(side, (0.2, 0.2), (0.8, 0.9),
                                     [(0.0, '#a8c1e2'), (1.0, '#7090ba')])
        skirt_grad.putalpha(left_skirt)
        left_layer = Image.alpha_composite(left_layer, skirt_grad)

    left_face = linear_gradient(side, (0.18, 0.08), (0.82, 0.92),
                                [(0.0, '#ffffff'), (0.52, '#eef5ff'), (1.0, '#c8dcf4')])
    left_face.putalpha(left_mask)
    left_layer = Image.alpha_composite(left_layer, left_face)

    if not tiny:
        top_lip = ImageChops.subtract(left_mask, shift_mask(left_mask, 0, 1.8 * scale))
        top_alpha = ImageChops.multiply(top_lip.filter(ImageFilter.GaussianBlur(radius=0.6 * scale)),
                                        left_mask)
        top_img = Image.new('RGBA', (side, side), (255, 255, 255, 255))
        top_img.putalpha(top_alpha.point(lambda a: int(a * 0.90)))
        left_layer = Image.alpha_composite(left_layer, top_img)
    else:
        lip = ImageChops.subtract(left_mask, shift_mask(left_mask, 0, 1.8 * scale))
        lip_img = Image.new('RGBA', (side, side), (255, 255, 255, 255))
        lip_img.putalpha(lip.point(lambda a: int(a * 0.75)))
        left_layer = Image.alpha_composite(left_layer, lip_img)

    return bg, left_layer, right_mask


@lru_cache(maxsize=8)
def master_render(tiny, colors):
    scale = 4
    side = 256 * scale
    rim_col, light, core, dark, deep = colors
    bg, left_layer, right_mask = base_canvas(tiny)
    canvas = bg.copy()

    if not tiny:
        r, g, b = hex_rgb(core)
        spill = Image.new('RGBA', (side, side), (r, g, b, 255))
        spill.putalpha(shift_mask(right_mask, 0, 2.0 * scale).point(lambda a: int(a * 0.44)))
        canvas = Image.alpha_composite(canvas, spill.filter(ImageFilter.GaussianBlur(radius=11 * scale)))

    canvas = Image.alpha_composite(canvas, left_layer)

    if not tiny:
        right_skirt = ImageChops.subtract(shift_mask(right_mask, 0, 2.6 * scale), right_mask)
        r_skirt_img = Image.new('RGBA', (side, side), (*hex_rgb(deep), 255))
        r_skirt_img.putalpha(right_skirt)
        canvas = Image.alpha_composite(canvas, r_skirt_img)

    right_face = linear_gradient(side, (0.20, 0.10), (0.80, 0.90),
                                 [(0.0, light), (0.42, core), (1.0, dark)])
    if not tiny:
        right_face = Image.alpha_composite(
            right_face, radial_glow(side, (0.64, 0.44), 0.24, light, 0.42, 1.4))
        eroded = right_mask.filter(ImageFilter.MinFilter(size=5))
        edge_band = ImageChops.subtract(right_mask, eroded).filter(
            ImageFilter.GaussianBlur(radius=1.5 * scale))
        edge_shade = Image.new('RGBA', (side, side), (*hex_rgb(deep), 255))
        edge_shade.putalpha(edge_band.point(lambda a: int(a * 0.32)))
        right_face = Image.alpha_composite(right_face, edge_shade)

    right_face.putalpha(right_mask)
    canvas = Image.alpha_composite(canvas, right_face)

    if not tiny:
        r_top_lip = ImageChops.subtract(right_mask, shift_mask(right_mask, 0, 1.6 * scale))
        r_alpha = ImageChops.multiply(
            r_top_lip.filter(ImageFilter.GaussianBlur(radius=0.65 * scale)), right_mask)
        r_lip_img = Image.new('RGBA', (side, side), (*hex_rgb(rim_col), 255))
        r_lip_img.putalpha(r_alpha.point(lambda a: int(a * 0.62)))
        canvas = Image.alpha_composite(canvas, r_lip_img)
    else:
        r_lip = ImageChops.subtract(right_mask, shift_mask(right_mask, 0, 1.8 * scale))
        r_lip_img = Image.new('RGBA', (side, side), (255, 255, 255, 255))
        r_lip_img.putalpha(r_lip.point(lambda a: int(a * 0.45)))
        canvas = Image.alpha_composite(canvas, r_lip_img)

    return canvas


def render(size, colors):
    # Use thicker walls at <= 24 px so the twin zeroes stay crisp in the tray.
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

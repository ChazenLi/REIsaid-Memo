"""Generate REIsaid entry-plug icons with Python 3 and Pillow."""
from io import BytesIO
from pathlib import Path
from struct import pack

from PIL import Image, ImageDraw

ASSETS = Path(__file__).resolve().parents[1] / 'assets'
PALETTES = {
    'reisaid': ('#ff8080', '#ff373c', '#ab0f29'),
    'reading': ('#a6faff', '#17bfff', '#006cca'),
    'done': ('#9bffe0', '#00d69c', '#007777'),
    'warning': ('#fff293', '#ffb514', '#cc5400'),
}


def render(size, colors):
    # Draw in plug coordinates before placing it on the diagonal of the tile.
    scale = 4
    side = 256 * scale
    tiny = size <= 32
    light, core, dark = colors
    ink = '#071832'
    base = Image.new('RGBA', (side, side))
    draw = ImageDraw.Draw(base)

    def box(a, b, c, d):
        return a*scale, b*scale, c*scale-1, d*scale-1

    def rect(a, b, c, d, fill, r=0):
        draw.rounded_rectangle(box(a, b, c, d), radius=r*scale, fill=fill)

    def poly(points, fill):
        draw.polygon([(x*scale, y*scale) for x, y in points], fill)

    rect(0, 0, 256, 256, '#102955', 54)
    tile = base.getchannel('A')
    poly([(0,0),(256,0),(0,256)], '#183e80')
    poly([(0,0),(172,0),(0,172)], '#2054a7')
    poly([(256,256),(256,108),(108,256)], '#0b1c3b')
    if not tiny:
        for x in [26, 43, 60]:
            poly([(x,48),(x+12,26),(x+22,26),(x+10,48)], '#8bd8ff')
        for x in [182, 199, 216]:
            poly([(x,230),(x+12,208),(x+22,208),(x+10,230)], '#376299')
    base.putalpha(tile)

    # A stepped locking collar, continuous white cylinder and graphite end cap.
    plug = Image.new('RGBA', (320*scale, 320*scale))
    draw = ImageDraw.Draw(plug)
    rect(15, 132, 58, 188, ink, 8)
    rect(18, 136, 47, 184, '#9db9d9', 5)
    rect(18, 140, 48, 155, '#eefaff', 4)
    rect(28, 122, 63, 198, ink, 6)
    rect(32, 126, 46, 194, '#b5d3ef', 3)
    rect(32, 129, 46, 153, '#ffffff', 2)
    rect(53, 121, 283, 199, ink, 11)
    rect(218, 121, 303, 199, ink, 36)
    rect(222, 126, 298, 194, '#4c6b8d', 33)
    rect(227, 132, 294, 189, '#14233b', 28)
    rect(229, 137, 289, 150, '#6b8bb0', 6)
    rect(56, 126, 270, 194, '#88aace', 6)
    rect(56, 127, 270, 184, '#c7dcef', 5)
    rect(56, 129, 270, 171, '#f5fbff', 4)
    rect(56, 138, 270, 150, '#ffffff')
    rect(56, 126, 69, 194, '#8bb2d4', 2)
    rect(56, 137, 69, 163, '#eaf7ff')
    if not tiny:
        rect(74, 126, 78, 194, '#55769b')
        rect(83, 126, 88, 194, '#92b2ce')
        rect(192, 126, 195, 194, '#7294b9')
        rect(203, 126, 206, 194, '#7294b9')
        # Stencilled twin zeroes, no dependency on installed fonts.
        for x in [105, 141]:
            rect(x, 136, x+30, 178, ink, 8)
            rect(x+9, 144, x+21, 170, '#ecf6ff', 3)
        rect(99, 184, 177, 187, '#6184a6')
        rect(95, 113, 151, 126, ink, 5)
        rect(103, 116, 143, 120, '#8db6dd')
        rect(129, 194, 185, 204, ink, 4)
        rect(140, 197, 176, 200, '#6593bf')
    # The status band widens for notification-area sizes.
    start = 170 if tiny else 214
    rect(start-4, 121, 265, 199, ink, 4)
    rect(start, 124, 261, 196, dark, 3)
    rect(start, 126, 261, 181, core, 2)
    rect(start, 135, 261, 146, light)
    if not tiny:
        rect(249, 124, 253, 196, ink)
        rect(261, 127, 272, 193, '#a0c2df')
        rect(261, 134, 272, 167, '#f8feff')
        rect(220, 152, 244, 169, ink, 3)
        rect(224, 156, 240, 161, '#ffeeae')
    plug = plug.rotate(45, Image.Resampling.BICUBIC)
    base.alpha_composite(plug, (-32*scale, -32*scale))
    return base.resize((size, size), Image.Resampling.LANCZOS)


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
    strip = Image.new('RGBA', (4*128, 128))
    for i, palette in enumerate(PALETTES.values()):
        strip.paste(render(108, palette), (10+128*i, 10))
    strip.save(ASSETS.parent / 'tray.png')

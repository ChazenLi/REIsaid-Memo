"""Regenerate the REIsaid app and tray icons with Python 3 and Pillow."""
from io import BytesIO
from pathlib import Path
from struct import pack

from PIL import Image, ImageDraw

ASSETS = Path(__file__).resolve().parents[1] / 'assets'
PALETTES = {
    'reisaid': ('#ff9c72', '#ff353a', '#aa002b'),
    'reading': ('#f1ffff', '#3bdcff', '#007adf'),
    'done': ('#e1fff1', '#24f6b0', '#008477'),
    'warning': ('#fff2a8', '#ffbd23', '#e46c00'),
}


def render(size, colors):
    # Render small sizes separately: a larger lens and fewer seams survive at 16 px.
    scale = 4
    side = 256 * scale
    small = size <= 32
    image = Image.new('RGBA', (side, side))
    draw = ImageDraw.Draw(image)

    def box(x, y, w, h):
        return (x * scale, y * scale, w * scale - 1, h * scale - 1)

    def plate(points, color):
        draw.polygon([(x * scale, y * scale) for x, y in points], color)

    def lens(radius, fill):
        draw.ellipse(box(128-radius, cy-radius, 128+radius, cy+radius), fill)

    def band(radius, width, start, end, fill):
        draw.arc(box(128-radius, cy-radius, 128+radius, cy+radius), start, end,
                 fill, width=width * scale)

    cy = 128 if small else 120
    sky, navy, shell = '#9de8ff', '#051837', '#134fa6'
    draw.rounded_rectangle(box(0, 0, 256, 256), radius=56*scale, fill=shell)
    silhouette = image.getchannel('A')
    plate([(0, 0), (256, 0), (256, 77), (128, 123), (0, 77)], '#2171d3')
    plate([(0, cy+31), (128, cy+78), (256, cy+31), (256, 256), (0, 256)], '#0a3376')
    for sign in (1, -1):
        def wing(points, color):
            plate([(128+sign*(x-128), cy+y) for x, y in points], color)
        wing([(0,-57), (82,-19), (82,40), (0,17)], navy)
        wing([(0,-46), (66,-16), (66,25), (0,6)], '#f1fcff')
        wing([(0,-8), (66,10), (66,25), (0,6)], '#91ccf1')
        if not small:
            wing([(0,58),(49,75),(78,118),(68,118),(44,84),(0,70)], '#3070bb')
            wing([(44,-120),(77,-76),(70,-70),(30,-120)], '#0d4594')
    image.putalpha(silhouette)
    lens(97 if small else 93, navy)
    if small:
        lens(85, sky)
        lens(66, navy)
    else:
        for start, end in [(202,338), (22,72), (108,158)]:
            band(88, 9, start, end, sky)
        for start in (347,167):
            band(87, 12, start, start+26, '#ffffff')
        lens(70, '#406dac')
        lens(66, '#06132a')
        band(61, 3, 202, 318, '#a7caff')
        # Pair of inset zeroes on the chin plate.
        for x in [107,131]:
            draw.rounded_rectangle(box(x,213,x+18,235), radius=6*scale,
                                   outline='#c2edff', width=4*scale)
    light, core, shade = colors
    lens(55 if small else 51, shade)
    if small:
        lens(52, core)
    else:
        draw.ellipse(box(80,cy-49,176,cy+39), core)
        band(47, 5, 196, 336, light)
        band(45, 3, 40, 113, light)
    glint = 12 if small else 9
    draw.ellipse(box(110-glint,cy-20-glint,110+glint,cy-20+glint), '#fff9ee')
    return image.resize((size, size), Image.Resampling.LANCZOS)


def make_ico(path, sizes, colors):
    # PNG frames preserve per-pixel transparency and the hand-tuned small variants.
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

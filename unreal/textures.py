import math
import random
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFont, ImageOps, ImageFilter

project = Path(__file__).resolve().parent
assets = project.parent / 'assets'
output = project / 'Intermediate/FightClub'


def harbor():
    image = Image.open(assets / 'harbor.jpg').convert('RGB').resize((4096, 1024))
    sky = ImageOps.colorize(image.convert('L'), '#080e18', '#92b5bf', '#172937', midpoint=110)
    sky = Image.blend(sky, image, .14).filter(ImageFilter.GaussianBlur(2.2))
    water = ImageOps.flip(sky).resize((4096, 512))
    water = Image.blend(water, Image.new('RGB', water.size, '#08141b'), .55)
    panorama = Image.new('RGB', (4096, 1536))
    panorama.paste(sky)
    for row in range(512):
        shift = int(7 * math.sin(row * 2.3) + 4 * math.sin(row * .51))
        panorama.paste(water.crop((0, row, 4096, row + 1)), (shift, 1024 + row))
    panorama.save(output / 'T_Harbor.tga')


def ring():
    stone = ImageOps.fit(Image.open(assets / 'stone.jpg').convert('L'), (2048, 2048))
    mat = ImageOps.colorize(stone, '#10171a', '#39434a')
    draw = ImageDraw.Draw(mat, 'RGBA')
    center = 1024
    for radius, width, alpha in [(776, 6, 170), (754, 2, 90), (193, 3, 70)]:
        draw.ellipse((center-radius, center-radius, center+radius, center+radius), outline=(230, 223, 202, alpha), width=width)
    for side, color in [(-1, '#84c7da'), (1, '#ee9e64')]:
        column = center + side * 144
        draw.line((column, 963, column, 1085), fill=color, width=8)
        start = 154 if side < 0 else -26
        draw.arc((265, 265, 1783, 1783), start, start+52, fill=color, width=12)
    font = ImageFont.truetype(str(assets / 'Jost.ttf'), 84)
    font.set_variation_by_axes([500])
    pen = 1024 - (sum(font.getlength(letter) for letter in 'COMBATE') + 6 * 58) / 2
    for letter in 'COMBATE':
        draw.text((pen, 459), letter, fill=(231, 226, 214, 148), font=font, anchor='lm')
        pen += font.getlength(letter) + 58
    fade = Image.radial_gradient('L').resize(mat.size).point(lambda value: min(255, max(0, (value-196)*5)))
    mat.paste((8, 10, 12), mask=fade)
    mat.save(output / 'T_Ring.tga')


def tatami():
    size, repeat_mm, ribs, lanes = 1024, 200, 96, 8
    rng = random.Random(1706)
    depth = bytearray(size*size)
    grain = bytearray(size*size)
    for y in range(size):
        phase = (y+.5)*ribs/size
        for x in range(size):
            across = (x+.5)*lanes/size
            lane = int(across)
            u = across-lane
            seam = math.exp(-((u-.5)/.46)**16)
            wander = .042*math.sin(math.tau*(5*across+phase*4/ribs)) + .02*math.sin(math.tau*(13*across-phase*7/ribs))
            row = phase+.5*(lane%2)+wander+.20*(u-.5)**2
            rib = (.5-.5*math.cos(math.tau*row))**1.6
            noise = rng.uniform(-1, 1)
            i = y*size+x
            depth[i] = round(255*(.14+.64*rib*seam+.63*(1-seam)+.032*noise))
            grain[i] = round(128+37*noise+9*math.sin(math.tau*(across+phase*9/ribs)))
    field = Image.frombytes('L', (size, size), bytes(depth))

    def gradient(x, y):
        a, b = ImageChops.offset(field, -x, -y), ImageChops.offset(field, x, y)
        return ImageChops.subtract(a, b, scale=4*repeat_mm/(.32*size), offset=128)

    emboss = Image.merge('RGBA', (field, gradient(1, 0), gradient(0, 1), Image.frombytes('L', field.size, bytes(grain))))
    emboss.save(output / 'T_Tatami.tga')


def dojo():
    rng = random.Random(31)
    wall = Image.new('RGB', (2048, 2048), '#e2dac4')
    draw = ImageDraw.Draw(wall, 'RGBA')
    draw.ellipse((949, 212, 1099, 498), '#b54a35')
    for layer, ink in enumerate(('#a1aca5', '#677f81', '#344e57', '#172f39')):
        points = []
        for x in range(0, 2049, 8):
            y = 466 + layer*123 + 88*math.sin(.005*x + layer*3) + 29*math.sin(.021*x + layer)
            points.append((x, y + rng.randrange(-15, 16)))
        draw.polygon(points + [(2048, 1024), (0, 1024)], ink)
    for y in range(1024, 1536):
        shade = int(24*math.exp(-min(y-1024, 1535-y)/26))
        draw.line((0, y, 2048, y), (38-shade, 57-shade, 69-shade))
    for x in range(2048):
        shade = int(30*math.exp(-min(x, 2047-x)/37))
        draw.line((x, 1024, x, 1535), (0, 0, 0, shade*5))
    draw.rectangle((0, 1536, 2047, 2047), '#aa7046')
    for y in range(1536, 2048):
        draw.line([(x, y+4*math.sin(.01*x+y*.04)) for x in range(0, 2049, 16)],
                  (58, 24, 11, rng.randrange(65)), rng.randrange(1, 4))
    wall.save(output / 'T_Dojo.tga')


if __name__ == '__main__':
    atlas = Image.new('RGBA', (2048, 1024), 'white')
    atlas.putalpha(Image.open(assets / 'type.png'))
    atlas.save(output / 'T_Overlay.tga')
    tatami()
    dojo()
    ring()
    harbor()

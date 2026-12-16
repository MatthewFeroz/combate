import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont, ImageOps, ImageFilter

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
    font = ImageFont.truetype(str(assets / 'Poppins-BlackItalic.ttf'), 110)
    draw.text((1024, 459), 'FIGHT CLUB', fill=(231, 226, 214, 148), font=font, anchor='mm')
    fade = Image.radial_gradient('L').resize(mat.size).point(lambda value: min(255, max(0, (value-196)*5)))
    mat.paste((8, 10, 12), mask=fade)
    mat.save(output / 'T_Ring.tga')


if __name__ == '__main__':
    atlas = Image.new('RGBA', (2048, 1024), 'white')
    atlas.putalpha(Image.open(assets / 'type.png'))
    atlas.save(output / 'T_Overlay.tga')
    ring()
    harbor()

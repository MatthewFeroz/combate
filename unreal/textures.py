import math
import random
from pathlib import Path

from PIL import Image, ImageDraw

project = Path(__file__).resolve().parent
assets = project.parent / 'assets'
output = project / 'Intermediate/FightClub'


def dojo():
    rng = random.Random(31)
    mat = Image.new('RGB', (2048, 2048), '#283842')
    draw = ImageDraw.Draw(mat, 'RGBA')
    for radius, color in [(722, '#d9d1b8'), (710, '#263844'), (704, '#92a7a6')]:
        draw.ellipse((1024-radius, 1024-radius, 1024+radius, 1024+radius), fill=color)
    for y in range(-1, 13):
        for x in range(-1, 13, 2):
            left, top = round((x+y%2)*2048/12), round(y*2048/12)
            draw.rectangle((left, top, left+341, top+170), (255, 252, 235, rng.randrange(10)))
            for d, ink in [(0, (8, 16, 20, 92)), (2, (255, 255, 245, 44))]:
                draw.line((left+d, top+170, left+d, top+d, left+341, top+d), ink, 2)
    for y in range(0, 2048, 4):
        draw.line((0, y, 2048, y), (20, 30, 32, 9))
    mat.save(output / 'T_Tatami.tga')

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
    dojo()

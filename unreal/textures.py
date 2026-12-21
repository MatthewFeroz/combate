import math
import random
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFont, ImageOps, ImageFilter

project = Path(__file__).resolve().parent
assets = project.parent / 'assets'
output = project / 'Intermediate/FightClub'


def _smooth_noise_2d(h, w, gh, gw, seed):
    rng = np.random.default_rng(seed)
    grid = rng.random((gh, gw), dtype=np.float32)
    y = np.linspace(0, gh, h, endpoint=False, dtype=np.float32)
    x = np.linspace(0, gw, w, endpoint=False, dtype=np.float32)
    yi = np.floor(y).astype(np.int32)
    xi = np.floor(x).astype(np.int32)
    yf = y - yi
    xf = x - xi
    yf = yf * yf * (3.0 - 2.0 * yf)
    xf = xf * xf * (3.0 - 2.0 * xf)
    y0 = yi % gh
    y1 = (yi + 1) % gh
    x0 = xi % gw
    x1 = (xi + 1) % gw
    v00 = grid[y0[:, None], x0[None, :]]
    v10 = grid[y0[:, None], x1[None, :]]
    v01 = grid[y1[:, None], x0[None, :]]
    v11 = grid[y1[:, None], x1[None, :]]
    top = v00 * (1.0 - xf[None, :]) + v10 * xf[None, :]
    bot = v01 * (1.0 - xf[None, :]) + v11 * xf[None, :]
    return top * (1.0 - yf[:, None]) + bot * yf[:, None]


def _fbm_2d(h, w, base_gh, base_gw, octaves, seed):
    acc = np.zeros((h, w), dtype=np.float32)
    amp = 0.5
    total = 0.0
    for o in range(octaves):
        acc += amp * _smooth_noise_2d(h, w, base_gh << o, base_gw << o, seed + o * 131)
        total += amp
        amp *= 0.5
    return acc / total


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


def _find_cjk_font(size):
    candidates = [
        ('/System/Library/Fonts/Supplemental/Songti.ttc', 2),
        ('/System/Library/Fonts/Supplemental/Songti.ttc', 0),
        ('/System/Library/Fonts/Hiragino Sans GB.ttc', 1),
        ('/System/Library/Fonts/Hiragino Sans GB.ttc', 0),
        ('/System/Library/Fonts/Supplemental/AppleMyungjo.ttf', 0),
    ]
    for path, index in candidates:
        if Path(path).is_file():
            try:
                return ImageFont.truetype(path, size, index=index)
            except Exception:
                try:
                    return ImageFont.truetype(path, size)
                except Exception:
                    continue
    return ImageFont.truetype(str(assets / 'Poppins-Black.ttf'), size)


def dojo():
    """Generate T_Dojo.tga: Museum-grade sumi-e mural, calligraphy scrolls, Combate crest plaque,
    wainscot panels, kawara roof tiles, zen raked gravel, and taiko/plaster textures."""
    W, H = 2048, 2048
    atlas = np.zeros((H, W, 3), dtype=np.float32)

    # --- 1. TOP HALF (Y=0..1024): Sumi-e Misty Mountain & Vermilion Sun Mural ---
    mh, mw = 1024, 2048
    paper = _fbm_2d(mh, mw, 16, 32, 4, 41)
    fine = _fbm_2d(mh, mw, 64, 128, 3, 73)
    # Warm ivory aged washi base with subtle top-to-bottom tea warmth and paper fiber
    yy = np.linspace(0.0, 1.0, mh, dtype=np.float32)[:, None]
    xx = np.linspace(0.0, 1.0, mw, dtype=np.float32)[None, :]
    vignette = 1.0 - 0.11 * ((xx - 0.5) * 2.0) ** 2 - 0.08 * np.maximum(0.0, 0.25 - yy) * 4.0
    base_col = np.zeros((mh, mw, 3), dtype=np.float32)
    base_col[:, :, 0] = (0.88 - 0.05 * yy + 0.045 * (paper - 0.5) + 0.025 * (fine - 0.5)) * vignette
    base_col[:, :, 1] = (0.84 - 0.05 * yy + 0.040 * (paper - 0.5) + 0.022 * (fine - 0.5)) * vignette
    base_col[:, :, 2] = (0.74 - 0.04 * yy + 0.032 * (paper - 0.5) + 0.018 * (fine - 0.5)) * vignette

    # Soft misty cloud wisps in upper sky
    mist_band = np.exp(-((yy - 0.26) / 0.15) ** 2) * (0.4 + 0.6 * paper)
    base_col += mist_band[:, :, None] * np.array([0.04, 0.035, 0.025], dtype=np.float32)

    # Vermilion-crimson rising sun (world mural is ~720cm wide x 224cm tall => aspect 3.214;
    # atlas is 2048x1024 => aspect 2.0. To appear perfectly circular on mural, rx/ry = 2.0/3.214 = 0.622!)
    sun_cx, sun_cy = 1024.0, 295.0
    sun_ry = 148.0
    sun_rx = sun_ry * 0.622
    dy_s = (np.arange(mh, dtype=np.float32)[:, None] - sun_cy) / sun_ry
    dx_s = (np.arange(mw, dtype=np.float32)[None, :] - sun_cx) / sun_rx
    dist_s = np.sqrt(dx_s * dx_s + dy_s * dy_s)
    # Soft woodblock pigment texture + gentle edge bleed
    sun_mask = np.clip((1.0 - dist_s) * 26.0, 0.0, 1.0)
    sun_halo = np.exp(-np.maximum(0.0, dist_s - 0.85) ** 2 * 3.5) * 0.14
    sun_col = np.array([0.74, 0.23, 0.16], dtype=np.float32) * (0.90 + 0.18 * paper[:, :, None])
    base_col = base_col * (1.0 - sun_halo[:, :, None] * 0.25) + sun_halo[:, :, None] * np.array([0.85, 0.42, 0.26], dtype=np.float32)
    base_col = base_col * (1.0 - sun_mask[:, :, None] * 0.92) + sun_col * (sun_mask[:, :, None] * 0.92)

    # 5 layered atmospheric sumi-e mountain ranges with valley mist fading between layers
    xs = np.linspace(0.0, 1.0, mw, dtype=np.float32)
    y_grid = np.arange(mh, dtype=np.float32)[:, None]
    layers = [
        # (base_y, amp, seed, top_rgb, mist_rgb, mist_height, pine_strength)
        (430.0, 115.0, 101, np.array([0.56, 0.61, 0.60]), np.array([0.82, 0.79, 0.72]), 135.0, 0.0),
        (525.0, 110.0, 202, np.array([0.38, 0.46, 0.49]), np.array([0.75, 0.74, 0.69]), 130.0, 0.0),
        (635.0, 100.0, 303, np.array([0.23, 0.32, 0.37]), np.array([0.62, 0.65, 0.64]), 120.0, 0.35),
        (745.0,  90.0, 404, np.array([0.14, 0.22, 0.27]), np.array([0.42, 0.48, 0.50]), 110.0, 0.65),
        (855.0,  75.0, 505, np.array([0.08, 0.14, 0.18]), np.array([0.16, 0.22, 0.26]),  95.0, 0.95),
    ]
    for idx, (by, amp, seed, col_top, col_mist, mist_h, pine) in enumerate(layers):
        rng_l = np.random.default_rng(seed)
        ridge = np.full(mw, by, dtype=np.float32)
        # Smooth organic mountain harmonics
        for freq, weight in [(1.0, 0.45), (2.0, 0.30), (3.5, 0.18), (6.0, 0.10), (11.0, 0.05), (21.0, 0.025)]:
            phase = rng_l.uniform(0.0, math.tau)
            ridge -= amp * weight * np.sin(math.tau * freq * xs + phase)
        # Center dip slightly behind sun for dramatic framing on far layers
        if idx < 2:
            ridge += 42.0 * np.exp(-((xs - 0.5) / 0.16) ** 2)
        else:
            # Framing peaks rising toward left and right edges
            ridge -= 55.0 * ((xs - 0.5) * 2.0) ** 2
        if pine > 0.0:
            # Fine stylized ink pine silhouettes along ridge crests
            pine_h = (np.maximum(0.0, np.sin(xs * 210.0 + idx * 3.1) * np.sin(xs * 57.0 + idx)) ** 2) * (14.0 * pine)
            ridge -= pine_h
        depth_below = y_grid - ridge[None, :]
        mask = np.clip((depth_below + 2.5) * 0.45, 0.0, 1.0)
        # Ink-wash shading: crisp dark crest softening into atmospheric mist down the slope
        wash = np.clip(depth_below / mist_h, 0.0, 1.0)
        brush = 0.88 + 0.24 * paper
        layer_col = col_top[None, None, :] * (1.0 - wash[:, :, None] * 0.68) + col_mist[None, None, :] * (wash[:, :, None] * 0.68)
        layer_col *= brush[:, :, None]
        # Subtle mist band rising over the lower part of each mountain
        fog = np.clip(1.0 - np.abs(depth_below - mist_h * 0.85) / (mist_h * 0.65), 0.0, 1.0) ** 2
        fog *= (0.32 if idx < 4 else 0.10) * (0.55 + 0.45 * paper)
        layer_col = layer_col * (1.0 - fog[:, :, None]) + np.array([0.85, 0.82, 0.75])[None, None, :] * fog[:, :, None]
        base_col = base_col * (1.0 - mask[:, :, None]) + layer_col * mask[:, :, None]

    # Subtle sumi-e ink frame border on left/right edges of mural
    edge_fade = np.clip(np.minimum(xx, 1.0 - xx) * 35.0, 0.72, 1.0)
    base_col *= edge_fade[:, :, None]
    atlas[0:1024, 0:2048] = np.clip(base_col, 0.0, 1.0)

    # --- 2. LOWER-LEFT (X=0..512, Y=1024..1536): Tailored Indigo-Slate Dojo Wainscot ---
    wh, ww = 512, 512
    w_noise = _fbm_2d(wh, ww, 16, 16, 4, 88)
    w_fine = _fbm_2d(wh, ww, 64, 64, 2, 99)
    wx = np.linspace(0.0, 1.0, ww, dtype=np.float32)[None, :]
    wy = np.linspace(0.0, 1.0, wh, dtype=np.float32)[:, None]
    # Vertical architectural cedar/indigo slats (16 slats per tile)
    slat_u = (wx * 16.0) % 1.0
    slat_groove = np.exp(-((np.minimum(slat_u, 1.0 - slat_u)) / 0.055) ** 2)
    slat_id = np.floor(wx * 16.0)
    slat_var = 0.94 + 0.12 * ((np.sin(slat_id * 12.9898) * 43758.5453) % 1.0)
    top_ao = 1.0 - 0.30 * np.exp(-wy / 0.06) - 0.25 * np.exp(-(1.0 - wy) / 0.06)
    wain = np.zeros((wh, ww, 3), dtype=np.float32)
    wain[:, :, 0] = (0.115 + 0.025 * (w_noise - 0.5) + 0.015 * (w_fine - 0.5)) * slat_var * top_ao * (1.0 - 0.55 * slat_groove)
    wain[:, :, 1] = (0.165 + 0.030 * (w_noise - 0.5) + 0.015 * (w_fine - 0.5)) * slat_var * top_ao * (1.0 - 0.55 * slat_groove)
    wain[:, :, 2] = (0.205 + 0.035 * (w_noise - 0.5) + 0.015 * (w_fine - 0.5)) * slat_var * top_ao * (1.0 - 0.55 * slat_groove)
    atlas[1024:1536, 0:512] = np.clip(wain, 0.0, 1.0)

    # --- 3. LOWER-MID-LEFT (X=512..1024, Y=1024..1536): Traditional Kawara Clay Roof Tiles ---
    th, tw = 512, 512
    t_noise = _fbm_2d(th, tw, 16, 16, 4, 211)
    tx = np.linspace(0.0, 8.0, tw, dtype=np.float32)[None, :]
    ty = np.linspace(0.0, 8.0, th, dtype=np.float32)[:, None]
    col_wave = 0.5 + 0.5 * np.cos(math.tau * tx)
    row_f = ty % 1.0
    row_step = np.clip(row_f / 0.14, 0.0, 1.0)
    row_shade = (0.58 + 0.42 * row_step) * (0.80 + 0.20 * (1.0 - row_f))
    ridge_hi = np.exp(-((tx % 1.0 - 0.5) / 0.18) ** 2) * 0.08
    tile = np.zeros((th, tw, 3), dtype=np.float32)
    lum = (0.10 + 0.08 * col_wave + ridge_hi) * row_shade * (0.85 + 0.30 * t_noise)
    tile[:, :, 0] = lum * 0.90
    tile[:, :, 1] = lum * 0.97
    tile[:, :, 2] = lum * 1.12
    atlas[1024:1536, 512:1024] = np.clip(tile, 0.0, 1.0)

    # --- 4. BOTTOM-LEFT (X=0..1024, Y=1536..2048): Raked Zen Gravel & Stone ---
    gh, gw = 512, 1024
    g_noise = _fbm_2d(gh, gw, 32, 64, 4, 313)
    g_speck = _smooth_noise_2d(gh, gw, 256, 512, 317)
    gy = np.linspace(0.0, 26.0, gh, dtype=np.float32)[:, None]
    gx = np.linspace(0.0, 2.0, gw, dtype=np.float32)[None, :]
    rake = 0.5 + 0.5 * np.sin(math.tau * (gy + 0.25 * np.sin(math.tau * gx)))
    gravel_lum = (0.34 + 0.11 * rake + 0.09 * (g_noise - 0.5) + 0.10 * (g_speck - 0.5))
    gravel = np.stack([gravel_lum * 0.98, gravel_lum * 0.96, gravel_lum * 0.92], axis=-1)
    atlas[1536:2048, 0:1024] = np.clip(gravel, 0.0, 1.0)

    # --- 5. BOTTOM-RIGHT (X=1024..2048, Y=1536..2048): Taiko Drumhead & Warm Dojo Plaster ---
    # X=1024..1536: Taiko stretched hide drumhead (circular)
    dh, dw = 512, 512
    d_noise = _fbm_2d(dh, dw, 16, 16, 4, 409)
    dx_d = np.linspace(-1.0, 1.0, dw, dtype=np.float32)[None, :]
    dy_d = np.linspace(-1.0, 1.0, dh, dtype=np.float32)[:, None]
    dr = np.sqrt(dx_d * dx_d + dy_d * dy_d)
    drum = np.zeros((dh, dw, 3), dtype=np.float32)
    drum[:, :, 0] = 0.84 - 0.12 * dr * dr + 0.06 * (d_noise - 0.5)
    drum[:, :, 1] = 0.77 - 0.14 * dr * dr + 0.05 * (d_noise - 0.5)
    drum[:, :, 2] = 0.62 - 0.14 * dr * dr + 0.04 * (d_noise - 0.5)
    # Dark crimson-ink ceremonial outer ring & subtle center target on drumhead
    ring1 = np.exp(-((dr - 0.72) / 0.035) ** 2)
    ring2 = np.exp(-((dr - 0.22) / 0.025) ** 2) * 0.55
    ink_m = np.clip(ring1 + ring2, 0.0, 1.0)
    drum = drum * (1.0 - ink_m[:, :, None] * 0.85) + np.array([0.16, 0.06, 0.05])[None, None, :] * (ink_m[:, :, None] * 0.85)
    atlas[1536:2048, 1024:1536] = np.clip(drum, 0.0, 1.0)

    # X=1536..2048: Warm earthen Kyoto plaster (shikkui) & dark stone plinth
    ph, pw = 512, 512
    p_noise = _fbm_2d(ph, pw, 12, 12, 4, 521)
    p_fine = _fbm_2d(ph, pw, 64, 64, 2, 523)
    plaster = np.zeros((ph, pw, 3), dtype=np.float32)
    plaster[:, :, 0] = 0.74 + 0.08 * (p_noise - 0.5) + 0.03 * (p_fine - 0.5)
    plaster[:, :, 1] = 0.70 + 0.07 * (p_noise - 0.5) + 0.03 * (p_fine - 0.5)
    plaster[:, :, 2] = 0.62 + 0.06 * (p_noise - 0.5) + 0.03 * (p_fine - 0.5)
    atlas[1536:2048, 1536:2048] = np.clip(plaster, 0.0, 1.0)

    img = Image.fromarray((np.clip(atlas, 0.0, 1.0) * 255.0).astype(np.uint8), 'RGB')
    draw = ImageDraw.Draw(img, 'RGBA')

    # --- 6. LOWER-RIGHT (X=1024..2048, Y=1024..1536): Twin Calligraphy Scrolls + Combate Crest Plaque ---
    # Left scroll: X=1024..1310, Y=1024..1536 -> Kanji '武' (Martial)
    # Right scroll: X=1310..1596, Y=1024..1536 -> Kanji '道' (Way)
    cjk_font = _find_cjk_font(170)
    for idx, (sx0, sx1, char) in enumerate([(1024, 1310, '武'), (1310, 1596, '道')]):
        sy0, sy1 = 1024, 1536
        # Dark slate-indigo silk brocade outer mount
        draw.rectangle((sx0, sy0, sx1, sy1), fill='#1a242c')
        # Subtle gold silk inner border
        draw.rectangle((sx0 + 18, sy0 + 48, sx1 - 18, sy1 - 48), fill='#2c3940', outline='#c9a15a', width=3)
        # Warm handmade washi parchment inner field
        px0, py0, px1, py1 = sx0 + 30, sy0 + 72, sx1 - 30, sy1 - 72
        draw.rectangle((px0, py0, px1, py1), fill='#e3d8bf', outline='#a68245', width=2)
        # Subtle paper texture tint lines
        for row_y in range(py0 + 6, py1 - 6, 8):
            draw.line((px0 + 4, row_y, px1 - 4, row_y), fill=(165, 145, 110, 18), width=1)
        # Bold sumi ink kanji centered
        cx = (px0 + px1) // 2
        cy = (py0 + py1) // 2 - 14
        draw.text((cx + 2, cy + 2), char, fill=(38, 34, 30, 80), font=cjk_font, anchor='mm')
        draw.text((cx, cy), char, fill=(22, 20, 18, 245), font=cjk_font, anchor='mm')
        # Traditional vermilion square artist seal (hanko)
        hx, hy = px0 + 40, py1 - 52
        draw.rectangle((hx, hy, hx + 28, hy + 28), fill='#b83828', outline='#8c2216', width=2)
        draw.line((hx + 7, hy + 7, hx + 21, hy + 7), fill='#f2e6cf', width=2)
        draw.line((hx + 14, hy + 7, hx + 14, hy + 21), fill='#f2e6cf', width=2)
        draw.line((hx + 7, hy + 15, hx + 21, hy + 15), fill='#f2e6cf', width=2)

    # Combate Crest Plaque (Gaku): X=1596..2048, Y=1024..1536
    gx0, gy0, gx1, gy1 = 1596, 1024, 2048, 1536
    draw.rectangle((gx0, gy0, gx1, gy1), fill='#11191d')
    draw.rectangle((gx0 + 16, gy0 + 16, gx1 - 16, gy1 - 16), fill='#192429', outline='#d7aa5d', width=5)
    draw.rectangle((gx0 + 28, gy0 + 28, gx1 - 28, gy1 - 28), outline='#7a5e32', width=2)
    # Render Combate emblem ('C' ring + angled slash from Combate.svg) centered in plaque
    gcx, gcy = (gx0 + gx1) // 2, gy0 + 205
    outer_r, inner_r = 112, 60
    # Draw bold gold C arc (open on the right: 35° to 325°)
    draw.pieslice((gcx - outer_r, gcy - outer_r, gcx + outer_r, gcy + outer_r), 34, 326, fill='#ebad58')
    draw.pieslice((gcx - outer_r + 6, gcy - outer_r + 6, gcx + outer_r - 6, gcy + outer_r - 6), 36, 324, fill='#ffda94')
    draw.ellipse((gcx - inner_r, gcy - inner_r, gcx + inner_r, gcy + inner_r), fill='#192429')
    # Signature ivory diagonal slash bar across the opening
    slash = [(gcx + 14, gcy - 16), (gcx + 124, gcy - 16), (gcx + 100, gcy + 16), (gcx - 10, gcy + 16)]
    draw.polygon(slash, fill='#f7f0df')
    # 'COMBATE' gold lettering underneath
    title_font = ImageFont.truetype(str(assets / 'Jost.ttf'), 56)
    try:
        title_font.set_variation_by_axes([600])
    except Exception:
        pass
    word = 'COMBATE'
    spacing = 14
    total_w = sum(title_font.getlength(ch) for ch in word) + spacing * (len(word) - 1)
    pen_x = gcx - total_w * 0.5
    for ch in word:
        draw.text((pen_x, gy1 - 92), ch, fill='#f0c97e', font=title_font, anchor='lm')
        pen_x += title_font.getlength(ch) + spacing

    img.save(output / 'T_Dojo.tga')


def dojo_wood():
    """Generate seamless 2048x2048 Hinoki/Cedar planked wood diffuse (T_DojoWood.tga)
    and matching tangent-space normal map (T_DojoWoodN.tga)."""
    W, H = 2048, 2048
    planks_x = 10
    planks_y = 2
    px = np.linspace(0.0, planks_x, W, endpoint=False, dtype=np.float32)[None, :]
    py = np.linspace(0.0, planks_y, H, endpoint=False, dtype=np.float32)[:, None]

    col_id = np.floor(px).astype(np.int32)
    # Stagger plank end-joints per column
    stagger = ((col_id * 37 % 10) / 10.0).astype(np.float32)
    py_s = (py + stagger) % planks_y
    row_id = np.floor(py_s).astype(np.int32)
    plank_hash = ((col_id * 73 + row_id * 193) % 97) / 97.0

    u_local = px - col_id
    v_local = py_s - row_id

    # Multi-scale anisotropic wood grain stretched along V (length of plank)
    macro = _fbm_2d(H, W, 8, 64, 4, 601)
    grain_warp = _fbm_2d(H, W, 16, 48, 3, 607)
    fine_pore = _fbm_2d(H, W, 32, 256, 3, 613)

    # Cathedral growth rings per plank
    ring_phase = (u_local * 7.5 + 1.8 * grain_warp + plank_hash * 11.0 + 0.35 * np.sin(v_local * math.tau * 1.0 + plank_hash * 6.0))
    rings = 0.5 + 0.5 * np.sin(ring_phase * math.tau)
    rings = rings ** 1.35

    # Plank seams (crisp V-bevel along X edges and subtle butt-joints along Y)
    edge_x = np.minimum(u_local, 1.0 - u_local)
    edge_y = np.minimum(v_local, 1.0 - v_local)
    seam_x = np.exp(-((edge_x / 0.022) ** 2))
    seam_y = np.exp(-((edge_y / 0.005) ** 2))
    seam = np.maximum(seam_x, seam_y * 0.85)

    # Warm rich Japanese cedar / keyaki tone (vertex color can darken for structural beams)
    tone = (0.76 + 0.24 * plank_hash) * (0.86 + 0.20 * rings + 0.14 * (macro - 0.5) + 0.10 * (fine_pore - 0.5))
    tone *= (1.0 - 0.62 * seam)
    rgb = np.zeros((H, W, 3), dtype=np.float32)
    rgb[:, :, 0] = np.clip(tone * 0.66, 0.0, 1.0)
    rgb[:, :, 1] = np.clip(tone * 0.44, 0.0, 1.0)
    rgb[:, :, 2] = np.clip(tone * 0.27, 0.0, 1.0)
    Image.fromarray((rgb * 255.0).astype(np.uint8), 'RGB').save(output / 'T_DojoWood.tga')

    # Height field -> crisp tangent-space normal map
    height = (1.0 - 0.82 * seam) + 0.07 * rings + 0.05 * fine_pore
    dx = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * 4.5
    dy = (np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * 4.5
    nz = np.ones_like(dx)
    inv_len = 1.0 / np.sqrt(dx * dx + dy * dy + nz * nz)
    nx = (-dx * inv_len) * 0.5 + 0.5
    ny = (-dy * inv_len) * 0.5 + 0.5
    nz = (nz * inv_len) * 0.5 + 0.5
    normal_rgb = np.stack([nx, ny, nz], axis=-1)
    Image.fromarray((np.clip(normal_rgb, 0.0, 1.0) * 255.0).astype(np.uint8), 'RGB').save(output / 'T_DojoWoodN.tga')


def dojo_washi():
    """Generate 1024x1024 seamless handmade kozo washi paper texture for backlit shoji & lanterns."""
    S = 1024
    cloud = _fbm_2d(S, S, 8, 8, 4, 701)
    fiber_h = _fbm_2d(S, S, 96, 16, 3, 709)
    fiber_v = _fbm_2d(S, S, 16, 96, 3, 719)
    speck = _smooth_noise_2d(S, S, 192, 192, 727)

    # Organic handmade paper variation: bright glowing ivory-cream with soft kozo fibers
    lum = 0.84 + 0.12 * (cloud - 0.5) + 0.07 * (fiber_h - 0.5) + 0.07 * (fiber_v - 0.5) + 0.05 * (speck - 0.5)
    # Subtle warm paper warmth
    rgb = np.stack([
        np.clip(lum * 1.02, 0.0, 1.0),
        np.clip(lum * 0.97, 0.0, 1.0),
        np.clip(lum * 0.88, 0.0, 1.0),
    ], axis=-1)
    Image.fromarray((rgb * 255.0).astype(np.uint8), 'RGB').save(output / 'T_DojoWashi.tga')


def dojo_sky():
    """Generate 4096x1536 360-degree atmospheric Japanese twilight/dusk mountain sky panorama."""
    W, H = 4096, 1536
    u = np.linspace(0.0, 1.0, W, endpoint=False, dtype=np.float32)[None, :]
    v = np.linspace(0.0, 1.0, H, dtype=np.float32)[:, None]  # 0=zenith, 0.64=horizon, 1=nadir

    horizon_v = 0.64
    elev = np.clip((horizon_v - v) / horizon_v, 0.0, 1.0)  # 0 at horizon, 1 at zenith
    below = np.clip((v - horizon_v) / (1.0 - horizon_v), 0.0, 1.0)

    # Sun/sunset glow azimuth aligned with directional Key light (~yaw 59 -> coming from -X,-Y => azimuth ~0.62)
    az_dist = np.cos((u - 0.62) * math.tau)  # +1 toward warm sunset glow, -1 toward cool moonlit indigo
    warmth = np.clip(az_dist * 0.5 + 0.5, 0.0, 1.0) ** 1.6

    # Sky gradient: deep twilight indigo zenith -> slate steel blue -> misty warm amber horizon
    zenith = np.array([0.028, 0.048, 0.095], dtype=np.float32)[None, None, :]
    mid_sky = np.array([0.085, 0.145, 0.225], dtype=np.float32)[None, None, :]
    hor_cool = np.array([0.23, 0.29, 0.36], dtype=np.float32)[None, None, :]
    hor_warm = np.array([0.74, 0.44, 0.24], dtype=np.float32)[None, None, :]
    horizon_col = hor_cool * (1.0 - warmth[:, :, None]) + hor_warm * warmth[:, :, None]

    # Smooth blend zenith -> mid -> horizon
    t_mid = np.clip(elev / 0.42, 0.0, 1.0) ** 0.75
    t_top = np.clip((elev - 0.22) / 0.78, 0.0, 1.0) ** 0.90
    sky = horizon_col * (1.0 - t_mid[:, :, None]) + mid_sky * t_mid[:, :, None]
    sky = sky * (1.0 - t_top[:, :, None]) + zenith * t_top[:, :, None]

    # Below horizon: dark misty mountain valley floor so no hard seam
    nadir = np.array([0.030, 0.042, 0.058], dtype=np.float32)[None, None, :]
    below_blend = np.clip(below * 2.4, 0.0, 1.0) ** 0.7
    sky = sky * (1.0 - below_blend[:, :, None]) + nadir * below_blend[:, :, None]

    # Soft wispy dusk clouds painted across the mid-sky
    clouds = _fbm_2d(H, W, 10, 28, 4, 811)
    cloud_band = np.exp(-((elev - 0.18) / 0.16) ** 2) * np.clip((clouds - 0.46) * 2.6, 0.0, 1.0)
    cloud_col = (np.array([0.16, 0.21, 0.29]) * (1.0 - warmth[:, :, None]) +
                 np.array([0.85, 0.53, 0.34]) * warmth[:, :, None])
    sky = sky * (1.0 - cloud_band[:, :, None] * 0.45) + cloud_col * (cloud_band[:, :, None] * 0.45)

    # Subtle stars high in the deep indigo zenith
    rng = np.random.default_rng(823)
    star_u = rng.integers(0, W, size=900)
    star_v = rng.integers(20, int(H * 0.38), size=900)
    star_b = rng.uniform(0.18, 0.65, size=900).astype(np.float32) * (1.0 - star_v / (H * 0.40))
    for su, sv, sb in zip(star_u, star_v, star_b):
        sky[sv, su] += np.array([sb * 0.92, sb * 0.95, sb], dtype=np.float32)

    # Subtle crescent-moon soft atmospheric halo on the cool side (u ~ 0.12, elev ~ 0.30)
    du_m = np.minimum(np.abs(u - 0.12), 1.0 - np.abs(u - 0.12)) * 2.6
    dv_m = (v - 0.43)
    dm = np.sqrt(du_m * du_m + dv_m * dv_m)
    moon_halo = np.exp(-(dm / 0.085) ** 2) * 0.24
    moon_disk = np.clip((0.014 - dm) * 450.0, 0.0, 1.0) * 0.85
    sky += moon_halo[:, :, None] * np.array([0.45, 0.58, 0.78]) + moon_disk[:, :, None] * np.array([0.92, 0.95, 1.0])

    # 3 distant layered Japanese mountain ranges wrapping seamlessly 360° around the horizon
    xs = u[0]
    y_px = np.arange(H, dtype=np.float32)[:, None]
    hor_px = horizon_v * H
    mt_layers = [
        (hor_px - 95.0,  62.0, 901, np.array([0.14, 0.19, 0.26]), 0.65),
        (hor_px - 42.0,  46.0, 907, np.array([0.08, 0.12, 0.17]), 0.45),
        (hor_px +  8.0,  34.0, 919, np.array([0.042, 0.062, 0.088]), 0.20),
    ]
    for idx, (by, amp, seed, col, mist_amt) in enumerate(mt_layers):
        rng_m = np.random.default_rng(seed)
        ridge = np.full(W, by, dtype=np.float32)
        for freq, wt in [(2, 0.42), (3, 0.28), (5, 0.18), (9, 0.10), (17, 0.05), (31, 0.025)]:
            ph = rng_m.uniform(0.0, math.tau)
            ridge -= amp * wt * np.sin(math.tau * freq * xs + ph)
        # Signature distant volcanic peak (Mt. Fuji silhouette) on the far horizon at u=0.02
        if idx == 0:
            du_f = np.minimum(np.abs(xs - 0.02), 1.0 - np.abs(xs - 0.02))
            ridge -= 105.0 * np.exp(-((du_f / 0.036) ** 1.6))
        below_r = y_px - ridge[None, :]
        mask = np.clip((below_r + 1.5) * 0.5, 0.0, 1.0)
        # Atmospheric valley mist near base of each distant range
        mist = np.exp(-np.maximum(0.0, below_r) / 65.0) * mist_amt
        m_col = col[None, None, :] * (1.0 - mist[:, :, None] * 0.45) + horizon_col * (mist[:, :, None] * 0.35)
        sky = sky * (1.0 - mask[:, :, None]) + m_col * mask[:, :, None]

    Image.fromarray((np.clip(sky, 0.0, 1.0) * 255.0).astype(np.uint8), 'RGB').save(output / 'T_DojoSky.tga')


if __name__ == '__main__':
    output.mkdir(parents=True, exist_ok=True)
    atlas = Image.new('RGBA', (2048, 1024), 'white')
    atlas.putalpha(Image.open(assets / 'type.png'))
    atlas.save(output / 'T_Overlay.tga')
    tatami()
    dojo()
    dojo_wood()
    dojo_washi()
    dojo_sky()
    ring()
    harbor()

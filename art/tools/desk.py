"""Extract eight transparent classroom sprites from two green-screen 2×2 sheets."""
import argparse
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

STATES = "专注书写 托腮思考 开心 得意 震惊 焦急流汗 崩溃 趴桌睡觉".split()
NAMES = 'DeepSeek GLM Qwen MiniMax MiMo HY41 Kimi Coze Ling ERNIE LongCat Step SenseNova Sage'.split()


def key(crop, role):
    rgb = np.array(crop.convert('RGB'), dtype=float)
    r, g, b = rgb.transpose(2, 0, 1)
    rb = np.maximum(r, b)
    e = g - rb
    amplification = 1.4
    if role in ('LongCat', 'Step'):
        # Guard green costume details, but remove the muted green below the desk.
        near = np.asarray(Image.fromarray((e > 142).astype('uint8')).filter(ImageFilter.MaxFilter(9))) > 0
        lower = np.indices(g.shape)[0] >= 325
        clean = lower | (role == 'Step')
        near |= clean & (e > 5)
        a = np.where(near, np.clip((207 - e) / 188, 0, 1), 1)
        gap = lower & (e > 12)
        strength = np.minimum(e * 1.95, g - 60)
        a[gap] = np.minimum(a[gap], np.clip((130 - strength[gap]) / 112, 0, 1))
        g[near] = np.minimum(g[near], (.46 * r + .54 * b + 4)[near])
    elif role in ('SenseNova', 'Sage'):
        a = np.clip((202 - e) / 185, 0, 1)
        g[:] = np.minimum(g, rb + 6)
        amplification = 1.42
    elif role in ('Kimi', 'Coze'):
        a = np.clip((213 - e) / 201, 0, 1)
        g[:] = np.minimum(g, .43 * r + .57 * b + 6)
        amplification = 1.35
    elif role in ('MiMo', 'HY41'):
        a = np.clip((205 - e) / 186, 0, 1)
        g[:] = np.minimum(g, rb + 2)
        amplification = 1.35
    elif role in ('Ling', 'ERNIE'):
        a = np.clip((220 - e) / 196, 0, 1)
        g[:] = np.where(e > 24, np.minimum(g, (r + b) / 2 + 9), g)
        amplification = 1.65
    else:
        hi, span = (205, 190) if role == 'MiniMax' else (200, 185)
        a = np.clip((hi - e) / span, 0, 1)
        g[:] = np.minimum(g, .43 * r + .57 * b + 5)
    rgb *= np.minimum(amplification, 1 / np.maximum(.01, a))[:, :, None]
    rgb[a == 0] = 0
    if role in ('LongCat', 'Step'):
        g[clean] = np.minimum(g[clean], np.maximum(r, b)[clean] + 3)
    return Image.fromarray(np.dstack((rgb, a * 255)).clip(0, 255).astype('uint8'))


def tiles(role, first, second):
    for sheet, source in enumerate([first, second]):
        with Image.open(source) as image:
            if role == 'DeepSeek':
                if image.width != image.height:
                    raise ValueError('DeepSeek requires square source sheets.')
            elif image.size != (832, 1248):
                raise ValueError('Expected sheets of 832 × 1248 px.')
            w, h = image.width // 2, image.height // 2
            for slot in range(4):
                x, y = slot % 2 * w, slot // 2 * h
                chip = key(image.crop((x, y, x + w, y + h)), role)
                tile = Image.new('RGBA', (448, 624))
                if role == 'DeepSeek':
                    tile.paste(chip.resize((624, 624), Image.Resampling.LANCZOS), (-88, 0))
                elif role in ('GLM', 'Qwen', 'MiniMax'):
                    chip = chip.crop(chip.getbbox())
                    s = 1.02 if role == 'MiniMax' else min(624 / h, 424 / chip.width, 600 / chip.height)
                    baseline = 606 if role == 'MiniMax' else 608
                    scaled = (round(s * chip.width), round(s * chip.height))
                    chip = chip.resize(scaled, Image.Resampling.LANCZOS)
                    tile.paste(chip, ((448 - chip.width) // 2, baseline - chip.height))
                else:
                    tile.paste(chip, (7 if role == 'HY41' and sheet else 16, 0))
                n = sheet * 4 + slot
                yield f'{n + 1:02d}_{STATES[n]}.png', tile


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('role', choices=NAMES)
    ap.add_argument('first', type=Path)
    ap.add_argument('second', type=Path)
    ap.add_argument('--out', required=True, type=Path)
    args = ap.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    for name, tile in tiles(args.role, args.first, args.second):
        tile.save(args.out / name)
        print(name, tile.getbbox())


if __name__ == '__main__':
    main()


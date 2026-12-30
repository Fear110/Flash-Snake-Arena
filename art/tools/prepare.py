"""Prepare cutouts and transparent circular avatars from the published campus images."""
from pathlib import Path
import argparse
import json
import numpy as np
from PIL import Image, ImageFilter, ImageChops, ImageDraw

ART = Path(__file__).resolve().parents[1]
CROPS = json.loads((ART / 'tools/crops.json').read_text(encoding='utf8'))


def cutout(source):
    # White eyes and clothing must remain opaque. Only prune very faint alpha.
    with Image.open(source) as im:
        rgba = np.array(im.convert('RGBA'))
        alpha = rgba[:, :, 3]
        peak = np.asarray(im.getchannel('A').filter(ImageFilter.MaxFilter(3)))
        rgba[(alpha <= 8) | ((alpha <= 13) & (peak <= 13))] = 0
    marked = Image.fromarray(rgba)
    x0, y0, x1, y1 = marked.getchannel('A').getbbox()
    rect = (x0 - 2, y0 - 2, x1 + 2, y1 + 2)
    return marked.crop(rect), rect


def circle(size):
    matte = Image.new('L', (size * 4, size * 4))
    ImageDraw.Draw(matte).ellipse((0, 0, size * 4 - 1, size * 4 - 1), fill=255)
    return matte.resize((size, size), Image.Resampling.LANCZOS)


def make(key, info, dst, size):
    src = ART / info.get('expression', 'portraits/' + key + '.png')
    box = info['box']
    if 'intro_crop' in info:
        portrait, rect = cutout(src)
        if list(rect) != info['intro_crop']:
            raise ValueError('Portrait changed, update crops.json for ' + key)
        box = tuple(v - rect[i % 2] for i, v in enumerate(box))
        portrait.save(dst / 'intro' / (key + '.png'))
        small, _ = cutout(ART / 'chibi' / (key + '.png'))
        small.save(dst / 'intro' / (key + '_chibi.png'))
    else:
        portrait = Image.open(src).convert('RGBA')
    avatar = portrait.crop(box).resize((size, size), Image.Resampling.LANCZOS)
    avatar.putalpha(ImageChops.multiply(avatar.getchannel('A'), circle(size)))
    avatar.save(dst / 'avatars' / (key + '.png'))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', required=True, type=Path)
    ap.add_argument('--size', type=int, default=256)
    args = ap.parse_args()
    if not 16 <= args.size <= 4096:
        ap.error('Use an avatar size from 16 to 4096.')
    for folder in ('avatars', 'intro'):
        (args.out / folder).mkdir(exist_ok=True, parents=True)
    for key, info in CROPS.items():
        make(key, info, args.out, args.size)
    print('Prepared', len(CROPS), 'avatar images')


if __name__ == '__main__':
    main()


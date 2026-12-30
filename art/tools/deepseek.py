"""Recover six standing poses from two white-background portraits and two paired sheets."""
import argparse
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter
import numpy as np


def cut(src, matte, threshold, width):
    mask = np.array(matte)
    bg = mask == 128
    edge = np.asarray(Image.fromarray(np.uint8(bg) * 255).filter(ImageFilter.MaxFilter(3))) > 0
    d = 255 - src.min(2)
    alpha = np.where(edge, np.clip((d - threshold) / width, 0, 1), 1)
    alpha[bg] = 0
    rgb = 255 - (255 - src) / np.maximum(alpha[..., None], .01)
    return Image.fromarray(np.uint8(np.clip(np.dstack((rgb, alpha * 255)), 0, 255)))


def full(im, h, bottom=1496):
    im = im.crop(im.getbbox())
    im = im.resize((round(im.width * h / im.height), h), Image.Resampling.LANCZOS)
    out = Image.new('RGBA', (1024, 1536))
    out.paste(im, ((1024 - im.width) // 2, bottom - h))
    return out


def joyful(src, first):
    rgb = np.array(src, dtype=float)
    m = Image.fromarray(np.uint8(255 - rgb.min(2) < 14) * 255).copy()
    pts = [(0,0),(371,188),(175,502),(212,475),(237,477),(269,459),(278,475),(366,476),
           (276,580),(314,558),(302,802),(573,444),(576,240),(583,264),(431,38)]
    if first:
        pts += [(551,437),(467,705),(468,714),(469,725),(470,736),(471,744),
                (321,386),(762,475),(276,419),(365,206),(374,193)]
    else:
        pts += [(276,419),(334,459),(720,508),(365,206),(374,193),(294,524)]
    for p in pts:
        if m.getpixel(p) == 255:
            ImageDraw.floodfill(m, p, 128)
    return full(cut(rgb, m, 19, 120), 1464)


def surprise(src, first):
    mask = Image.new('L', src.size)
    ImageDraw.Draw(mask).polygon([(0,0),(412,0),(412,463),(470,510),(468,630),
                                  (407,765),(407,1248),(0,1248)], 255)
    if first:
        pts = [(103,784),(54,458),(46,510),(84,497),(112,580),(377,551),(408,565),(145,280),
               (141,343),(309,344),(313,369),(225,155),(87,439),(69,490),(30,529),(134,570),
               (145,568),(433,546),(312,363),(309,342),(119,389)]
    else:
        pts = [(522,396),(714,395),(731,471),(712,509),(634,748),(536,518),
               (579,204),(530,520),(714,386),(713,467)]
    rgb = np.array(src).astype(float)
    rgb[np.array(mask) != (255 if first else 0)] = 255
    m = Image.fromarray(np.uint8(255 - rgb.min(2) < 37) * 255).copy()
    for p in [(0, 0)] + pts:
        if m.getpixel(p) == 255:
            ImageDraw.floodfill(m, p, 128)
    im = cut(rgb, m, 30, 134)
    if first:
        def shift(y):
            return -64 * max(0, (724 - y) / 500) ** 1.4
        rows = [((0, y, 832, y + 8), (shift(y), y, shift(y + 8), y + 8,
                                      832 + shift(y + 8), y + 8, 832 + shift(y), y))
                for y in range(0, 1248, 8)]
        im = im.transform(src.size, Image.Transform.MESH, rows, Image.Resampling.BICUBIC)
    return full(im, 1456 if first else 1370)


def quiet(src, first):
    i = int(not first)
    rgb = np.array(src.crop((416*i, 0, 416*i + 416, 1248))).astype(float)
    d = 255 - rgb.min(2)
    m = Image.fromarray((d < 21).astype('uint8')).copy()
    ImageDraw.floodfill(m, (0, 0), 2)
    for y, x in zip(*np.where((d < 5) & (np.indices(d.shape)[0] < 900))):
        white = (x < 104 or x > 337 or (x < 141 and 565 < y < 640)
                 or (x < 142 and 240 < y < 355) or (x > 292 and 280 < y < 350)
                 or (first and 305 < x < 332 and 460 < y < 524) or (y > 716 and x < 129) or y < 140)
        p = (int(x), int(y))
        if white and x % 3 == y % 3 == 0 and m.getpixel(p) == 1:
            ImageDraw.floodfill(m, p, 2)
    bg = np.array(m) == 2
    near = np.array(Image.fromarray(bg.astype('uint8')).filter(ImageFilter.MaxFilter(3))) > 0
    alpha = np.where(bg, 0, np.where(near, np.minimum(1, d/147), 1))
    rgb = 255 - (255 - rgb) / np.maximum(.01, alpha[:, :, None])
    return full(Image.fromarray(np.clip(np.dstack([rgb, alpha * 255]), 0, 255).astype('uint8')), 1455)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('images', nargs=4, type=Path, help='cheer, proud, surprised + upset, thinking + sleepy')
    ap.add_argument('--out', type=Path, required=True)
    args = ap.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    names = '欢呼 得意 震惊 崩溃 沉思 犯困'.split()
    for n, (source, fn) in enumerate(zip((0, 1, 2, 2, 3, 3), (joyful, joyful, surprise, surprise, quiet, quiet))):
        with Image.open(args.images[source]) as sheet:
            im = fn(sheet.convert('RGB'), n % 2 == 0)
        im.save(args.out / f'{n+2:02d}_{names[n]}.png')


if __name__ == '__main__':
    main()


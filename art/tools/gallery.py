"""Build overview sheets from local transparent layers with a supplied CJK font."""
import argparse
import json
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ART = Path(__file__).resolve().parents[1]
CAST = ART.parent / 'characters'
DATA = json.loads((ART / 'tools/crops.json').read_text('utf-8'))
NAMES = dict(SenseNova='商汤', DeepSeek='DeepSeek', Coze='豆包', Qwen='千问', GLM='智谱',
             ERNIE='文心', MiniMax='MiniMax', HY41='混元', Ling='百灵', MiMo='小米',
             LongCat='龙猫', Step='阶跃', Kimi='Kimi', Sage='书生', Astra='Astra',
             Terra='Terra', Sol='Sol', Gemini='Gemini', Claude='Haiku')
INK = '#143955'
PAPER = '#f9f5ec'
MINT = '#95e3d8'


def paste(canvas, file, xy, size):
    with Image.open(file) as image:
        image = image.convert('RGBA')
        image = image.crop(image.getbbox())
        image.thumbnail(size, Image.Resampling.LANCZOS)
        canvas.paste(image, (round(xy[0] - image.width/2), round(xy[1] - image.height/2)), image)


def sheet(font_path, dest, model=False):
    def font(size):
        return ImageFont.truetype(font_path, size)
    keys = [k for k in DATA if not model or 'voxel' in DATA[k]]
    cols, step = (6, 280) if model else (5, 352)
    span = cols * 294
    canvas = Image.new('RGB', (span, 124 + step * ((len(keys)+cols-1)//cols) + 18), '#10263b')
    d = ImageDraw.Draw(canvas)
    title = '角色模型' if model else '校园立绘'
    desc = '17 组队长与跟班  +  Gemini' if model else '14 位国内选手   /   5 款海外角色造型'
    d.text((28, 25), '闪擂  /  ' + title, font=font(44), fill=PAPER)
    d.text((span-27, 78), desc, font=font(23), fill=MINT, anchor='rs')
    for i, key in enumerate(keys):
        x, y = 18 + i%cols*294, 124 + i//cols*step
        d.rounded_rectangle((x, y, x+260, y+step-18), 16, fill='#e2f1f4' if i%2 else '#f2f0e9')
        if model:
            paste(canvas, CAST/key/'angle.png', (x+130,y+111), (246,191))
        else:
            paste(canvas, ART/'portraits'/(key+'.png'), (x+103,y+150), (184,276))
            d.ellipse((x+174,y+18,x+242,y+86), fill='#fdfaf2', outline='#82a7b7', width=2)
            paste(canvas, ART/'avatars'/(key+'.png'), (x+208,y+52), (64,64))
            chibi = ART/'chibi'/(key+'.png')
            if chibi.is_file():
                paste(canvas, chibi, (x+207,y+231), (102,110))
        d.text((x+130,y+step-46), NAMES[DATA[key]['name']], font=font(23), fill=INK, anchor='mm')
    if not model:
        x, y = 18+294*4, 124+3*352
        d.rounded_rectangle((x,y,x+260,y+step-18), 16, outline='#417185', width=2)
        d.text((x+24,y+27), '课桌表情', font=font(26), fill=MINT)
        d.text((x+24,y+71), '14 人 × 8 种动作', font=font(18), fill=PAPER)
        for j, name in enumerate(('01', '08')):
            src = next((ART/'expressions/flash_deepseek_v2/desk').glob(name+'_*.png'))
            paste(canvas, src, (x+70+j*120,y+206), (110,171))
    canvas.save(dest, quality=90, subsampling=0)


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('--font', required=True, help='Path of a CJK font file')
    ap.add_argument('--out', type=Path, required=True)
    args = ap.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    sheet(args.font, args.out/'portraits.jpg')
    sheet(args.font, args.out/'characters.jpg', model=True)


"""Align the original Astra face art with the campus uniform portrait."""
import argparse
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ART = Path(__file__).resolve().parents[1]
base = Image.open(ART / 'portraits/flash_astra_v2.png').convert('RGBA')
base=base.crop(base.getbbox());base=base.resize((1100,round(base.height*1100/base.width)),Image.Resampling.LANCZOS).crop((0,0,1100,866))
def pose(key, classic):
 im=base.copy()
 ref=Image.open(classic/(key+'.png')).convert('RGBA').crop((217,36,630,527))
 # 同一个角色已有的上游造型差分，用双眼位置对齐，留出原 JK 的头发、脸部外轮廓、发卡和手。
 if key=='震惊':cx,cy,dx,dy,rot,sx,sy=217,305,595,199,.149,.923,.838
 else:cx,cy,dx,dy,rot,sx,sy=215,329,596,204,-.058,.920,.912
 co,si=math.cos(rot),math.sin(rot)
 mat=co/sx,si/sx,cx-(co*dx+si*dy)/sx,-si/sy,co/sy,cy+(si*dx-co*dy)/sy
 face=ref.transform(im.size,Image.Transform.AFFINE,mat,Image.Resampling.BICUBIC)
 reg=[(498,165),(521,143),(553,141),(595,157),(615,175),(655,170),(674,202),(671,238),(659,247),(642,262),(628,279),(586,297),(553,274),(532,251),(523,223),(501,208)]
 mask=Image.new('L',im.size)
 ImageDraw.Draw(mask).polygon(reg,255)
 mask=mask.filter(ImageFilter.GaussianBlur(4.4))
 face=face.filter(ImageFilter.GaussianBlur(.64))
 if key=='震惊':
  y,x=np.ogrid[:im.height,:im.width]
  m=np.uint8(np.clip((222+(x-560)*.31-y)/54,0,1)*np.clip((y-137-(x-560)*.31)/38,0,1)*98)
  face.paste('#6074a3',(0,0,*im.size),Image.fromarray(m))
 im.paste(face,(0,0),mask)
 return im


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('classic', type=Path, help='Directory containing 震惊.png and 开心.png')
    ap.add_argument('--out', type=Path, required=True)
    args = ap.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    base.save(args.out / '常态.png')
    for name in ('震惊', '开心'):
        pose(name, args.classic).save(args.out / (name + '.png'))


if __name__ == '__main__':
    main()

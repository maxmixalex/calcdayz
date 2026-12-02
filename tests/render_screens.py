#!/usr/bin/env python3
"""Convert renderer integration test PPM captures to PNG and review sheets."""
import argparse
from pathlib import Path
from PIL import Image, ImageDraw

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('directory',type=Path)
args=parser.parse_args()
for path in sorted(args.directory.glob('*.ppm')):
    Image.open(path).save(path.with_suffix('.png'))
for viewport in ['320x240','384x216','320x528']:
    for suffix,names in [
        ('review',['title','coast','town','interior','inventory','craft','perks','map','character']),
        ('actions-review',['equipment','actions','locked-character','breach-ready','breach-active','battle-map','entities','projectile','battle-royale'])]:
        pictures=[(name,Image.open(args.directory/(viewport+'-'+name+'.png'))) for name in names]
        w,h=pictures[0][1].size
        sheet=Image.new('RGB',(3*w,3*(h+20)),(12,16,14));d=ImageDraw.Draw(sheet)
        for i,(name,im) in enumerate(pictures):
            x=(i%3)*w;y=(i//3)*(h+20);d.text((x+5,y+5),name,fill=(230,228,202));sheet.paste(im,(x,y+20))
        sheet.save(args.directory/(viewport+'-'+suffix+'.png'))
print('Converted captures and created six viewport review sheets')

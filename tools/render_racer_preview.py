"""Create a contact sheet from the real LVGL host-test snapshots."""
from pathlib import Path
from PIL import Image, ImageDraw
ROOT=Path(__file__).resolve().parents[1]
names=['select','select-offroad','driving','paused','crashed','long-result']
sheet=Image.new('RGB',(720,688),(15,24,28));draw=ImageDraw.Draw(sheet)
for i,name in enumerate(names):
    im=Image.open(ROOT/f'build/host/{name}.ppm')
    assert im.size==(240,320)
    sheet.paste(im,((i%3)*240,(i//3)*344+24))
    draw.text(((i%3)*240+8,(i//3)*344+6),name,fill='white')
sheet.save(ROOT/'build/host/screens.png')
print('Real LVGL preview: build/host/screens.png')
names=['home-0','home-1','home-2','home-3','menu','app-2','slots-result','gomoku',
       'app-5','dice-result','flash-front','flash-back','app-8','pomo-rest','clock','alarm']
sheet=Image.new('RGB',(960,1376),(15,24,28));draw=ImageDraw.Draw(sheet)
for i,name in enumerate(names):
    im=Image.open(ROOT/f'build/host/suite-{name}.ppm')
    assert im.size==(240,320)
    sheet.paste(im,((i%4)*240,(i//4)*344+24))
    draw.text(((i%4)*240+8,(i//4)*344+6),name,fill='white')
sheet.save(ROOT/'build/host/suite-screens.png')
print('Suite LVGL preview: build/host/suite-screens.png')

names=['network-menu','network-10','network-11','network-12','network-13','network-14','network-blufi','home-online']
sheet=Image.new('RGB',(960,688),(15,24,28));draw=ImageDraw.Draw(sheet)
for i,name in enumerate(names):
    im=Image.open(ROOT/f'build/host/suite-{name}.ppm')
    sheet.paste(im,((i%4)*240,(i//4)*344+24));draw.text(((i%4)*240+8,(i//4)*344+6),name,fill='white')
sheet.save(ROOT/'build/host/network-screens.png')
print('Network LVGL preview: build/host/network-screens.png')
sheet=Image.new('RGB',(720,344),(15,24,28));draw=ImageDraw.Draw(sheet)
for i,name in enumerate(['poetry-five','poetry-seven','poetry-ci']):
    im=Image.open(ROOT/f'build/host/suite-{name}.ppm');sheet.paste(im,(i*240,24))
    draw.text((i*240+8,6),name,fill='white')
sheet.save(ROOT/'build/host/poetry-layout.png')
print('Poetry LVGL preview: build/host/poetry-layout.png')

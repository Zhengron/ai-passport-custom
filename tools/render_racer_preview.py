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

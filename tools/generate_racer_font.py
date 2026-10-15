"""Generate a reproducible 1bpp LVGL 9 font from licensed Source Han Sans SC."""
from pathlib import Path
import hashlib
import re
from PIL import Image, ImageDraw, ImageFont
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[1]
FONT = ROOT / 'assets/fonts/racer/SourceHanSansSC-Regular.otf'
source = '\n'.join((ROOT/'main'/name).read_text(encoding='utf-8')
                   for name in ['racer_app.c','suite_app.c','suite.c','flashcards.c','network_app.c','network_model.c'])
literals=''.join(re.findall(r'"((?:[^"\\]|\\.)*)"',source))
chars = sorted(set(chr(c) for c in range(32, 127)) |
               {c for c in literals if ord(c)>=128 and c.isprintable()})
cmap = TTFont(FONT).getBestCmap()
IPA_FONT = ROOT / 'assets/fonts/racer/NotoSans-Variable.ttf'
ipa_cmap = TTFont(IPA_FONT).getBestCmap()
ipa_font = ImageFont.truetype(str(IPA_FONT),16)
# Network text needs the complete supported BMP Chinese/punctuation inventory.
chars = sorted(set(chars) | {chr(c) for c in cmap if (0x4e00<=c<=0x9fff or 0x3000<=c<=0x303f or 0x2000<=c<=0x206f or 0xff00<=c<=0xffef or 0xa0<=c<=0x24f) and (chr(c).isprintable() or chr(c).isspace())})
chars = sorted(set(chars) | {chr(c) for c in ipa_cmap if 0xa0<=c<=0x36f and chr(c).isprintable()})
assert all(ord(c) in cmap or ord(c) in ipa_cmap for c in chars), 'Missing source glyph'
assert 0x10FFFF not in cmap, 'Negative coverage check failed'
font = ImageFont.truetype(str(FONT), 16)
bitmap, descriptors, codes = [], ['{0}'], []
for char in chars:
    selected = ipa_font if 0x250<=ord(char)<=0x36f or ord(char)==0x14b or ord(char) not in cmap else font
    advance = round(selected.getlength(char))
    x0, y0, x1, y1 = selected.getbbox(char, anchor='ls')
    w, h = max(0, x1-x0), max(0, y1-y0)
    im = Image.new('L', (max(1,w), max(1,h)))
    ImageDraw.Draw(im).text((-x0,-y0),char,font=selected,fill=255,anchor='ls')
    index = len(bitmap)
    bits = [1 if v >= 100 else 0 for v in im.getdata()][:w*h]
    for pos in range(0,len(bits),8):
        group = bits[pos:pos+8] + [0]*max(0,8-len(bits[pos:pos+8]))
        bitmap.append(sum(bit << (7-i) for i,bit in enumerate(group)))
    descriptors.append('{.bitmap_index=%d,.adv_w=%d,.box_w=%d,.box_h=%d,.ofs_x=%d,.ofs_y=%d}' % (index,advance*16,w,h,x0,-y1))
    codes.append(ord(char)-32)
out = '#include "lvgl.h"\nstatic const uint8_t bitmap[] = {' + ','.join(map(str,bitmap)) + '};\n'
out += 'static const lv_font_fmt_txt_glyph_dsc_t glyphs[] = {' + ',\n'.join(descriptors) + '};\n'
out += 'static const uint16_t codes[] = {' + ','.join(map(str,codes)) + '};\n'
out += '''static const lv_font_fmt_txt_cmap_t cmaps[] = {{.range_start=32,.range_length=65504,.glyph_id_start=1,.unicode_list=codes,.list_length=sizeof(codes)/sizeof(codes[0]),.type=LV_FONT_FMT_TXT_CMAP_SPARSE_TINY}};
static const lv_font_fmt_txt_dsc_t dsc = {.glyph_bitmap=bitmap,.glyph_dsc=glyphs,.cmaps=cmaps,.cmap_num=1,.bpp=1};
const lv_font_t racer_font_16 = {.get_glyph_dsc=lv_font_get_glyph_dsc_fmt_txt,.get_glyph_bitmap=lv_font_get_bitmap_fmt_txt,.line_height=21,.base_line=5,.dsc=&dsc};
'''
(ROOT/'assets/fonts/racer/racer_font_16.c').write_text(out,encoding='utf-8')
(ROOT/'assets/fonts/racer/glyphs.txt').write_text(''.join(chars),encoding='utf-8')
coverage=[0]*8192
for char in chars:
    c=ord(char);coverage[c//8] |= 1<<(c%8)
(ROOT/'main/network_glyphs.h').write_text('#pragma once\n/* Generated from the exact licensed UI font inventory. */\nstatic const unsigned char network_glyph_bits[8192]={'+','.join(map(str,coverage))+'};\n',encoding='utf-8')
print('Font coverage PASS:',len(chars),'glyphs; source SHA256',hashlib.sha256(FONT.read_bytes()).hexdigest())

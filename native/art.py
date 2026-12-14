"""Generate antialiased sprites, Inter glyphs, XKB layout and guest wallpaper data."""
import ctypes as ct
from math import cos, sin, pi
from pathlib import Path
import sys
from PIL import Image, ImageDraw, ImageFont

assets = Path(__file__).parent / 'assets'
out = Path(sys.argv[1])


def fonts():
    mask = bytearray()
    sizes = [(12, 480), (13, 620), (15, 450), (21, 620), (32, 600), (14, 560), (11, 600), (17, 580), (15, 0), (15, 1)]
    # Printable ASCII followed by the extra precomposed Latin characters used in Vietnamese.
    extra = 'ÀÁÂÃÈÉÊÌÍÒÓÔÕÙÚÝàáâãèéêìíòóôõùúýĂăĐđĨĩŨũƠơƯư'+''.join(map(chr, range(0x1ea0, 0x1efa)))
    letters = ''.join(map(chr, range(32, 127))) + extra
    with (out/'glyphs.h').open('w') as f:
        f.write('static const unsigned short extra[]={' + ','.join(str(ord(c)) for c in extra)+'};\n')
        f.write('static const struct Glyph { int start,advance,width,height,left,top; } glyphs[][%d]={\n' % len(letters))
        for size, weight in sizes:
            if weight < 2:
                mono = 'DejaVuSansMono-Bold.ttf' if weight else 'DejaVuSansMono.ttf'
                face = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/'+mono, size)
            else:
                face = ImageFont.truetype(assets/'Inter.ttf', size)
                face.set_variation_by_axes([max(size, 14), weight])
            f.write('{\n')
            for letter in letters if size < 20 else letters[:95]:
                bitmap, (x, y) = face.getmask2(letter, mode='L')
                w, h = bitmap.size
                f.write(f'{{{len(mask)},{round(face.getlength(letter)*64)},{w},{h},{x},{y}}},\n')
                mask.extend(bytes(bitmap))
            f.write('},\n')
        f.write('};\nstatic const unsigned char mask[]={\n')
        for i in range(0,len(mask),64):
            f.write(','.join(map(str,mask[i:i+64]))+',\n')
        f.write('};\n')


def icon(name):
    # All dimensions here use a 48-unit design grid.
    scale = 4
    image = Image.new('RGBA', (48*scale, 48*scale))
    d = ImageDraw.Draw(image)

    def xy(points):
        return tuple(round(p*scale) for p in points)

    def box(points, r, color):
        d.rounded_rectangle(xy(points),radius=round(r*scale),fill=color)

    def line(points, width, color):
        d.line(xy(points),fill=color,width=round(width*scale),joint='curve')

    def circle(x, y, r, color):
        d.ellipse(xy((x-r,y-r,x+r,y+r)),fill=color)

    def tile(a,b):
        gradient=Image.new('RGB', (1,2))
        gradient.putdata([a,b])
        fill=gradient.resize(image.size,Image.Resampling.BILINEAR)
        alpha=Image.new('L',image.size)
        ImageDraw.Draw(alpha).rounded_rectangle(xy((1,1,47,47)),radius=12*scale,fill=255)
        image.paste(fill,mask=alpha)
        d.rounded_rectangle(xy((1,1,47,47)),radius=12*scale,outline='#ffffff46',width=scale//2)

    if name=='apps':
        tile((167,129,255),(93,59,237))
        for x in (10,21,32):
            for y in (10,21,32):
                box((x,y,x+6,y+6),2,'white')
    elif name=='files':
        box((1,6,21,38),4,'#519cff')
        box((1,11,47,43),5,'#347de0')
        box((5,14,43,34),3,'#e8faff')
        box((1,17,47,44),5,'#65d0ff')
        box((1,20,47,44),5,'#46aff8')
        box((16,22,32,25),1.5,'#e8faff')
    elif name=='notes':
        tile((255,226,114),(255,170,43))
        box((9,10,39,40),4,'#fffef5')
        for x in (16,24,32):
            box((x-1.3,7,x+1.3,13),1.3,'#ab6b13')
        for y in (19,25,31):
            box((14,y,26 if y==31 else 34,y+2),1,'#e4b559')
    elif name=='clock':
        tile((92,154,255),(47,71,226))
        circle(24,24,18,'#fafbff')
        for i in range(12):
            circle(24+14.6*cos(i*pi/6),24+14.6*sin(i*pi/6),.85,'#7785ae')
        line((17,17,24,24,34,17),2.5,'#202843')
        line((24,24,24,36),1.5,'#ec516b')
        circle(24,24,1.9,'#ec516b')
    elif name=='memory':
        tile((60,221,195),(0,155,143))
        for i,h in enumerate((12,23,17,28)):
            box((9+8*i,37-h,14.5+8*i,37),2.5,'#d1ffed' if i%2==0 else 'white')
    elif name=='terminal':
        tile((95,100,147),(37,39,68))
        box((6,8,42,40),6,'#18192b')
        line((13,17,20,24,13,31),3,'#77ebcd')
        box((23,29,35,32),1.5,'#dcd8ff')
    elif name=='settings':
        tile((152,174,212),(73,90,130))
        for i,x in enumerate((30,17,27)):
            y=13+i*11
            box((9,y-1.5,39,y+1.5),1.5,'#ecf6ff')
            circle(x,y,5,'#394766')
            circle(x,y,3.5,'white')
    elif name=='desktop':
        line((24,32,24,39),3,'white')
        box((15,38,33,41),1.5,'white')
        box((4,8,44,35),4,'white')
        box((7,11,41,32),2,'#4d5176')
    elif name=='mark':
        for x,y,w in ((18,6,25),(11,19,25),(4,32,17)):
            d.polygon(xy((x,y,x+w,y,x+w-5,y+9,x-5,y+9)),fill='white')
    elif name=='cursor':
        shape=(5,3,38,26,24,27,32,42,24,46,16,31,5,42,5,3)
        d.polygon(xy(shape),fill='#19213b')
        line(shape,3,'white')
    elif name=='doc':
        box((7,3,41,45),5,'#dce3f0')
        for y in (15,22,29):
            box((14,y,34,y+2),1,'#768aab')
    elif name=='wifi':
        for r in (10,17,24):
            d.arc(xy((24-r,36-r,24+r,36+r)),224,316,fill='white',width=round(3.5*scale))
        circle(24,36,3,'white')
    elif name=='search':
        d.ellipse(xy((6,6,34,34)),outline='#606884',width=4*scale)
        line((30,30,43,43),4,'#606884')
    elif name=='exit':
        d.arc(xy((6,6,42,42)),305,235,fill='#b4455d',width=4*scale)
        line((24,2,24,24),4,'#b4455d')
    return image


def images():
    names=['clock','memory','notes','files','terminal','apps','settings','desktop','mark','cursor','doc','wifi','search','exit']
    with (out/'icons.h').open('w') as f:
        f.write('enum Sprite {'+','.join('IC_'+name.upper() for name in names)+'};\n')
        f.write('static const uint32_t sprites[][40*40+20*20]={\n')
        for name in names:
            source=icon(name)
            f.write('{\n')
            for size in (40,20):
                img=source.resize((size,size),Image.Resampling.LANCZOS)
                for y in range(size):
                    for x in range(size):
                        r,g,b,a=img.getpixel((x,y))
                        f.write(f'0x{a:02x}{r:02x}{g:02x}{b:02x},')
                    f.write('\n')
            f.write('},\n')
        f.write('};\n')
    with (out/'sky.rgb').open('wb') as f:
        for name in ['Nuvole-dark','Mountain','Coast']:
            with Image.open(assets/(name+'.jpg')) as im:
                assert im.size==(1024,768)
                f.write(im.convert('RGB').tobytes('raw','BGRX'))


def keymap():
    lib=ct.CDLL('libxkbcommon.so.0')
    lib.xkb_context_new.restype=lib.xkb_keymap_new_from_names.restype=ct.c_void_p
    lib.xkb_keymap_get_as_string.restype=ct.c_char_p
    context=lib.xkb_context_new(2)
    if not context:
        raise RuntimeError('xkb_context_new failed')
    layout=lib.xkb_keymap_new_from_names(ct.c_void_p(context),None,0)
    if not layout:
        raise RuntimeError('Missing XKB data. Install xkb-data.')
    (out/'keymap').write_bytes(lib.xkb_keymap_get_as_string(ct.c_void_p(layout),1)+b'\0')
    lib.xkb_keymap_unref(ct.c_void_p(layout))
    lib.xkb_context_unref(ct.c_void_p(context))


keymap()
fonts()
images()
(out/'notices').write_bytes(b'\n\n'.join((assets/name).read_bytes() for name in
    ('CREDITS.md','WinUI-MIT.txt','OFL.txt','../COPYING')))

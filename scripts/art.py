"""Indexed sunset, lighthouse, reflection and hand shaded title."""
from PIL import Image, ImageDraw
from random import Random
from font import FONT_GLYPHS

rng = Random(17)
colors = """10132f 212350 353666 525386 fff5d6 ffc047 63f6ed ff5870
423579 75488f b4588e e77988 ff996f ffb871 ffe597 282758
182048 293675 405399 5777b5 979edf ffffff""".split()
for ramp in ("174c72 128d9c 26d6c1 9affde", "933653 de4957 ff775f ffc897",
             "834622 d78021 ffbc27 fff491", "40338e 7050cc b17aff e8cfff",
             "215095 347adb 56bdff bffaff","336847 67af39 a5e544 edff94"):
    colors.extend(ramp.split())

def gba(c):
    return sum((int(c[i:i+2],16)>>3) << (5*(i//2)) for i in (0,2,4))

def emit(kind,name,data):
    print(f'static const __attribute__((aligned(4))) {kind} {name}[]={{'+','.join(map(str,data))+'};')

print("#include <stdint.h>")
emit('uint16_t','palette',map(gba,colors))
def glyph(c):
    return FONT_GLYPHS.get(c,FONT_GLYPHS[' '])[:7]
emit('uint8_t','font',[int(''.join('0' if p=='.' else '1' for p in row),2)
                       for i in range(32,128) for row in glyph(chr(i))])
im=Image.new('P',(240,160))
d=ImageDraw.Draw(im)
for y in range(160):
    col=8+y//16 if y<96 else max(16,19-(y-96)//14)
    d.line((0,y,239,y),col)
for _ in range(62):
    x,y=rng.randrange(240),rng.randrange(55)
    d.point((x,y),20)
for _ in range(30):
    x,y=rng.randrange(240),rng.randrange(40,87)
    d.rectangle((x,y,x+rng.randrange(6,47),y+1),9+y//16)
d.ellipse((155,58,201,104),14)
for y in (78,84,89,93,95):
    d.line((155,y,201,y),13)
for y in range(96,160):
    for _ in range(9):
        x=rng.randrange(240)
        d.line((x,y,x+rng.randrange(1,13),y),rng.choice([17,18,19]))
    x=178+rng.randrange(-19,15)
    d.line((x,y,x+rng.randrange(4,21),y),rng.choice([11,12,13,14]))
for base,col in [(96,9),(99,15),(103,16)]:
    for x in range(240):
        h=max(0,int((abs(x-165)-24)*0.16)+rng.randrange(4))
        if h:d.line((x,base,x,base-h),col)
d.polygon([(0,80),(26,74),(54,93),(72,107),(0,119)],0)
d.polygon([(12,83),(19,29),(29,29),(36,83)],4)
for y in (38,60):
    d.polygon([(18-(y-38)//4,y),(30+(y-38)//4,y),(32+(y-38)//4,y+10),(16-(y-38)//4,y+10)],7)
d.rectangle((17,18,31,30),0)
d.rectangle((19,20,29,27),5)
d.rectangle((21,21,26,26),4)
d.polygon([(13,18),(24,8),(35,18)],0)
d.line((24,6,24,12),0)
d.rectangle((14,29,34,32),0)
d.rectangle((21,71,26,81),0)
for x,y in [(132,76),(143,70),(118,81)]:
    d.line([(x-4,y-2),(x,y),(x+4,y-2)],0)
background=im.tobytes(); emit('uint8_t','harbor',im.tobytes())
for word,y,ramp in [('BLOCK',9,[4,14,5,31,30]),('MANIA',43,[4,25,24,23,22])]:
    mask=Image.new('1',im.size)
    m=ImageDraw.Draw(mask)
    for k,ch in enumerate(word):
        for j,row in enumerate(glyph(ch)):
            for i,p in enumerate(row):
                if p!='.':
                    x=47+k*31+i*4+(6-j)//2
                    m.rectangle((x,y+j*4,x+3,y+j*4+3),1)
    from PIL.ImageFilter import MaxFilter
    outline=mask.filter(MaxFilter(5))
    for off in range(6,-1,-1):
        im.paste(0,(0,off,240,160+off),outline)
    im.paste(2,(0,3,240,163),mask)
    for x in range(240):
        for j in range(28):
            if mask.getpixel((x,y+j)):
                d.point((x,y+j),21 if not mask.getpixel((x,y+j-1)) else ramp[j//6])
emit('uint8_t','title',im.tobytes())

# The Adventure postcard shows a cutter coming home at dusk.
sea = Image.frombytes('P', im.size, bytes(background))
d = ImageDraw.Draw(sea)
d.line((102,18,102,111),0,3)
d.polygon([(101,19),(77,21),(87,25),(77,30),(101,28)],7)
d.polygon([(98,30),(45,92),(98,87)],14)
d.polygon([(98,30),(60,84),(95,80)],4)
d.polygon([(106,25),(154,92),(106,86)],4)
d.polygon([(106,34),(142,86),(113,81)],12)
for y in range(56,82,12):
    d.line((107,y,106+(y-25)*5//7,y+4),14,2)
d.polygon([(40,96),(78,100),(159,95),(141,111),(60,111)],0)
d.line((48,100,94,103,150,99),7,2)
for x in range(65,140,12):
    d.rectangle((x,105,x+3,107),5)
for i in range(49):
    y=rng.randrange(112,149)
    x=rng.randrange(35+y//3,176-y//3)
    d.line((x,y,x+rng.randrange(4,18),y),rng.choice([0,1,11,17]))
emit('uint8_t','postcard',sea.tobytes())

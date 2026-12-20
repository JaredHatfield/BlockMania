"""Native-resolution indexed disco artwork and type."""
from PIL import Image, ImageDraw
from random import Random
from math import sin, cos, pi, sqrt
from PIL.ImageFilter import MaxFilter
from font import FONT_GLYPHS

rng = Random(17)
colors = """10132f 212350 353666 525386 fff5d6 ffc047 63f6ed ff5870
423579 75488f b4588e e77988 ff996f ffb871 ffe597 282758
182048 293675 405399 5777b5 979edf ffffff""".split()
for ramp in ("006072 00b8ac 00ffdc 99ffff", "98094f e80068 ff2597 ffabe9",
             "a54b00 ff9200 ffdf00 fffea5", "5000ab 8022ea b34bff e7b3ff",
             "102498 004afa 209cff 9be6ff","266500 5ac400 aafa00 e6ff9a"):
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
SIZE=(240,160)
neon=[24,28,32,36,40,44]

def glint(d,x,y,r):
    d.line((x-r,y,x+r,y),21)
    d.line((x,y-r,x,y+r),21)
    d.rectangle((x-1,y-1,x+1,y+1),21)

def club(horizon):
    im=Image.new('P',SIZE,0)
    d=ImageDraw.Draw(im)
    for y in range(horizon):
        d.line((0,y,239,y),[0,1,15,8,9][y*5//horizon])
    for x,c in [(0,34),(240,38)]:
        for dx in (0,53,118):
            end=120+dx if x==0 else 120-dx
            d.polygon([(x,0),(end-13,horizon),(end+13,horizon)],c)
    for _ in range(85):
        x,y=rng.randrange(240),rng.randrange(horizon)
        d.point((x,y),rng.choice([21,25,29,37]))
    for x in range(1,240,5):
        h=rng.randrange(2,9)
        for j in range(h):
            d.rectangle((x,horizon-3*j-3,x+3,horizon-3*j-2),[35,36,28,29][j//2])
    # Project each row toward the vanishing point.
    for j in range(8):
        y=horizon+int((160-horizon)*j*j/64)
        z=horizon+int((160-horizon)*(j+1)**2/64)
        for i in range(-20,20):
            a=8+(y-horizon)*.55
            b=8+(z-horizon)*.55
            x=120+int(i*a)
            t=120+int(i*b)
            c=neon[(i*5+j*2+rng.randrange(3))%6]
            d.polygon([(x+1,y+1),(x+int(a)-1,y+1),(t+int(b)-1,z-1),(t+1,z-1)],c if j>2 else c-1)
            if j>3:d.line((x+2,y+2,x+int(a)-3,y+2),c+1)
    return im

def ball(d,x,y,r):
    d.rectangle((x-2,0,x+2,y),0)
    d.line((x,0,x,y),20)
    d.ellipse((x-r-2,y-r-2,x+r+2,y+r+2),0,25,width=2)
    # Latitude and longitude facets with a curved equator.
    def pt(a,b):
        return (round(x+r*sin(a)*cos(b)),round(y+r*(sin(b)+.13*cos(a)*cos(b)**2)))
    for j in range(18):
        b=(j-9)*pi/18
        for i in range(20):
            a=(i-10)*pi/20
            light=cos(a+.5)*cos(b+.65)
            ramp=rng.choice([38,38,34,22,26] if i>11 else [38,22,38,34])
            c=ramp+max(0,min(3,int(light*4+rng.uniform(-1.5,1))))
            if light>.91 and rng.random()<.68:c=21
            poly=[pt(a,b),pt(a+pi/20,b),pt(a+pi/20,b+pi/18),pt(a,b+pi/18)]
            d.polygon(poly,c,1)
            if j in range(4,14) and i in range(3,17):
                u,v=poly[0]
                d.line((u+1,v+1,u+3,v+1),ramp+3)
    for a,b in [(-.77,-.53),(.62,-.69),(.77,.46),(-.46,.65),(-.2,-.34)]:
        glint(d,x+int(a*r),y+int(b*r),rng.randrange(5,11))

def shades(d,x,y,scale):
    def poly(points,color):
        d.polygon([(x+round(a*scale),y+round(b*scale)) for a,b in points],color)
    for side in (-1,1):
        def lens(points,c):poly([(side*a,b) for a,b in points],c)
        lens([(0,-14),(17,-19),(89,-19),(89,-6),(83,-3),(76,17),(66,23),(22,23),(13,17),(6,-4),(0,-5)],0)
        lens([(0,-17),(18,-22),(88,-22),(88,-13),(14,-13),(0,-10)],28)
        lens([(13,-12),(79,-12),(72,12),(65,18),(24,18),(18,12)],34)
        lens([(15,-11),(78,-11),(74,2),(17,2)],38)
        lens([(17,2),(74,2),(72,7),(18,7)],36)
        lens([(21,11),(71,11),(65,17),(25,17)],28)
        lens([(18,-11),(31,-11),(22,9)],25)
        lens([(35,-11),(39,-11),(26,16),(22,13)],21)
        lens([(42,-11),(44,-11),(31,16),(29,16)],25)
    glint(d,x+round(72*scale),y-round(20*scale),6)

def speaker(d,x,y):
    d.rectangle((x,y,x+41,y+60),0,3,2)
    for cy,r in [(y+14,9),(y+40,16)]:
        for n,c in [(r,28),(r-2,1),(r-4,3),(r-6,0),(r//3,36)]:
            d.ellipse((x+21-n,cy-n,x+21+n,cy+n),c)

def note(d,x,y,c):
    d.line((x,y,x,y-14,x+9,y-17,x+9,y-3),c,2)
    for dx,dy in [(0,0),(9,-3)]:d.ellipse((x+dx-5,y+dy-3,x+dx+1,y+dy+1),c)

cards=[]
for k,h in enumerate([125,123,61,95]):
    im=club(h)
    d=ImageDraw.Draw(im)
    if k==0:ball(d,120,67,57)
    if k==1:
        shades(d,120,66,1.17)
        for x,y in [(48,19),(180,105),(79,101)]:note(d,x,y,32)
    if k==2:
        for x in (5,193):speaker(d,x,5)
        for x,y in [(66,32),(117,27),(158,37)]:note(d,x,y,24)
    if k==3:
        for x in (6,191):speaker(d,x,44)
        for side in (-1,1):
            d.line([(120+side*33,65),(120+side*51,73),(120+side*66,43)],0,6)
            d.line([(120+side*12,87),(120+side*27,103),(120+side*31,119)],0,7)
            cx=120+side*37
            d.ellipse((cx-14,114,cx+14,125),28,0,2)
            d.line((cx-11,122,cx+11,122),21,2)
            cx=120+side*66
            d.ellipse((cx-7,36,cx+7,49),21,0,2)
            for direction in (-1,1):
                d.line((cx+direction*2,39,cx+direction*6,29),21,4)
            d.ellipse((cx-5,39,cx+2,43),25)
            note(d,120+side*92,25,32)
        ball(d,120,51,42)
        shades(d,120,47,.57)
        d.pieslice((104,50,136,78),0,180,0)
        d.rectangle((108,65,132,68),21)
        d.ellipse((114,72,126,76),28)
    cards.append(im.tobytes())
emit('uint8_t','gallery',b''.join(cards))
im=club(106)
# Reserve bright colors for the active board and foreground menus.
dim=[0,0,1,2,3,9,18,8,1,15,8,9,9,9,9,1,0,1,2,2,3,3]+[17,8,9,15,18,2]*4
emit('uint8_t','club',[dim[c] for c in im.tobytes()])
d=ImageDraw.Draw(im)
ball(d,50,57,44)
for word,y,ramp in [('BLOCK',17,[21,25,24,40,39]),('MANIA',51,[21,29,28,36,35])]:
    mask=Image.new('1',im.size)
    m=ImageDraw.Draw(mask)
    for k,ch in enumerate(word):
        for j,row in enumerate(glyph(ch)):
            for i,p in enumerate(row):
                if p!='.':
                    x=102+k*26+i*3+(6-j)//2
                    m.rectangle((x,y+j*4,x+2,y+j*4+3),1)
    outline=mask.filter(MaxFilter(5))
    for off in range(6,-1,-1):
        im.paste(0,(0,off,240,160+off),outline)
    im.paste(2,(0,3,240,163),mask)
    for x in range(240):
        for j in range(28):
            if mask.getpixel((x,y+j)):
                d.point((x,y+j),21 if not mask.getpixel((x,y+j-1)) else ramp[j//6])
emit('uint8_t','title',im.tobytes())

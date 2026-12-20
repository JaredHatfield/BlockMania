"""Drive mGBA via libretro, recording real video output."""
import ctypes as c
import os
from pathlib import Path
from PIL import Image

core = c.CDLL(os.getenv('MGBA_CORE', '.tools/mgba_libretro.dylib'))
callbacks = []
def bind(name, result, args, fn):
    callback = c.CFUNCTYPE(result, *args)(fn)
    callbacks.append(callback)
    getattr(core, 'retro_set_' + name)(callback)

ptr, uint, size = c.c_void_p, c.c_uint, c.c_size_t
def env(cmd, data):
    if cmd == 10:
        assert c.c_int.from_address(data).value == 2
        return True
    return False

def video(data, w, h, pitch):
    global screen
    if data:
        screen = Image.frombytes('RGB', (w,h), c.string_at(data, pitch*h), 'raw','BGR;16',pitch)

bind('environment',c.c_bool,[uint,ptr],env)
bind('video_refresh',None,[ptr,uint,uint,size],video)
bind('audio_sample',None,[c.c_short]*2,lambda *_: None)
audio = set()
def samples(data, count):
    if len(audio)<100:
        audio.update((c.c_short*(count*2)).from_address(data))
    return count
bind('audio_sample_batch',size,[ptr,size],samples)
bind('input_poll',None,[],lambda: None)
bind('input_state',c.c_short,[uint]*4,lambda port,dev,index,key: int(key in held))
core.retro_init()
rom = Path(os.getenv('TEST_ROM', 'rom/BlockMania.gba')).read_bytes()
if os.getenv('PANEL_VERSION'):
    assert ('BlockMania ' + os.environ['PANEL_VERSION']).encode() + b'\0' in rom
assert (sum(rom[160:190])+25)%256 == 0
info = (ptr*4)(None,c.cast(c.c_char_p(rom),ptr),len(rom),None)
core.retro_load_game.restype = c.c_bool
assert core.retro_load_game(info)

def run(key=-1,n=5):
    global held
    held = key if isinstance(key, tuple) else (key,)
    for _ in range(n):
        core.retro_run()

def tap(key):
    run(key)
    run()

def capture(name):
    screen.save(f'screenshots/native/{name}.png')


core.retro_get_memory_data.restype = ptr
def memory():
    return c.string_at(core.retro_get_memory_data(0),8192)
run(n=75)
capture('01_title')
tap(5)
tap(8)
first_page=screen.tobytes()
for key,page in [(7,2),(11,3),(7,4),(11,5)]:
    tap(key)
    assert screen.tobytes()!=first_page
    capture(f'guide_{page}')
    if page in (2,3):
        snapshot=screen.tobytes()
        run(n=34 if page==2 else 85)
        assert screen.tobytes()!=snapshot
for key in (10,6,10,6):tap(key)
assert screen.tobytes()==first_page
tap(0)
tap(4)
tap(3)
capture('02_players')
def create(slot):
    tap(8)
    for _ in range(slot):tap(7)
    tap(8)
    tap(3)
    tap(7)
    if slot==0:capture('15_color')
    tap(8)
    assert memory()[slot*2048+1211]==slot+2
empty=memory()
for i in (8,3,8,3,0,2):tap(i)
assert memory()==empty
create(0)
capture('04_modes')
for key in (4,8):tap(key)
assert screen.tobytes()==first_page
tap(0)
tap(5)
tap(8)
assert len(audio)>10
def field(offset):
    return int.from_bytes(memory()[offset:offset+4], 'little')
# Drive the D-pad explicitly. The game never searches for a spot after a move.
import re
shapes=re.findall(r'\{(\d+),\s*(\d+),\s*"([01]*)"\}',Path('src/game.h').read_text())
assert len(shapes)==30
def navigate():
    x,y=field(276),field(280)
    w,h,mask=shapes[field(260+4*field(272))]
    w,h=int(w),int(h)
    board=[field(4+4*i) for i in range(64)]
    def legal(a,b):
        return a+w<=8 and b+h<=8 and all(
            not board[8*(b+i//w)+a+i%w] for i,c in enumerate(mask) if c=='1')
    if not legal(x,y):
        before=memory()
        for _ in range(4):tap(8)
        assert memory()==before
        navigate.blocked+=1
    a,b=next((a,b) for b in range(9-h) for a in range(9-w) if legal(a,b))
    for _ in range(abs(a-x)):tap(7 if a>x else 6)
    for _ in range(abs(b-y)):tap(5 if b>y else 4)
    tap(8)
    run(n=55)
    assert (field(276),field(280))==(a,b)
navigate.blocked=0
for _ in range(6):
    last=field(284)
    navigate()
    assert field(284)>last
assert navigate.blocked>0
assert field(312)==field(284)
capture('03_gameplay_midgame')
tap(2)
capture('05_help')
tap(0)
tap(3)
capture('06_pause')
# Exit returns to player selection without disturbing the saved game.
saved_run=memory()
for key in (5,8):tap(key)
capture('17_switch_player')
for key in (8,8,3):tap(key)
assert saved_run==memory()
assert screen.tobytes()==Image.open('screenshots/native/06_pause.png').tobytes()
tap(4)
tap(8)
capture('09_restart')
tap(0)
before=memory()
assert before[0]==188
core.retro_reset()
run(n=75)
for i in (3,8,8):tap(i)
assert memory()==before
for i in (3,5,8,5):tap(i)
create(1)
tap(5)
tap(8)
capture('07_adventure')
assert memory()[2048]==188 and memory()[:2048]==before[:2048]
for i in (3,5,8,8,5,5,7,8):tap(i)
capture('08_puzzles')

assert field(2048+4+316*2+312)==1
for slot in (2,3):
    for i in (3,5,8,5):tap(i)
    create(slot)
    tap(8)
    tap(8)
    assert field(slot*2048+284)>0
assert memory()[:2048]==before[:2048]
for i in (3,5,8):tap(i)
capture('10_records')
# Editing a full-length name leaves the score and game payload unchanged.
for slot in (3,0,1,2):
    base=slot*2048
    old=memory()[base:base+1200]
    tap(2)
    tap(0)
    for i in range(10):
        tap(8)
        tap(7)
    if slot==3:capture('11_name')
    tap(8)
    tap(0)
    tap(5)
    tap(8)
    tap(3)
    tap(8)
    assert memory()[base:base+1200]==old
    assert memory()[base+1201:base+1211]==b'ABCDEFGHIK'
    tap(5)
core.retro_reset()
run(n=75)
tap(3)
tap(2)
tap(3)
tap(8)
assert memory()[1211]==2
assert memory()[1201:1211]==b'ABCDEFGHIK'

# Set up the last placement of stage 24 in isolated libretro SRAM.
from struct import pack_into
data=bytearray(memory()[:1008])
assert len(data)==4+3*316+8+48
offset=4+316
data[offset:offset+316]=bytes(316)
for col in range(7):
    pack_into('<I',data,offset+4*col,7 if col<2 else 1)
pack_into('<6I',data,offset+256,1,2,3,0,7,0)
pack_into('<I',data,offset+312,1)
pack_into('<I',data,952,23)
data[1006]=23
checksum=37
for value in data[4:]:
    checksum=(31*checksum+value)&65535
pack_into('<H',data,1,checksum)
c.memmove(core.retro_get_memory_data(0),bytes(data),len(data))
core.retro_reset()
run(n=75)
for key in (3,8,5,8,8):tap(key)
run(n=80)
assert memory()[1006]==24
capture('12_disco_fever')
for key,name in [(7,'mirror_ball'),(11,'shades'),(7,'floor')]:
    tap(key)
    capture('gallery_'+name)
tap(11)
assert screen.tobytes()==Image.open('screenshots/native/12_disco_fever.png').tobytes()
tap(8)
capture('13_clear')

# Change the next Classic opening, then confirm restart from pause.
for key in (5,8,8,7,8,3,4,8,8):tap(key)
assert 0<sum(bool(field(4+i*4)) for i in range(64))<64
assert field(284)==0
capture('14_pattern')
for _ in range(3):
    slot=field(272)
    tray=[field(260+4*i) for i in range(3)]
    seed=field(308)
    navigate()
    seed=(seed*1664525+1013904223)&0xffffffff
    tray[slot]=1+(seed>>12)%29
    assert field(308)==seed
    assert tray==[field(260+4*i) for i in range(3)]

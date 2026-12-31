from pathlib import Path
import sys
import serial,time,struct
from PIL import Image
with serial.Serial(sys.argv[1] if len(sys.argv)>1 else 'COM7',115200,timeout=7) as p:
 p.dtr=False;p.rts=True;time.sleep(.18);p.rts=False
 end=time.time()+67
 seen=set()
 ok=False
 while time.time()<end:
  line=p.readline().decode(errors='ignore').strip()
  if line.startswith(("Page","BCRS","HTTP","BUS05411","Guru")): print(line[:125],flush=True)
  if line.startswith('BCRS ') and 'HTTP' not in line:ok=True
  if line.startswith('Page ') and (ok or time.time()>end-15):
   name=line.split()[1]
   if name in seen:continue
   p.write(b'frame\n')
   if p.read_until(b'RGB565\r\n').endswith(b'RGB565\r\n'):
    data=p.read(40960)
    if len(data)!=40960:continue
    img=Image.new('RGB',(160,128))
    img.putdata([((n>>11)*255//31,((n>>5)&63)*255//63,(n&31)*255//31) for n, in struct.iter_unpack('<H',data)])
    img.resize((640,512),Image.Resampling.NEAREST).save(Path(__file__).with_name(name+'-view.png'))
    seen.add(name)
    if len(seen)==2:break
 for name in ('test-bus-error','test-rr-error'):
    p.write((name+'\n').encode())
    assert p.read_until(b'RGB565\r\n').endswith(b'RGB565\r\n')
    data=p.read(40960)
    img=Image.new('RGB',(160,128))
    img.putdata([((n>>11)*255//31,((n>>5)&63)*255//63,(n&31)*255//31) for n, in struct.iter_unpack('<H',data)])
    img.resize((640,512),Image.Resampling.NEAREST).save(Path(__file__).with_name(name+'.png'))
 print('error frames saved')

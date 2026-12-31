"""USB test for an unprovisioned tracker. Requires pyserial, requests, Pillow."""
import sys, time, struct, json, math
from datetime import datetime
from pathlib import Path
import serial, requests
from PIL import Image

def command(text, expected):
    port.write((text+'\n').encode())
    for exp in expected:
        response=port.readline().decode(errors='replace').strip()
        assert response==exp, (response,exp)
        print(response)

def screenshot(name):
    command('frame',['RGB565'])
    data=port.read(40960)
    assert len(data)==40960
    img=Image.new('RGB',(160,128))
    img.putdata([((n>>11)*255//31,((n>>5)&63)*255//63,(n&31)*255//31)
                 for n, in struct.iter_unpack('<H',data)])
    img.resize((640,512),Image.Resampling.NEAREST).save(Path(__file__).with_name(name))

def eta(entry):
    if not entry or not entry.get('time'):return '--'
    sec=int(datetime.fromisoformat(entry['time']).timestamp())-now
    if sec < -59 or sec>5940:return '--'
    return 'Arr' if sec<60 else str(math.ceil(sec/60))

with serial.Serial(sys.argv[1] if len(sys.argv)>1 else 'COM7',115200,timeout=8) as port:
    port.dtr=False
    port.rts=True
    time.sleep(0.15)
    port.rts=False
    time.sleep(2.5)
    port.reset_input_buffer()
    command('demo',['DEMO'])
    screenshot('preview.png')
    try:
        command('test 1800000000 {',['INVALID'])
        command('test 1800000000 {"services":[]}', ['80: -- --','145: -- --','BENCH'])
        command('test 1800000000 {"services":[{"no":"80","next":{"time":"2027-01-15T16:00:32+08:00"},"subsequent":{"time":"2027-01-15T16:02:01+08:00"}}]}',['80: Arr 3','145: -- --','BENCH'])
        res=requests.get('https://arrivelah2.busrouter.sg/?id=05411',timeout=12)
        res.raise_for_status()
        data=res.json()
        now=int(time.time())
        services={x['no']:x for x in data['services']}
        expected=[]
        for route in ['80','145']:
            service=services.get(route,{})
            expected.append(route+': '+eta(service.get('next'))+' '+eta(service.get('next2') or service.get('subsequent')))
        command('test '+str(now)+' '+json.dumps(data,separators=(',',':')),expected+['BENCH'])
        screenshot('feed-test.png')
    finally:
        command('demo',['DEMO'])

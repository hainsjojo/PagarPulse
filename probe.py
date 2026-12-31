"""Watch the ESP32 LCD signal probe on COM7 for ten minutes."""
from time import monotonic, sleep
from pathlib import Path
from datetime import datetime
import sys
import serial
log=Path(__file__).with_suffix('.log')
def write(s):
    with log.open('a') as f:
        print(datetime.now().strftime('%H:%M:%S'),s,file=f)
end=monotonic()+600
write('Starting')
while monotonic()<end:
    try:
        with serial.Serial(sys.argv[1] if len(sys.argv)>1 else 'COM7',115200,timeout=.5) as p:
            p.dtr=False
            p.rts=True
            sleep(.15)
            p.rts=False
            sleep(2)
            sent=0
            active=False
            while monotonic()<end:
                line=p.readline().decode(errors="ignore").strip()
                if line.startswith("PROBE"):
                    active=True
                    write(line)
                elif "BUS05411 ready" in line or line.endswith(" LIVE"):
                    active=False
                if not active and monotonic()-sent>5:
                    p.write(b'probe\n')
                    sent=monotonic()
            if active:p.write(b'stop\n')
    except serial.SerialException:
        sleep(1)
write('Ended')

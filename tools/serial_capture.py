import sys
import time
import serial

port = sys.argv[1] if len(sys.argv) > 1 else "COM5"
duration = float(sys.argv[2]) if len(sys.argv) > 2 else 40.0
outfile = sys.argv[3] if len(sys.argv) > 3 else None

s = serial.Serial()
s.port = port
s.baudrate = 115200
s.timeout = 0.2
s.dtr = False
s.rts = False
s.open()
time.sleep(0.2)
s.reset_input_buffer()

deadline = time.time() + duration
buf = b""
while time.time() < deadline:
    data = s.read(256)
    if data:
        buf += data
        sys.stdout.write(data.decode("utf-8", errors="replace"))
        sys.stdout.flush()
s.close()
if outfile:
    with open(outfile, "wb") as f:
        f.write(buf)

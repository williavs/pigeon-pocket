# /// script
# dependencies = ["pyserial", "numpy", "pillow"]
# ///
"""Drive the real handheld over USB: uv run tools.py "game 0" wait:3 stat shot:/tmp/a.png "press A" ...
Anything that is not wait:/shot: is sent as a command; replies are printed."""
import sys, time, serial, numpy as np
from serial.tools import list_ports
from PIL import Image
s = serial.Serial(); s.port = next(p.device for p in list_ports.comports() if p.vid == 0x303A)
s.baudrate, s.timeout = 115200, 0.3; s.dtr, s.rts = True, False; s.open(); s.dtr = False; time.sleep(.2); s.reset_input_buffer()
def lines(sec):
    t = time.time()
    while time.time() - t < sec:
        l = s.readline().decode(errors="replace").strip()
        if l: yield l
for a in sys.argv[1:]:
    if a.startswith("wait:"):
        for l in lines(float(a[5:])): print("  ", l[:150])
    elif a.startswith("shot:"):
        s.write(b"shot\n"); rows, on = [], False
        for l in lines(12):
            if l == "END": break
            if on: rows.append(l)
            if l.startswith("SHOT"): on = True
        try:
            v = np.frombuffer(bytes.fromhex("".join(rows)), dtype=">u2").reshape(135, 240).astype(int)
            Image.fromarray(np.stack([(v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31], 2).astype(np.uint8)).resize((720, 405), 0).save(a[5:]); print("saved", a[5:])
        except Exception as e: print("shot failed:", len(rows), "rows", e, rows[:1])
    else:
        s.write((a + "\n").encode())
        for l in lines(.6): print(f"[{a}]", l[:200])
s.close()

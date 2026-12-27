# /// script
# dependencies = ["segno"]
# ///
"""The three QR codes on the "read me" page: uv run qr.py -> ../qr.h"""
import segno
U = [("QR_HOW", "https://williavs.github.io/pigeon-pocket/how.html"), ("QR_CODE", "https://github.com/williavs/pigeon-pocket"), ("QR_FIX", "https://williavs.github.io/pigeon-pocket/")]
o = "// Made by art/qr.py. One row per number, top bit = left.\n#pragma once\n#include <stdint.h>\nstruct Qr { uint8_t n; const uint32_t *row; const char *url; };\n"
for n, u in U:
    m = [list(r) for r in segno.make(u, error="m" if len(u) < 43 else "l", micro=False, boost_error=False).matrix]; assert len(m) <= 29, len(m)
    o += f"static const uint32_t {n}_ROWS[] = {{ {', '.join(hex(int(''.join('1' if x else '0' for x in r), 2)) for r in m)} }};\nstatic const Qr {n} = {{ {len(m)}, {n}_ROWS, \"{u.replace('https://','')}\" }};\n"; print(n, len(m), u)
open("../qr.h", "w").write(o)

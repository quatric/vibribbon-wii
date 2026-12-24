#!/usr/bin/env python3
"""Write a PS-X EXE's text segment as a C array. The runtime compares RAM against
it to decide whether the recompiled code is still valid to run."""
import struct
import sys

exe = open(sys.argv[1], "rb").read()
assert exe[:8] == b"PS-X EXE", "not a PS-X EXE"
address, size = struct.unpack_from("<II", exe, 0x18)
text = exe[0x800 : 0x800 + size]
with open(sys.argv[2], "w") as out:
    out.write("#include <stdint.h>\n")
    out.write(f"const uint32_t vib_text_address = 0x{address:08X};\n")
    out.write(f"const uint32_t vib_text_length = {len(text)};\n")
    out.write("const uint8_t vib_text_image[] = {\n")
    for i in range(0, len(text), 24):
        out.write(",".join(str(b) for b in text[i : i + 24]) + ",\n")
    out.write("};\n")

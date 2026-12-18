#!/usr/bin/env python3
"""Pad the raw image to __image_end and append the CRC32 the boot self test expects."""
import struct, subprocess, sys, zlib

nm, elf, raw, out = sys.argv[1:]
symbols = subprocess.check_output([nm, elf], text=True).splitlines()
end = next(int(s.split()[0], 16) for s in symbols if s.endswith(" __image_end"))
data = open(raw, "rb").read()
if len(data) > end:
    sys.exit(f"raw image ({len(data)}) is longer than __image_end ({end})")
data += b"\xff" * (end - len(data))
open(out, "wb").write(data + struct.pack("<I", zlib.crc32(data)))
print(f"{out}: {end + 4} bytes")

# dolphin-felk script: save the TV picture at the frame counts in SHOT_AT.
import os
import struct
import zlib

from dolphin import event

OUT = os.environ.get("SHOT_OUT", "shot")
AT = sorted(int(n) for n in os.environ.get("SHOT_AT", "600,1800").split(","))
_frames = 0


def _png(path, width, height, rgb):
    rows = b"".join(b"\x00" + rgb[y * width * 3 : (y + 1) * width * 3] for y in range(height))

    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    with open(path, "wb") as f:
        f.write(
            b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", header)
            + chunk(b"IDAT", zlib.compress(rows, 6))
            + chunk(b"IEND", b"")
        )


def _on_framedrawn(width, height, data):
    global _frames
    _frames += 1
    if _frames in AT:
        try:
            _png(f"{OUT}-{_frames}.png", width, height, bytes(data))
        except Exception as error:  # a failure inside the callback is silent
            with open(f"{OUT}-error.txt", "a") as f:
                f.write(f"frame {_frames}: {error}\n")


event.on_framedrawn(_on_framedrawn)

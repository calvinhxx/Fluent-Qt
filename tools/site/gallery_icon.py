"""Read the existing PNG sizes from the Gallery application icon."""

import argparse
from pathlib import Path
import struct


def gallery_icon_png(source, size):
    data = source.read_bytes()
    reserved, kind, count = struct.unpack_from("<3H", data)
    if reserved != 0 or kind != 1:
        raise ValueError(f"Expected an ICO file: {source}")
    for i in range(count):
        width, height, _, _, _, _, length, offset = struct.unpack_from("<4B2H2I", data, 6 + i * 16)
        # ICO encodes a 256-pixel dimension as zero.
        if (width or 256, height or 256) == (size, size):
            png = data[offset:offset + length]
            if (len(png) == length and png.startswith(b"\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR")
                    and len(png) >= 24 and struct.unpack_from(">2I", png, 16) == (size, size)):
                return png
    raise ValueError(f"{source} has no {size}x{size} PNG")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("size", type=int)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_bytes(gallery_icon_png(args.source, args.size))

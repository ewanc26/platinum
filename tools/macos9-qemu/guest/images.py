#!/usr/bin/env python3
"""Write the JPEG files the guest test programs read, into a directory.

    python3 images.py OUTDIR

avatar.jpg  128 x 128, four flat quadrants (red, green, blue, white) and a black
            square in the top left, so orientation, channel order and scaling
            can all be checked from pixels. avatar.jpg is what PlatinumEmu
            serves as every avatar.
large.jpg   1100 x 16, over the decoder's 1024 pixel limit.

Needs macOS `sips` to encode; nothing else.
"""
import pathlib
import subprocess
import sys


def write(path, width, height, pixel):
    ppm = path.with_suffix(".ppm")
    body = bytearray()
    for y in range(height):
        for x in range(width):
            body += bytes(pixel(x, y))
    ppm.write_bytes(b"P6\n%d %d\n255\n" % (width, height) + bytes(body))
    subprocess.run(["sips", "-s", "format", "jpeg", "-s", "formatOptions",
                    "90", str(ppm), "--out", str(path)],
                   check=True, capture_output=True)
    ppm.unlink()


def quadrants(x, y):
    if x < 32 and y < 32:
        return (0, 0, 0)
    if y < 64:
        return (255, 0, 0) if x < 64 else (0, 255, 0)
    return (0, 0, 255) if x < 64 else (255, 255, 255)


def main():
    out = pathlib.Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    write(out / "avatar.jpg", 128, 128, quadrants)
    write(out / "large.jpg", 1100, 16, lambda x, y: (128, 128, 128))


if __name__ == "__main__":
    main()

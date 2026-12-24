#!/usr/bin/env python3
"""shows-repair.py PICTURE: ends with 0 if it is a picture of the repair screen.
By its colours, which nothing else has like that: a dark ground, and something in orange to choose."""
import sys

from PIL import Image

picture = Image.open(sys.argv[1]).convert("RGB")
dots = dict((colour, count) for count, colour in picture.getcolors(1 << 24))
all_dots = picture.width * picture.height
sys.exit(not (dots.get((0x0B, 0x0D, 0x12), 0) > all_dots / 3 and dots.get((0xF0, 0xA0, 0x70), 0) > all_dots / 300))

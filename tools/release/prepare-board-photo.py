#!/usr/bin/env python3
"""Fetch the exact Arduino CC BY-SA photograph and burn in a chip rectangle.
No generative edits; verify the source hash before annotating. Optional local
original for offline builds. Output is CC BY-SA 4.0, see site/assets/PHOTO-CREDITS.md.
"""
import argparse
import hashlib
import io
from pathlib import Path
from urllib.request import Request, urlopen
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
URL = 'https://upload.wikimedia.org/wikipedia/commons/6/64/Arduino_MEGA2560.png'
SHA1 = '3466615a37a522ffce283d67c5572f87dff61e40'

def annotate(data, output):
    if hashlib.sha1(data).hexdigest() != SHA1:
        raise ValueError('Arduino photo checksum differs from the documented original; do not annotate an unknown image.')
    with Image.open(io.BytesIO(data)) as original:
        if original.size != (954,539):
            raise ValueError('Unexpected source dimensions')
        image = original.convert('RGB')
    draw = ImageDraw.Draw(image)
    # Native pixel coordinates, based on the original 954 × 539 photo.
    # The ATmega16U2 package and leads are just below the USB ICSP header.
    rect = (231, 187, 284, 242)
    draw.rectangle(rect, outline='#ffffff', width=9)
    draw.rectangle(rect, outline='#078443', width=5)
    output.parent.mkdir(parents=True, exist_ok=True)
    image.save(output, format='PNG', optimize=True)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original', type=Path, help='Original Wikimedia PNG downloaded separately')
    parser.add_argument('--output', type=Path, default=ROOT/'site/assets/compatible-atmega16u2-mega.png')
    args = parser.parse_args()
    if args.original:
        data = args.original.read_bytes()
    else:
        request = Request(URL, headers={'User-Agent':'LWCLONEU2_WEB board-photo preparation/1.0 (open-source documentation; Wikimedia CC BY-SA 4.0)'})
        with urlopen(request, timeout=30) as response:
            data = response.read(2_000_000)
    annotate(data, args.output)
    print('Annotated Arduino photo:', args.output)

if __name__ == '__main__':
    main()

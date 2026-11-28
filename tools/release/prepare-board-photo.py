#!/usr/bin/env python3
"""Annotate the exact local Arduino CC BY-SA photograph.
No generative edits; verify the source hash before annotating. Output is CC BY-SA 4.0, see site/assets/PHOTO-CREDITS.md.
"""
import argparse
import hashlib
import io
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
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
    rect = (222, 178, 295, 252)
    draw.rectangle(rect, outline='#ff0000', width=9)
    draw.rectangle((295, 178, 443, 209), fill='#ff0000')
    # Optional regeneration uses Pillow's bundled font; the published image is
    # the exact approved preview, rather than a regenerated approximation.
    font = ImageFont.load_default(size=19)
    draw.text((302, 183), 'ATmega16U2', font=font, fill='white')
    output.parent.mkdir(parents=True, exist_ok=True)
    image.save(output, format='PNG', optimize=True)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original', type=Path, required=True, help='Original Wikimedia PNG supplied locally')
    parser.add_argument('--output', type=Path, default=ROOT/'site/assets/compatible-atmega16u2-mega.png')
    args = parser.parse_args()
    data = args.original.read_bytes()
    annotate(data, args.output)
    print('Annotated Arduino photo:', args.output)

if __name__ == '__main__':
    main()

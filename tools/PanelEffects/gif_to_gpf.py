"""Convert a GIF or image to a GyverPanelWiFi GPF1 effect (requires Pillow)."""
import argparse
from pathlib import Path

from PIL import Image, ImageSequence


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--name', required=True)
    parser.add_argument('--fps', type=int, default=10)
    parser.add_argument('--width', type=int, default=16)
    parser.add_argument('--height', type=int, default=16)
    args = parser.parse_args()
    title = args.name.encode('utf-8')
    if not 1 <= len(title) <= 31 or b'\0' in title:
        parser.error('Name must contain 1–31 UTF-8 bytes and no NUL')
    if not (1 <= args.width <= 32 and 1 <= args.height <= 32 and 1 <= args.fps <= 30):
        parser.error('Width and height must be 1–32 and FPS must be 1–30')

    with Image.open(args.image) as image:
        count = image.n_frames if getattr(image, 'is_animated', False) else 1
        if not 1 <= count <= 255 or 40 + args.width * args.height * 3 * count > 256 * 1024:
            parser.error('The output exceeds the GPF1 limit. Reduce the resolution or frame count')
        header = b'GPF1' + bytes((args.width, args.height, count, args.fps)) + title.ljust(32, b'\0')
        frames = bytearray(header)
        for frame in ImageSequence.Iterator(image):
            rgb = frame.convert('RGB').resize((args.width, args.height), Image.Resampling.LANCZOS)
            frames.extend(rgb.tobytes())
        args.output.write_bytes(frames)


if __name__ == '__main__':
    main()

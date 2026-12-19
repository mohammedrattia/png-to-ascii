# PNG to ASCII

A minimal PNG-to-ASCII converter written from scratch in C++. It parses PNG chunks, reads the IHDR, reverses scanline filters (0-4), and uses `zlib` only to decompress the IDAT stream.

## Demo

![Watch the 10x timelapse](https://youtu.be/oMllUYdzYOE)

## Usage

Compile with `zlib` linked:

```bash
g++ image_to_ascii.cpp -lz -o image_to_ascii
```

Run with the path to a PNG image:

```bash
./image_to_ascii image.png
```

Output is a 64x64 ASCII rendering of the image.

## Files

- `image_to_ascii.cpp`: the improved version. I fixed the gaps I found after the session: all five scanline filters, multiple IDAT chunks, and error checking.
- `original-live-code/`: the unedited code from the recorded session, focused on getting my test image to work.

## Known limitations

- 8-bit, non-interlaced images only (not yet checked, other formats give garbage output)
- Palette images (color type 3) are not supported
- Alpha is averaged into the gray value
- Output size is fixed at 64x64
- Images are limited to about 2 MB (file and decompressed data)

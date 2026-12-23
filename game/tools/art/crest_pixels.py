"""Turns the rendered crest into the raw pixels that the game loads on every platform."""
import argparse
import pathlib
import struct
import zlib

SIDE = 256


def read(path: pathlib.Path):
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise SystemExit(f"{path} is not a PNG")
    at, body, head = 8, b"", None
    while at < len(data):
        size, kind = struct.unpack(">I4s", data[at:at + 8])
        chunk = data[at + 8:at + 8 + size]
        at += 12 + size
        if kind == b"IHDR":
            head = struct.unpack(">IIBBBBB", chunk)
        elif kind == b"IDAT":
            body += chunk
    width, height, depth, colour, _, _, interlaced = head
    if colour != 6 or depth not in (8, 16) or interlaced:
        raise SystemExit("Use a plain RGBA image with 8 or 16 bits")
    step = 4 * depth // 8
    raw, rows, above = zlib.decompress(body), [], bytearray(width * step)
    for y in range(height):
        start = y * (width * step + 1)
        mode, row = raw[start], bytearray(raw[start + 1:start + 1 + width * step])
        for i in range(len(row)):
            left = row[i - step] if i >= step else 0
            up, corner = above[i], above[i - step] if i >= step else 0
            if mode == 1:
                guess = left
            elif mode == 2:
                guess = up
            elif mode == 3:
                guess = (left + up) // 2
            elif mode == 4:
                p = left + up - corner
                guess = min((left, up, corner), key=lambda v: abs(p - v))
            else:
                guess = 0
            row[i] = (row[i] + guess) & 255
        rows.append(row)
        above = row
    return width, height, [bytes(r) if depth == 8 else bytes(r[0::2]) for r in rows]


def shrink(width, height, rows):
    """Averages premultiplied colour so that the edge keeps no dark fringe."""
    result = bytearray()
    for v in range(SIDE):
        y0, y1 = v * height // SIDE, max((v + 1) * height // SIDE, v * height // SIDE + 1)
        for u in range(SIDE):
            x0, x1 = u * width // SIDE, max((u + 1) * width // SIDE, u * width // SIDE + 1)
            total, count = [0, 0, 0, 0], 0
            for y in range(y0, y1):
                row = rows[y]
                for x in range(x0, x1):
                    r, g, b, a = row[4 * x:4 * x + 4]
                    total[0] += r * a
                    total[1] += g * a
                    total[2] += b * a
                    total[3] += a
                    count += 1
            alpha = total[3]
            result += bytes([round(c / alpha) if alpha else 0 for c in total[:3]] + [round(alpha / count)])
    return bytes(result)


if __name__ == "__main__":
    here = pathlib.Path(__file__).resolve().parents[2] / "art"
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=pathlib.Path, default=here / "brand" / "crest.png")
    parser.add_argument("--output", type=pathlib.Path, default=here / "runtime" / "crest.rgba")
    options = parser.parse_args()
    options.output.write_bytes(shrink(*read(options.source)))
    print(f"{options.output} {SIDE}x{SIDE}")

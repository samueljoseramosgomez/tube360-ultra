#!/usr/bin/env python3
"""Converts the Aurora artwork PNGs into Aurora .asset files (GC = box cover, BK = background) that the app copies
into Aurora's Data/GameData/58545542_<n>/ folder. The icon/banner file (GL) is left alone: Aurora makes it from the XEX.

Layout (Aurora Asset Editor's AuroraAsset.cs and 010 template, github.com/jrobiche/xbox360-aurora-developer-
documentation, and MIT tools/aurora_asset.py in NetDisc360): big-endian header "RXEA", version 1, data size, a flag bit
per used entry, screenshot count, 25 entries of 64 bytes (offset, size, extended info, 52-byte texture header), zeros
to 2048, then the textures: BC3 (DXT5), linear (not tiled), 8-in-16 byte swapped, sides padded to multiples of 128.

Usage: make-aurora-asset-files.py <in-dir with boxart-900x600.png, background-1280x720.png> <out-dir>
       make-aurora-asset-files.py --check <file.asset> <out.png>   (decodes it back, for testing)
"""
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

MAGIC, ENTRIES, HEADER_BYTES = 0x52584541, 25, 2048
BOXART, BACKGROUND = 2, 4
FORMAT_BC3, ENDIAN_8_IN_16 = 20, 1


def pad128(n):
    return (n + 127) & ~127


def bc3(rgba):
    """BC3-compresses an RGBA array whose sides are multiples of 4; returns the blocks row by row."""
    h, w = rgba.shape[:2]
    blocks = rgba.astype(np.float32).reshape(h // 4, 4, w // 4, 4, 4).transpose(0, 2, 1, 3, 4).reshape(-1, 16, 4)
    out = np.zeros((len(blocks), 16), np.uint8)
    # Alpha: max/min endpoints, 8-entry palette (a0 > a1), 3-bit indices.
    alpha = blocks[:, :, 3]
    a0 = np.round(alpha.max(1)).astype(np.int32)
    a1 = np.round(alpha.min(1)).astype(np.int32)
    flat = a0 == a1
    a0 = np.where(flat & (a0 < 255), a0 + 1, a0)
    a1 = np.where(flat & (a0 == 255) & (a1 == 255), 254, a1)
    palette = np.stack([a0, a1] + [((7 - i) * a0 + i * a1) / 7 for i in range(1, 7)], 1)
    index = np.abs(alpha[:, :, None] - palette[:, None, :]).argmin(2).astype(np.uint64)
    bits = np.zeros(len(blocks), np.uint64)
    for i in range(16):
        bits |= index[:, i] << np.uint64(3 * i)
    out[:, 0], out[:, 1] = a0, a1
    for i in range(6):
        out[:, 2 + i] = ((bits >> np.uint64(8 * i)) & np.uint64(0xFF)).astype(np.uint8)
    # Colour: bounding-box endpoints in RGB565 (c0 > c1 for 4-colour mode), 2-bit indices.
    rgb = blocks[:, :, :3]

    def to565(c):
        c = np.clip(np.round(c), 0, 255).astype(np.int32)
        return (c[:, 0] >> 3) << 11 | (c[:, 1] >> 2) << 5 | c[:, 2] >> 3

    c0, c1 = to565(rgb.max(1)), to565(rgb.min(1))
    c0, c1 = np.maximum(c0, c1), np.minimum(c0, c1)
    colours = np.stack([expand565(c0), expand565(c1)], 1)
    colours = np.concatenate([colours, ((2 * colours[:, 0] + colours[:, 1]) / 3)[:, None],
                              ((colours[:, 0] + 2 * colours[:, 1]) / 3)[:, None]], 1)
    index = ((rgb[:, :, None, :] - colours[:, None, :, :]) ** 2).sum(3).argmin(2).astype(np.uint32)
    index = np.where((c0 == c1)[:, None], 0, index)
    bits = np.zeros(len(blocks), np.uint32)
    for i in range(16):
        bits |= index[:, i] << np.uint32(2 * i)
    out[:, 8], out[:, 9], out[:, 10], out[:, 11] = c0 & 0xFF, c0 >> 8, c1 & 0xFF, c1 >> 8
    for i in range(4):
        out[:, 12 + i] = (bits >> np.uint32(8 * i)) & 0xFF
    return out.tobytes()


def expand565(v):
    r, g, b = v >> 11 & 31, v >> 5 & 63, v & 31
    return np.stack([r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2], 1).astype(np.float32)


def swap16(data):
    return np.frombuffer(data, np.uint8).reshape(-1, 2)[:, ::-1].tobytes()


def texture(image):
    w, h = image.size
    pw, ph = pad128(w), pad128(h)
    canvas = Image.new("RGBA", (pw, ph), (0, 0, 0, 0))
    canvas.paste(image.convert("RGBA"), (0, 0))
    data = swap16(bc3(np.asarray(canvas)))
    fetch = (
        (pw // 32) << 22 | 2,                      # not tiled, pitch in 32-texel units, texture constant
        ENDIAN_8_IN_16 << 6 | FORMAT_BC3,
        (h - 1) << 13 | (w - 1),                   # 2D size
        3 << 10 | 2 << 7 | 1 << 4 | 0 << 1,        # swizzle W Z Y X
        0,
        1 << 11 | 1 << 9,                          # packed mips, 2D
    )
    header = struct.pack(">13I", 3, 1, 0, 0, 0, 0xFFFF0000, 0xFFFF0000, *fetch)
    return header, data


def asset(images):
    table, blobs, offset, flags = [], [], 0, 0
    for index in range(ENTRIES):
        if index in images:
            header, data = texture(images[index])
            table.append(struct.pack(">3I", offset, len(data), 0) + header)
            blobs.append(data)
            offset += len(data)
            flags |= 1 << index
        else:
            table.append(bytes(64))
    head = struct.pack(">5I", MAGIC, 1, offset, flags, 0) + b"".join(table)
    return head + bytes(HEADER_BYTES - len(head)) + b"".join(blobs)


def decode(path):
    """Reads an .asset back into images, independently of the writer above (BC3 decoder)."""
    data = Path(path).read_bytes()
    magic, version, size, flags, _ = struct.unpack_from(">5I", data)
    assert magic == MAGIC and version == 1 and len(data) == HEADER_BYTES + size, "bad header"
    images = {}
    for index in range(ENTRIES):
        if not flags >> index & 1:
            continue
        offset, length, _ = struct.unpack_from(">3I", data, 20 + 64 * index)
        fetch = struct.unpack_from(">6I", data, 20 + 64 * index + 12 + 28)
        assert not fetch[0] >> 31 and fetch[1] & 63 == FORMAT_BC3 and fetch[1] >> 6 & 3 == ENDIAN_8_IN_16
        w, h = (fetch[2] & 0x1FFF) + 1, (fetch[2] >> 13 & 0x1FFF) + 1
        pw = (fetch[0] >> 22 & 0x1FF) * 32
        raw = swap16(data[HEADER_BYTES + offset:HEADER_BYTES + offset + length])
        ph = length // pw
        blocks = np.frombuffer(raw, np.uint8).reshape(ph // 4, pw // 4, 16)
        pixels = np.zeros((ph, pw, 4), np.uint8)
        for by in range(ph // 4):
            for bx in range(pw // 4):
                pixels[by * 4:by * 4 + 4, bx * 4:bx * 4 + 4] = decode_block(blocks[by, bx])
        images[index] = Image.fromarray(pixels[:h, :w], "RGBA")
    return images


def decode_block(b):
    a0, a1 = int(b[0]), int(b[1])
    alphas = [a0, a1] + ([((7 - i) * a0 + i * a1) // 7 for i in range(1, 7)] if a0 > a1
                         else [((5 - i) * a0 + i * a1) // 5 for i in range(1, 5)] + [0, 255])
    abits = int.from_bytes(bytes(b[2:8]), "little")
    c0, c1 = int(b[8]) | int(b[9]) << 8, int(b[10]) | int(b[11]) << 8
    p0, p1 = expand565(np.array([c0]))[0], expand565(np.array([c1]))[0]
    colours = [p0, p1, (2 * p0 + p1) / 3, (p0 + 2 * p1) / 3] if c0 > c1 else [p0, p1, (p0 + p1) / 2, np.zeros(3)]
    cbits = int.from_bytes(bytes(b[12:16]), "little")
    block = np.zeros((4, 4, 4), np.uint8)
    for i in range(16):
        block[i // 4, i % 4, :3] = np.round(colours[cbits >> 2 * i & 3])
        block[i // 4, i % 4, 3] = alphas[abits >> 3 * i & 7]
    return block


def main():
    if sys.argv[1] == "--check":
        images = decode(sys.argv[2])
        next(iter(images.values())).save(sys.argv[3])
        print({k: v.size for k, v in images.items()})
        return
    source, out = Path(sys.argv[1]), Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    for name, index, png in (("GC58545542.asset", BOXART, "boxart-900x600.png"),
                             ("BK58545542.asset", BACKGROUND, "background-1280x720.png")):
        data = asset({index: Image.open(source / png)})
        (out / name).write_bytes(data)
        print(name, len(data))


if __name__ == "__main__":
    main()

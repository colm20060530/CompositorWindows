"""Generate an original, uncompressed Bayer DNG test chart (no external assets)."""
import pathlib
import struct
import sys


def make_fixture(path, width=192, height=128):
    if width < 32 or height < 32 or width % 2 or height % 2 or width * height > 32000000:
        raise ValueError('Fixture dimensions must be even, at least 32 and within the pixel budget')
    tags = []

    def tag(number, kind, values):
        if kind == 2:
            data = values.encode("ascii") + b"\0"
            count = len(data)
        elif kind in (5, 10):
            data = b"".join(struct.pack("<" + ("II" if kind == 5 else "ii"), *v) for v in values)
            count = len(values)
        else:
            data = struct.pack("<" + {1: "B", 3: "H", 4: "I"}[kind] * len(values), *values)
            count = len(values)
        tags.append((number, kind, count, data))

    tag(256, 4, [width])
    tag(257, 4, [height])
    tag(258, 3, [16])
    tag(259, 3, [1])
    tag(262, 3, [32803])
    tag(271, 2, "Compositor")
    tag(272, 2, "Synthetic Bayer")
    tag(273, 4, [0])  # Strip offset is filled after the IFD.
    tag(274, 3, [1])
    tag(277, 3, [1])
    tag(278, 4, [height])
    tag(279, 4, [width * height * 2])
    tag(284, 3, [1])
    tag(33421, 3, [2, 2])
    tag(33422, 1, [0, 1, 1, 2])
    tag(50706, 1, [1, 4, 0, 0])
    tag(50707, 1, [1, 1, 0, 0])
    tag(50708, 2, "Compositor synthetic XYZ camera")
    tag(50710, 1, [0, 1, 2])
    tag(50711, 3, [1])
    tag(50713, 3, [1, 1])
    tag(50714, 5, [(64, 1)])
    tag(50717, 4, [4095])
    tag(50721, 10, [(int(i == j), 1) for i in range(3) for j in range(3)])
    tag(50728, 5, [(95047, 100000), (1, 1), (108883, 100000)])
    tag(50778, 3, [21])  # D65 calibration illuminant.
    tags.sort()
    payload_offset = 8 + 2 + 12 * len(tags) + 4
    payload = bytearray()
    entries = []
    strip_entry = None
    for number, kind, count, data in tags:
        if number == 273:
            strip_entry = len(entries)
        if len(data) <= 4:
            value = data.ljust(4, b"\0")
        else:
            value = struct.pack("<I", payload_offset + len(payload))
            payload.extend(data)
            if len(payload) % 2:
                payload.append(0)
        entries.append(struct.pack("<HHI", number, kind, count) + value)
    pixel_offset = payload_offset + len(payload)
    entries[strip_entry] = struct.pack("<HHII", 273, 4, 1, pixel_offset)
    pixels = []
    for y in range(height):
        for x in range(width):
            channel = (0, 1, 1, 2)[(y % 2) * 2 + x % 2]
            # Broad flat patches: useful for sensor-stage exposure checks.
            level = (128, 512, 1400, 3000)[min(3, x * 4 // width)]
            signal = level * (0.95047, 1, 1.08883)[channel]
            if x >= width * 3 // 4:
                signal = (4000, 2000, 1800)[channel]  # Unclipped sensor, clipped developed red.
            pixels.append(round(64 + signal))
    content = (b"II" + struct.pack("<HIH", 42, 8, len(tags)) + b"".join(entries)
               + struct.pack("<I", 0) + payload + struct.pack("<" + "H" * len(pixels), *pixels))
    pathlib.Path(path).write_bytes(content)


if __name__ == "__main__":
    make_fixture(sys.argv[1], *map(int, sys.argv[2:]))

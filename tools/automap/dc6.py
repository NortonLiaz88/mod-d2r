"""Reads and writes DC6, the format of the automap icons.

Each frame becomes a numpy array of palette indices, where 0 is transparent.
"""
import struct
from dataclasses import dataclass, field

import numpy as np

HEADER = struct.Struct("<iII4sII")
FRAME_HEADER = struct.Struct("<IIIiiIII")
END_OF_LINE = 0x80


@dataclass
class Frame:
    pixels: np.ndarray
    offset_x: int = 0
    offset_y: int = 0
    flip: int = 0
    reserved: int = 0


@dataclass
class Dc6:
    frames: list = field(default_factory=list)
    directions: int = 1
    flags: int = 1
    encoding: int = 0
    terminator: bytes = b"\xee\xee\xee\xee"


def read_dc6(data: bytes) -> Dc6:
    if len(data) < HEADER.size:
        raise ValueError("not a DC6 file: too short")
    version, flags, encoding, terminator, directions, per_direction = HEADER.unpack_from(data)
    if version != 6:
        raise ValueError(f"not a DC6 file: version {version}")
    count = directions * per_direction
    if count == 0 or HEADER.size + 4 * count > len(data):
        raise ValueError("invalid DC6 header")
    result = Dc6([], directions, flags, encoding, terminator)
    for start in struct.unpack_from(f"<{count}I", data, HEADER.size):
        if start + FRAME_HEADER.size > len(data):
            raise ValueError("invalid DC6 frame pointer")
        flip, width, height, offset_x, offset_y, reserved, _next, length = FRAME_HEADER.unpack_from(data, start)
        body = start + FRAME_HEADER.size
        if width > 4096 or height > 4096 or body + length > len(data):
            raise ValueError("invalid DC6 frame")
        pixels = _decode(data[body:body + length], width, height, flip)
        result.frames.append(Frame(pixels, offset_x, offset_y, flip, reserved))
    return result


def write_dc6(dc6: Dc6) -> bytes:
    count = len(dc6.frames)
    if count == 0 or count % dc6.directions:
        raise ValueError("the frame count must be a multiple of the direction count")
    out = bytearray(HEADER.pack(6, dc6.flags, dc6.encoding, dc6.terminator, dc6.directions, count // dc6.directions))
    table = len(out)
    out += bytes(4 * count)
    for k, frame in enumerate(dc6.frames):
        body = _encode(frame.pixels, frame.flip)
        height, width = frame.pixels.shape
        struct.pack_into("<I", out, table + 4 * k, len(out))
        following = len(out) + FRAME_HEADER.size + len(body) + 3
        out += FRAME_HEADER.pack(frame.flip, width, height, frame.offset_x, frame.offset_y, frame.reserved, following, len(body))
        out += body + dc6.terminator[:3]
    return bytes(out)


def read_palette(data: bytes) -> np.ndarray:
    """Reads pal.dat, which holds 256 colors in BGR order, as a 256x3 RGB array."""
    if len(data) < 768:
        raise ValueError("invalid palette file")
    return np.frombuffer(data[:768], np.uint8).reshape(256, 3)[:, ::-1].copy()


def _decode(data: bytes, width: int, height: int, flip: int) -> np.ndarray:
    pixels = np.zeros((height, width), np.uint8)
    y, step = (0, 1) if flip else (height - 1, -1)  # rows are stored bottom-up unless flipped
    x = i = 0
    while i < len(data) and 0 <= y < height:
        code = data[i]
        i += 1
        if code == END_OF_LINE:
            y, x = y + step, 0
        elif code & 0x80:
            x += code & 0x7F
        else:
            if x + code > width or i + code > len(data):
                raise ValueError("a DC6 row is wider than its frame")
            pixels[y, x:x + code] = np.frombuffer(data, np.uint8, code, i)
            x += code
            i += code
    return pixels


def _encode(pixels: np.ndarray, flip: int) -> bytes:
    out = bytearray()
    for row in (pixels if flip else pixels[::-1]):
        used = np.flatnonzero(row)
        end = used[-1] + 1 if len(used) else 0
        x = 0
        while x < end:
            run = x
            while run < end and (row[run] == 0) == (row[x] == 0) and run - x < 0x7F:
                run += 1
            if row[x] == 0:
                out.append(0x80 | (run - x))
            else:
                out.append(run - x)
                out += row[x:run].tobytes()
            x = run
        out.append(END_OF_LINE)
    return bytes(out)

"""Byte-identical native wrapper around the untouched frozen MixLab/ContextLab C++17 core."""

import ctypes as ct
import hashlib
import math
import os
import platform
import struct
import subprocess
import sys
import tempfile
import threading
import zlib
from pathlib import Path

import numpy as np

SRC = Path(__file__).parent / "_frozen"

# Outer MB01/CB01 header: magic(4), channels(1), width(1), flags(1), lanes(1), W, H, D, crc(4x4)
OUTER_BASE = struct.Struct("<4sBBBB4I")
# Single-channel fast header: OUTER_BASE + selector(1) + lane_length(4)
OUTER_1CH = struct.Struct("<4sBBBB4IBI")
# Inner MX01/CX01 packet header (32 bytes)
INNER = struct.Struct("<4sBB3s3xIIIII")

PARAM = {
    "mix": (b"MB01", 203, b"MX01"),
    "context": (b"CB01", 180, b"CX01"),
}
MAGIC_TO_METHOD = {b"MB01": "mix", b"CB01": "context"}

_LIBS = {}
_LOCK = threading.Lock()


def _source_digest() -> str:
    h = hashlib.sha256()
    for p in sorted(SRC.glob("*.[ch]pp")):
        h.update(p.name.encode("utf-8"))
        h.update(b"\0")
        h.update(p.read_bytes())
        h.update(b"\0")
    return h.hexdigest()[:16]


def _compiler_sig() -> str:
    cxx = os.environ.get("CXX", "c++")
    try:
        out = subprocess.check_output([cxx, "--version"], stderr=subprocess.STDOUT, text=True)
        first = out.splitlines()[0] if out else cxx
    except Exception:
        first = cxx
    return hashlib.sha256(f"{cxx}|{first}|{sys.platform}|{platform.machine()}".encode()).hexdigest()[:12]


def _cache_dir() -> Path | None:
    env = os.environ.get("VOXMIX_CACHE_DIR")
    if env == "":
        return None
    root = Path(env) if env else Path.home() / ".cache" / "voxmix"
    target = root / f"{_source_digest()}-{_compiler_sig()}"
    try:
        target.mkdir(parents=True, exist_ok=True)
        probe = target / f".probe-{os.getpid()}"
        probe.write_bytes(b"")
        probe.unlink()
        return target
    except OSError:
        return None


def _compile_so(method: str, dest: Path) -> None:
    cxx = os.environ.get("CXX", "c++")
    tmp = dest.with_name(f".{dest.name}.{os.getpid()}.{threading.get_ident()}.tmp")
    cmd = [
        cxx,
        "-O3",
        "-std=c++17",
        "-fPIC",
        "-shared",
        str(SRC / f"{method}.cpp"),
        "-o",
        str(tmp),
    ]
    subprocess.run(cmd, check=True)
    os.replace(tmp, dest)


def prepare(method: str):
    """Compile (or load cached) native frozen C++17 shared library for `mix` or `context`."""
    if sys.byteorder != "little":
        raise RuntimeError("voxmix requires a little-endian host CPU")
    if method not in PARAM:
        raise ValueError(f"Unsupported native method: {method!r}")
    with _LOCK:
        if method not in _LIBS:
            cache = _cache_dir()
            if cache is not None:
                fp = cache / f"{method}.so"
                if not fp.exists():
                    _compile_so(method, fp)
                lib = ct.CDLL(str(fp))
            else:
                with tempfile.TemporaryDirectory(prefix="voxmix-") as td:
                    fp = Path(td) / f"{method}.so"
                    _compile_so(method, fp)
                    lib = ct.CDLL(str(fp))
            fn = getattr(lib, f"{method}_pass")
            p, i, n = ct.c_void_p, ct.c_int, ct.c_size_t
            fn.argtypes = [p, i, i, i, i, i, i, p, p, n, i, p]
            fn.restype = n
            _LIBS[method] = fn
    return _LIBS[method]


def validate(shape, b: int) -> int:
    """Validate single-channel (Z, Y, X) chunk geometry and word width (1 or 2 bytes)."""
    if (
        b not in (1, 2)
        or len(shape) != 3
        or any(type(n) is not int or not 1 <= n <= 65535 for n in shape)
    ):
        raise ValueError("Expected bounded unsigned 8- or 16-bit (Z, Y, X) shape")
    n = math.prod(shape)
    if n * b > 128 * 1024 * 1024:
        raise ValueError("Input exceeds frozen codec 128 MiB per-frame raw limit")
    return n * b


def headers(method: str, b: int, dims: tuple[int, int, int], length: int, crc: int) -> bytes:
    """Build byte-identical 61-byte single-channel MB01/CB01 + MX01/CX01 header."""
    outer, tag, inner = PARAM[method]
    return OUTER_1CH.pack(outer, 1, b, 0, 1, *dims, crc, tag, 32 + length) + INNER.pack(
        inner, 20, b, b"", *dims, length, crc
    )


def _encode_plane(method: str, raw: bytes, b: int, dims: tuple[int, int, int]) -> bytes:
    n = math.prod(dims) * b
    if len(raw) != n:
        raise ValueError("Channel byte length mismatch")
    fn = _LIBS.get(method) or prepare(method)
    stats = (ct.c_uint64 * 32)()
    cap = 5 * n + 65536
    out = ct.create_string_buffer(cap)
    used = fn(raw, b, *dims, 0, 4, None, out, cap, 0, stats)
    if not 0 < used <= cap:
        raise ValueError("Frozen native encoder failed")
    _, _, inner = PARAM[method]
    return INNER.pack(inner, 20, b, b"", *dims, used, zlib.crc32(raw)) + out[:used]


def _decode_plane(method: str, packet: bytes, b: int, dims: tuple[int, int, int]) -> bytes:
    n = math.prod(dims) * b
    if len(packet) < 37 or len(packet) > 32 + 5 * n + 65536:
        raise ValueError("Invalid inner packet length")
    _, _, expected_inner = PARAM[method]
    tag, mode_code, width, _, w, h, d, length, crc = INNER.unpack_from(packet)
    if (
        tag != expected_inner
        or mode_code != 20
        or width != b
        or packet[6:12] != bytes(6)
        or (w, h, d) != dims
        or length != len(packet) - 32
    ):
        raise ValueError("Inconsistent inner channel header")
    fn = _LIBS.get(method) or prepare(method)
    stats = (ct.c_uint64 * 32)()
    dest = ct.create_string_buffer(n)
    used = fn(dest, b, *dims, 0, 4, None, packet[32:], length, 1, stats)
    if used != length or zlib.crc32(dest) != crc:
        raise ValueError("Frozen channel failed decode or CRC-32 check")
    return dest.raw


def transform(method: str, src: bytes, shape: tuple[int, int, int], b: int, decode: bool = False) -> bytes:
    """Encode or decode a single-channel (Z, Y, X) chunk into a byte-identical MB01/CB01 frame."""
    n = validate(shape, b)
    dims = shape[::-1]  # (X, Y, Z) wire order
    fn = _LIBS.get(method) or prepare(method)
    stats = (ct.c_uint64 * 32)()
    if decode:
        if len(src) < 66 or len(src) > 61 + 5 * n + 65536:
            raise ValueError("Invalid frame length")
        crc = OUTER_1CH.unpack_from(src)[-3]
        if src[:61] != headers(method, b, dims, len(src) - 61, crc):
            raise ValueError("Inconsistent frozen frame header")
        dest = ct.create_string_buffer(n)
        used = fn(dest, b, *dims, 0, 4, None, src[61:], len(src) - 61, 1, stats)
        if used != len(src) - 61 or zlib.crc32(dest) != crc:
            raise ValueError("Frozen frame failed integrity check")
        return dest.raw
    if len(src) != n:
        raise ValueError("Input size mismatch")
    cap = 5 * n + 65536
    out = ct.create_string_buffer(cap)
    used = fn(src, b, *dims, 0, 4, None, out, cap, 0, stats)
    if not 0 < used <= cap:
        raise ValueError("Frozen encoder failed")
    return headers(method, b, dims, used, zlib.crc32(src)) + out[:used]


def compress_array(arr: np.ndarray, method: str = "mix") -> bytes:
    """Compress a 3D (Z, Y, X) or 4D (C, Z, Y, X) uint8/uint16 NumPy array to an MB01/CB01 frame."""
    if method not in PARAM:
        raise ValueError(f"Unsupported method: {method!r}; expected 'mix' or 'context'")
    a = np.asarray(arr)
    if a.ndim == 3:
        a = a[None, ...]
    if a.ndim != 4:
        raise ValueError("Expected 3D (Z, Y, X) or 4D (C, Z, Y, X) array")
    c, d, h, w = map(int, a.shape)
    if not 1 <= c <= 8:
        raise ValueError("Channel count must be between 1 and 8")
    if a.dtype == np.dtype("u1"):
        dt, b = np.dtype("u1"), 1
    elif a.dtype in (np.dtype("<u2"), np.dtype("u2")) and sys.byteorder == "little":
        dt, b = np.dtype("<u2"), 2
    else:
        raise ValueError("Only uint8 and little-endian uint16 arrays are supported")
    if any(not 1 <= x <= 65535 for x in (w, h, d)):
        raise ValueError("Spatial axes must be in 1..65535")
    if c * d * h * w * b > 128 * 1024 * 1024:
        raise ValueError("Array exceeds 128 MiB per-frame cap; use OME-Zarr chunked voxmix.write()")

    a = np.ascontiguousarray(a, dtype=dt)
    dims = (w, h, d)
    if c == 1:
        return transform(method, a[0].tobytes(), (d, h, w), b, decode=False)

    # Interleaved (Z, Y, X, C) CRC matches frozen MB01 / standalone C++ read_mb.cpp specification
    interleaved = np.ascontiguousarray(np.moveaxis(a, 0, -1), dtype=dt).tobytes()
    outer, tag, _ = PARAM[method]
    parts = [
        OUTER_BASE.pack(outer, c, b, 0, c, w, h, d, zlib.crc32(interleaved)),
        bytes([tag] * c),
    ]
    for j in range(c):
        pkt = _encode_plane(method, a[j].tobytes(), b, dims)
        parts.append(struct.pack("<I", len(pkt)))
        parts.append(pkt)
    return b"".join(parts)


def decompress_array(frame: bytes) -> np.ndarray:
    """Decompress a standalone MB01/CB01 frame into a contiguous (C, Z, Y, X) NumPy array."""
    if len(frame) < 25:
        raise ValueError("Short frame")
    magic, c, b, flags, lanes, w, h, d, crc = OUTER_BASE.unpack_from(frame)
    method = MAGIC_TO_METHOD.get(magic)
    if method is None:
        raise ValueError(f"Unsupported frame magic: {magic!r}")
    if not (1 <= c <= 8 and b in (1, 2) and flags == 0 and lanes == c):
        raise ValueError("Unsupported frame channel layout")
    if any(not 1 <= x <= 65535 for x in (w, h, d)):
        raise ValueError("Invalid spatial dimensions")
    if c * d * h * w * b > 128 * 1024 * 1024:
        raise ValueError("Frame exceeds 128 MiB raw limit")
    if len(frame) < 24 + c:
        raise ValueError("Truncated selector list")
    _, expected_tag, _ = PARAM[method]
    selectors = frame[24 : 24 + c]
    if any(s != expected_tag for s in selectors):
        raise ValueError("Frame contains non-standalone channel selectors")

    dt = np.dtype("u1") if b == 1 else np.dtype("<u2")
    dims = (w, h, d)
    pos = 24 + c
    channels = []
    for _ in range(c):
        if len(frame) - pos < 4:
            raise ValueError("Missing lane length")
        (size,) = struct.unpack_from("<I", frame, pos)
        pos += 4
        if size < 37 or size > len(frame) - pos:
            raise ValueError("Invalid lane length")
        raw = _decode_plane(method, frame[pos : pos + size], b, dims)
        channels.append(np.frombuffer(raw, dtype=dt).reshape(d, h, w))
        pos += size
    if pos != len(frame):
        raise ValueError("Trailing bytes after final lane")

    out = np.stack(channels, axis=0)
    interleaved = np.ascontiguousarray(np.moveaxis(out, 0, -1), dtype=dt).tobytes()
    if zlib.crc32(interleaved) != crc:
        raise ValueError("Outer interleaved CRC-32 mismatch")
    return out

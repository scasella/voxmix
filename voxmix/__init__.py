"""voxmix — Zero-weight online adaptive lossless compression for 3D microscopy & OME-Zarr v0.5."""

import asyncio
import math
import os
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass

import numpy as np
import zarr
from zarr.abc.codec import ArrayBytesCodec

from . import native

__version__ = "0.1.0"
__all__ = [
    "__version__",
    "MixLabCodec",
    "ContextLabCodec",
    "ZarrLabMixCodec",
    "ZarrLabContextCodec",
    "Blosc2Codec",
    "codec",
    "create",
    "write",
    "open_image",
    "compress",
    "decompress",
    "set_workers",
    "trace",
]

_BYTES = zarr.codecs.BytesCodec(endian="little")
_POOL = None
_LOCK = threading.Lock()
_MAX = int(os.environ.get("VOXMIX_WORKERS", os.environ.get("ZARRLAB_WORKERS", "4")))
_TRACE = None


def set_workers(n: int) -> None:
    """Set the process-wide codec worker pool size before starting Zarr I/O."""
    global _MAX, _POOL
    if not isinstance(n, int) or isinstance(n, bool) or n < 1:
        raise ValueError("workers must be a positive integer")
    with _LOCK:
        old = _POOL
        _POOL = None
        _MAX = n
    if old:
        old.shutdown(wait=True)


def _pool() -> ThreadPoolExecutor:
    global _POOL
    with _LOCK:
        if _POOL is None:
            _POOL = ThreadPoolExecutor(max_workers=_MAX, thread_name_prefix="voxmix")
        return _POOL


def trace(callback=None) -> None:
    """Optional profiling callback receiving (start_ns, end_ns, thread_id, decode, encoded_bytes)."""
    global _TRACE
    _TRACE = callback


def _import_blosc2():
    try:
        import blosc2 as bl
    except ImportError as exc:
        raise ImportError(
            "Optional dependency 'blosc2' is required for shuffle/bitshuffle codecs. "
            "Install it with: pip install 'voxmix[bench]'"
        ) from exc
    return bl


def transform(method: str, src: bytes, shape: tuple[int, int, int], b: int, decode: bool = False) -> bytes:
    """Encode or decode one single-channel (Z, Y, X) chunk."""
    if method in native.PARAM:
        return native.transform(method, src, shape, b, decode)
    n = native.validate(shape, b)
    if method not in ("shuffle", "bitshuffle"):
        raise ValueError(f"Unknown method: {method!r}")
    bl = _import_blosc2()
    if decode:
        if len(src) < 16 or bl.get_cbuffer_sizes(src)[:2] != (n, len(src)):
            raise ValueError("Blosc2 header length mismatch")
        result = bl.decompress2(src, nthreads=1)
        if len(result) != n:
            raise ValueError("Blosc2 decode length mismatch")
        return result
    if len(src) != n:
        raise ValueError("Blosc2 input length mismatch")
    flt = bl.Filter.SHUFFLE if method == "shuffle" else bl.Filter.BITSHUFFLE
    return bl.compress2(
        src,
        codec=bl.Codec.ZSTD,
        clevel=9,
        nthreads=1,
        typesize=b,
        filters=[bl.Filter.NOFILTER] * 5 + [flt],
        filters_meta=[0] * 6,
    )


def _work(buf, spec, method, shape, b, decode):
    watch = _TRACE
    if watch:
        start = time.perf_counter_ns()
    if not decode:
        buf = _BYTES._encode_sync(buf, spec)
    src = buf.to_bytes()
    result = transform(method, src, shape, b, decode)
    wrapped = spec.prototype.buffer.from_bytes(result)
    if watch:
        watch(
            start,
            time.perf_counter_ns(),
            threading.get_ident(),
            decode,
            len(src) if decode else len(result),
        )
    return _BYTES._decode_sync(wrapped, spec) if decode else wrapped


@dataclass(frozen=True)
class _Chunk(ArrayBytesCodec):
    shape: tuple
    width: int
    is_fixed_size = False

    def __post_init__(self):
        object.__setattr__(self, "shape", tuple(self.shape))
        native.validate(self.shape, self.width)

    @classmethod
    def from_dict(cls, data):
        if data.get("name") != cls.key:
            raise ValueError(f"Expected codec {cls.key!r}, got {data.get('name')!r}")
        return cls(**data["configuration"])

    def to_dict(self):
        cfg = {"shape": list(self.shape), "width": self.width}
        if isinstance(self, Blosc2Codec):
            cfg.update(method=self.method)
        return {"name": self.key, "configuration": cfg}

    def compute_encoded_size(self, input_byte_length, chunk_spec):
        raise NotImplementedError

    async def _go(self, buf, spec, decode):
        if tuple(spec.shape) != (1, *self.shape) or spec.dtype.to_native_dtype() != np.dtype(
            "<u" + str(self.width)
        ):
            raise ValueError("Expected CZYX chunks with channel chunk size 1 and matching unsigned integer dtype")
        return await asyncio.get_running_loop().run_in_executor(
            _pool(), _work, buf, spec, self.method, self.shape, self.width, decode
        )

    async def _encode_single(self, chunk_array, chunk_spec):
        return await self._go(chunk_array, chunk_spec, False)

    async def _decode_single(self, chunk_bytes, chunk_spec):
        return await self._go(chunk_bytes, chunk_spec, True)


class MixLabCodec(_Chunk):
    """Maximum-compression frozen MixLab serializer for OME-Zarr v0.5 / Zarr v3."""

    key = "voxmix.mixlab_v1"
    method = "mix"


class ContextLabCodec(_Chunk):
    """Fast-archival frozen ContextLab serializer (~1.8x faster than MixLab, ~1% larger)."""

    key = "voxmix.contextlab_v1"
    method = "context"


class ZarrLabMixCodec(MixLabCodec):
    """Backward-compatible codec alias for existing ZarrLab v0.1 stores."""

    key = "zarrlab.mixlab_v1"


class ZarrLabContextCodec(ContextLabCodec):
    """Backward-compatible codec alias for existing ZarrLab v0.1 stores."""

    key = "zarrlab.contextlab_v1"


@dataclass(frozen=True)
class Blosc2Codec(_Chunk):
    """Optional Blosc2 Zstd-9 shuffle/bitshuffle benchmark comparator."""

    key = "zarrlab.blosc2_zstd9_v1"
    method: str = "bitshuffle"

    def __post_init__(self):
        super().__post_init__()
        if self.method not in ("shuffle", "bitshuffle"):
            raise ValueError(self.method)


for _cls in (MixLabCodec, ContextLabCodec, ZarrLabMixCodec, ZarrLabContextCodec, Blosc2Codec):
    zarr.registry.register_codec(_cls.key, _cls)


def codec(method: str, shape: tuple[int, int, int], width: int) -> _Chunk:
    """Instantiate a Zarr v3 array-bytes codec for `mix`, `context`, `shuffle`, or `bitshuffle`."""
    if method == "mix":
        return MixLabCodec(shape, width)
    if method == "context":
        return ContextLabCodec(shape, width)
    return Blosc2Codec(shape, width, method)


def create(
    path,
    shape,
    dtype,
    chunks=(12, 96, 96),
    method="mix",
    name="image",
    spacing=None,
):
    """Create a new single-resolution OME-Zarr v0.5 CZYX uint8/uint16 image store."""
    shape = tuple(map(int, shape))
    chunks = tuple(map(int, chunks))
    dt = np.dtype(dtype)
    if len(shape) != 4 or min(shape) < 1 or dt not in (np.dtype("u1"), np.dtype("<u2")):
        raise ValueError("CZYX uint8 or little-endian uint16 required")
    enc = codec(method, chunks, dt.itemsize)
    scale = [1.0, 1.0, 1.0, 1.0]
    axes = [{"name": "c", "type": "channel"}] + [{"name": d, "type": "space"} for d in "zyx"]
    if spacing is not None:
        if len(spacing) != 3 or any(not math.isfinite(x) or x <= 0 for x in spacing):
            raise ValueError("spacing must be three positive finite Z, Y, X micrometer values")
        scale[1:] = [float(x) for x in spacing]
        for ax in axes[1:]:
            ax["unit"] = "micrometer"
    meta = {
        "ome": {
            "version": "0.5",
            "multiscales": [
                {
                    "name": str(name),
                    "axes": axes,
                    "datasets": [
                        {"path": "0", "coordinateTransformations": [{"type": "scale", "scale": scale}]}
                    ],
                }
            ],
        }
    }
    g = zarr.open_group(store=path, mode="w-", zarr_format=3, attributes=meta)
    return g.create_array(
        "0",
        shape=shape,
        dtype=dt,
        dimension_names=tuple("czyx"),
        chunks=(1, *chunks),
        filters=[],
        serializer=enc,
        compressors=[],
        fill_value=0,
        config={"write_empty_chunks": True},
    )


def open_image(path):
    """Open an OME-Zarr v0.5 store and return the lazy read-only Zarr array for scale 0."""
    g = zarr.open_group(store=path, mode="r", zarr_format=3)
    return g[g.attrs["ome"]["multiscales"][0]["datasets"][0]["path"]]


def write(path, data, **options):
    """Write a 3D (Z, Y, X) or 4D (C, Z, Y, X) NumPy array to a new OME-Zarr v0.5 store."""
    arr = np.asarray(data)
    if arr.ndim == 3:
        arr = arr[None, ...]
    out = create(path, arr.shape, arr.dtype, **options)
    out[:] = arr
    return out


def compress(array: np.ndarray, method: str = "mix") -> bytes:
    """Compress a 3D (Z, Y, X) or 4D (C, Z, Y, X) NumPy array into a standalone MB01/CB01 byte stream."""
    return native.compress_array(array, method=method)


def decompress(data: bytes) -> np.ndarray:
    """Decompress a standalone MB01/CB01 byte stream into a contiguous (C, Z, Y, X) NumPy array."""
    return native.decompress_array(data)

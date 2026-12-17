"""Unit, OME-Zarr v0.5, worker-invariance, corruption, and C++ reader parity tests for voxmix."""

import hashlib
import subprocess
import tempfile
import unittest
from pathlib import Path

import numpy as np

import voxmix
from voxmix import native


def synthetic_volume(seed: int = 42, channels: int = 2, shape=(14, 70, 74), dtype="<u2") -> np.ndarray:
    rng = np.random.default_rng(seed)
    z, y, x = shape
    zz, yy, xx = np.meshgrid(np.arange(z), np.arange(y), np.arange(x), indexing="ij")
    out = np.zeros((channels, z, y, x), dtype=dtype)
    for c in range(channels):
        base = 400 + 800 * np.exp(-(((xx - 35 - c * 4) ** 2 + (yy - 32) ** 2) / 180.0 + ((zz - 6) ** 2) / 18.0))
        noise = rng.normal(0.0, np.sqrt(np.maximum(base, 1.0)) * 0.6)
        if dtype == "u1":
            vals = np.clip(np.round(base / 12.0 + noise / 6.0), 0, 255).astype("u1")
        else:
            # Make channel 1 intentionally sparse (every 3rd code) to exercise Fenwick sparse expert
            vals = np.clip(np.round(base + noise), 0, 65535).astype("<u2")
            if c == 1:
                vals = (vals // 3) * 3
        out[c] = vals
    return out


class VoxMixTests(unittest.TestCase):
    def test_compress_decompress_roundtrip_16bit_and_8bit(self):
        for dtype in ("<u2", "u1"):
            vol = synthetic_volume(seed=7, channels=2, shape=(10, 48, 52), dtype=dtype)
            for method in ("mix", "context"):
                blob = voxmix.compress(vol, method=method)
                self.assertLess(len(blob), vol.nbytes)
                restored = voxmix.decompress(blob)
                self.assertEqual(restored.shape, vol.shape)
                self.assertEqual(restored.dtype, vol.dtype)
                np.testing.assert_array_equal(restored, vol)

    def test_standalone_cpp_reader_parity(self):
        vol = synthetic_volume(seed=11, channels=2, shape=(10, 40, 44), dtype="<u2")
        blob = voxmix.compress(vol, method="mix")
        with tempfile.TemporaryDirectory(prefix="voxmix-cpp-") as td:
            td = Path(td)
            exe = td / "read_mb"
            mb = td / "sample.mb"
            mb.write_bytes(blob)
            subprocess.run(
                ["c++", "-O3", "-std=c++17", str(native.SRC / "read_mb.cpp"), "-o", str(exe)],
                check=True,
            )
            res = subprocess.run([str(exe), str(mb)], check=True, capture_output=True)
            expected = np.ascontiguousarray(np.moveaxis(vol, 0, -1), dtype="<u2").tobytes()
            self.assertEqual(res.stdout, expected)

    def test_ome_zarr_roundtrip_roi_and_worker_invariance(self):
        vol = synthetic_volume(seed=19, channels=2, shape=(15, 73, 77), dtype="<u2")
        with tempfile.TemporaryDirectory(prefix="voxmix-zarr-") as td:
            td = Path(td)
            digests = {}
            for method in ("mix", "context"):
                for workers in (1, 4):
                    voxmix.set_workers(workers)
                    store = td / f"{method}-w{workers}.ome.zarr"
                    voxmix.write(
                        store,
                        vol,
                        chunks=(6, 32, 32),
                        method=method,
                        name="synthetic",
                        spacing=(0.5, 0.25, 0.25),
                    )
                    arr = voxmix.open_image(store)
                    np.testing.assert_array_equal(arr[:], vol)
                    # Cross-chunk ROI box
                    box = np.s_[1:2, 4:10, 28:40, 29:41]
                    np.testing.assert_array_equal(arr[box], vol[box])
                    # Hash all chunk files to prove worker-count byte invariance
                    h = hashlib.sha256()
                    for p in sorted((store / "0" / "c").rglob("*")):
                        if p.is_file():
                            h.update(str(p.relative_to(store)).encode())
                            h.update(p.read_bytes())
                    digests[(method, workers)] = h.hexdigest()
                self.assertEqual(digests[(method, 1)], digests[(method, 4)])

    def test_corruption_rejected(self):
        vol = synthetic_volume(seed=3, channels=1, shape=(8, 32, 32), dtype="u1")
        blob = bytearray(voxmix.compress(vol, method="mix"))
        blob[-3] ^= 0x55
        with self.assertRaises(ValueError):
            voxmix.decompress(bytes(blob))

    def test_edge_cases_constant_and_extreme_values(self):
        const = np.full((1, 8, 24, 24), 65535, dtype="<u2")
        np.testing.assert_array_equal(voxmix.decompress(voxmix.compress(const, "mix")), const)
        zeros = np.zeros((1, 8, 24, 24), dtype="u1")
        np.testing.assert_array_equal(voxmix.decompress(voxmix.compress(zeros, "context")), zeros)


if __name__ == "__main__":
    unittest.main()

"""CLI for lossless 3D microscopy OME-Zarr v0.5 encoding, decoding, and ROI extraction."""

import argparse
from pathlib import Path

import numpy as np

from . import open_image, set_workers, write


def main(argv=None):
    p = argparse.ArgumentParser(prog="voxmix", description=__doc__)
    s = p.add_subparsers(dest="operation", required=True)

    enc = s.add_parser("encode", help="Encode a CZYX or ZYX .npy volume to an OME-Zarr v0.5 store")
    enc.add_argument("source", type=Path, help="Input .npy file (uint8 or little-endian uint16)")
    enc.add_argument("dest", type=Path, help="Destination .ome.zarr directory (must not exist)")
    enc.add_argument("--workers", type=int, default=4, help="Parallel chunk workers (default: 4)")
    enc.add_argument("--chunks", type=int, nargs=3, metavar=("Z", "Y", "X"), default=(12, 96, 96))
    enc.add_argument("--spacing-um", type=float, nargs=3, metavar=("Z", "Y", "X"))
    enc.add_argument(
        "--method",
        choices=["mix", "context", "shuffle", "bitshuffle"],
        default="mix",
        help="mix (max compression), context (fast archival), or optional blosc2 comparators",
    )

    dec = s.add_parser("decode", help="Decode an OME-Zarr v0.5 store or 3D ROI box to .npy")
    dec.add_argument("source", type=Path, help="Input .ome.zarr directory")
    dec.add_argument("dest", type=Path, help="Destination .npy file (must not exist)")
    dec.add_argument("--workers", type=int, default=4, help="Parallel chunk workers (default: 4)")
    dec.add_argument(
        "--box",
        type=int,
        nargs=8,
        metavar=("C", "Z", "Y", "X", "NC", "NZ", "NY", "NX"),
        help="Optional 4D origin + extent to extract without decoding the full volume",
    )

    info = s.add_parser("info", help="Inspect an OME-Zarr v0.5 store shape, dtype, chunks, and codec")
    info.add_argument("source", type=Path, help="Input .ome.zarr directory")

    args = p.parse_args(argv)
    if args.operation == "info":
        arr = open_image(args.source)
        print(f"path:   {args.source}")
        print(f"shape:  {arr.shape} (CZYX)")
        print(f"dtype:  {arr.dtype}")
        print(f"chunks: {arr.chunks}")
        print(f"codec:  {arr.metadata.codecs}")
        return

    if args.dest.exists():
        p.error(f"Destination already exists: {args.dest}")
    set_workers(args.workers)

    if args.operation == "encode":
        a = np.load(args.source, allow_pickle=False, mmap_mode="r")
        out = write(
            args.dest,
            a,
            chunks=args.chunks,
            spacing=args.spacing_um,
            method=args.method,
            name=args.source.stem,
        )
        print("CZYX", out.shape, out.dtype, "chunks", out.chunks, "method", args.method)
    else:
        a = open_image(args.source)
        sel = tuple(slice(0, n) for n in a.shape)
        if args.box:
            region = list(zip(args.box[:4], args.box[4:], a.shape))
            if any(i < 0 or d < 1 or i + d > n for i, d, n in region):
                p.error("Invalid ROI box")
            sel = tuple(slice(i, i + d) for i, d, _ in region)
        image = a[sel]
        with args.dest.open("xb") as f:
            np.save(f, image, allow_pickle=False)
        print("CZYX", image.shape, image.dtype)


if __name__ == "__main__":
    main()

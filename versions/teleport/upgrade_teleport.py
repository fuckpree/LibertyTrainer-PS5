#!/usr/bin/env python3
"""Upgrade the exact working Full Edition to the waypoint teleport revision."""
import argparse
from datetime import datetime
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

REV = "85fb601a7c10133c43f87ca248d8cdbea8fa4cfe"
HEADER = "glue/rexglue-sdk-main/include/rex/input/ps5/liberty_trainer.h"
NATIVE = "glue/rexglue-sdk-main/gta4-recomp/src/liberty_trainer_native.inl"
EBOOT = "out/ps5/ps5-app/PPSA94004/eboot.bin"
EXPECTED = {
    HEADER: "a5f8051c9910004305df89cc24b8ac3a74376273336a91ae61c2dd88edcab41a",
    NATIVE: "3f4132839d43341af75be2de57e3270e560c5ae44672725bbac9de7faced0075",
}
KIT = Path(__file__).resolve().parent

def digest(data):
    return hashlib.sha256(data).hexdigest()

def write_atomic(path, data):
    fd, name = tempfile.mkstemp(prefix=".liberty-tp-", dir=path.parent)
    try:
        with os.fdopen(fd, "wb") as out:
            out.write(data)
        os.chmod(name, path.stat().st_mode & 0o777)
        os.replace(name, path)
    finally:
        if os.path.exists(name):
            os.unlink(name)

def update(root, apply=False):
    revision = subprocess.check_output(
        ["git", "-C", str(root), "rev-parse", "HEAD"], text=True).strip()
    if revision != REV:
        raise ValueError(f"Unexpected commit {revision}; expected {REV}. Stop.")
    old = {rel: (root / rel).read_bytes() for rel in EXPECTED}
    new = {rel: (KIT / Path(rel).name).read_bytes() for rel in EXPECTED}
    if old == new:
        print("Teleport revision already applied. Nothing changed.")
        return
    for rel, expected in EXPECTED.items():
        if digest(old[rel]) != expected:
            raise ValueError(f"Full Edition fingerprint mismatch: {rel}. No files changed.")
    registry = root / Path(NATIVE).with_name("liberty_trainer_registry.inc")
    if not registry.is_file() or registry.stat().st_size < 10000:
        raise ValueError("Existing native registry missing or incomplete. Stop.")
    if not (root / EBOOT).is_file():
        raise ValueError("Working Full Edition eboot.bin missing; cannot make backup.")
    print("Verified pinned commit and both exact Full Edition source files.")
    if not apply:
        print("Check only. Add --apply to create a backup and update.")
        return
    stamp = datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    backup = root.parent / "backups" / ("LibertyTrainer-Full-" + stamp)
    backup.mkdir(parents=True, exist_ok=False)
    for rel in (*EXPECTED, EBOOT):
        dst = backup / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(root / rel, dst)
    for rel in EXPECTED:
        if (backup / rel).read_bytes() != old[rel]:
            raise ValueError("Backup verification failed; unchanged checkout.")
    if digest((backup / EBOOT).read_bytes()) != digest((root / EBOOT).read_bytes()):
        raise ValueError("Executable backup verification failed; unchanged checkout.")
    print(f"Working Full Edition backup: {backup}")
    changed = []
    try:
        for rel, data in new.items():
            write_atomic(root / rel, data)
            changed.append(rel)
    except Exception:
        for rel in changed:
            write_atomic(root / rel, old[rel])
        raise
    print("Applied teleport revision. Only menu header and native bridge changed.")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checkout", type=Path)
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    try:
        update(args.checkout.resolve(), args.apply)
    except (ValueError, OSError, subprocess.CalledProcessError) as exc:
        print(f"STOP: {exc}", file=sys.stderr)
        return 1
    return 0

if __name__ == "__main__":
    sys.exit(main())

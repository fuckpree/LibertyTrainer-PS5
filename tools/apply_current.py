#!/usr/bin/env python3
"""Apply the current trainer directly to a pinned, locally supplied source checkout."""
from __future__ import annotations
import argparse
from datetime import datetime, timezone
import hashlib
import importlib.util
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
VERSIONS = ROOT / "versions"

def module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    obj = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(obj)
    return obj

v1 = module("v1", VERSIONS / "v0.1/apply_trainer.py")
full = module("full", VERSIONS / "full/upgrade_full.py")
tp = module("tp", VERSIONS / "teleport/upgrade_teleport.py")
REV, HEADER, VM, GATE, REGISTRY = full.REV, full.HEADER, full.VM, full.GATE, full.REGISTRY
EBOOT = tp.EBOOT

def sha(data):
    return hashlib.sha256(data).hexdigest()

def source_files():
    return {
        "liberty_trainer.h": (VERSIONS / "teleport/liberty_trainer.h").read_bytes(),
        "liberty_trainer_native.inl": (VERSIONS / "teleport/liberty_trainer_native.inl").read_bytes(),
        "overlay.inc": (VERSIONS / "full/overlay.inc").read_bytes(),
    }

def plan(root):
    if full.git(root, "rev-parse", "HEAD") != REV:
        raise ValueError(f"Requires exact source commit {REV}. No edits made.")
    files = source_files()
    targets = {HEADER: files["liberty_trainer.h"], GATE: files["liberty_trainer_native.inl"]}
    exists = lambda rel: (root / rel).is_file()
    if exists(HEADER) and exists(GATE):
        current = {rel: (root / rel).read_bytes() for rel in targets}
        registry = root / REGISTRY
        if not registry.is_file() or registry.stat().st_size < 10000:
            raise ValueError("The existing native registry is missing or incomplete.")
        if current == targets:
            return "already current", {}
        if {k: sha(v) for k, v in current.items()} != tp.EXPECTED:
            raise ValueError("Unknown or modified Full Edition trainer. No edits made.")
        return "Full Edition", targets
    if exists(GATE) or exists(REGISTRY):
        raise ValueError("Partially applied native bridge or registry. No edits made.")
    if full.git(root, "status", "--porcelain", "--", VM, GATE, REGISTRY):
        raise ValueError("VM or bridge files have local modifications.")
    if exists(HEADER):
        raw = {p: (root/p).read_bytes() for p in (*full.EXPECTED_V1, VM)}
        hashes = {p: sha(raw[p]) for p in full.EXPECTED_V1}
        if hashes == full.EXPECTED_V1:
            version = 1
        elif hashes == full.EXPECTED_V2:
            version = 2
        else:
            raise ValueError("Unrecognized v0.1/v0.2 source fingerprints. No edits made.")
        registry = full.scan_registry(root)
        return f"v0.{version}", full.transform(raw, version, files, registry)
    if full.git(root, "status", "--porcelain", "--", *v1.FILES, HEADER):
        raise ValueError("Target source files have local modifications.")
    raw = {p: (root/p).read_text(encoding="utf-8") for p in v1.FILES}
    starter = v1.transform(raw, (VERSIONS / "v0.1/liberty_trainer.h").read_text())
    starter = {p: s.encode() for p, s in starter.items()}
    if {p: sha(starter[p]) for p in full.EXPECTED_V1} != full.EXPECTED_V1:
        raise ValueError("Intermediate patch fingerprints did not match.")
    raw = {p: starter[p] for p in full.EXPECTED_V1}
    raw[VM] = (root / VM).read_bytes()
    final = full.transform(raw, 1, files, full.scan_registry(root))
    return "clean pinned checkout", {**starter, **final}

def install(root, changes):
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S-%fZ")
    backup = root.parent / "backups" / f"LibertyTrainer-{stamp}"
    backup.mkdir(parents=True, exist_ok=False)
    previous = {}
    for rel in changes:
        p = root / rel
        if p.is_symlink():
            raise ValueError(f"Refusing symlinked source target {rel}")
        if p.exists():
            previous[rel] = p.read_bytes()
            dst = backup / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(previous[rel])
            if dst.read_bytes() != previous[rel]:
                raise ValueError("Backup verification failed")
    if (root / EBOOT).is_file():
        dst = backup / EBOOT
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(root / EBOOT, dst)
        if sha(dst.read_bytes()) != sha((root / EBOOT).read_bytes()):
            raise ValueError("Executable backup verification failed")
    print(f"Backup: {backup}")
    written = []
    try:
        for rel, data in changes.items():
            p = root / rel
            with tempfile.NamedTemporaryFile(dir=p.parent, prefix=".liberty-", delete=False) as out:
                temp = Path(out.name)
                out.write(data)
            try:
                if p.exists():
                    temp.chmod(p.stat().st_mode & 0o777)
                else:
                    temp.chmod(0o644)
                temp.replace(p)
                written.append(rel)
            finally:
                temp.unlink(missing_ok=True)
    except BaseException:
        for rel in reversed(written):
            p = root / rel
            if rel in previous:
                p.write_bytes(previous[rel])
            else:
                p.unlink(missing_ok=True)
        raise
    print(f"Updated {len(written)} trainer integration files.")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checkout", type=Path)
    parser.add_argument("--apply", action="store_true", help="Without this, only validate.")
    args = parser.parse_args()
    try:
        path = args.checkout.resolve()
        version, changes = plan(path)
        print(f"Verified: {version}; {len(changes)} files to update.")
        if changes and args.apply:
            install(path, changes)
        elif changes:
            print("Check only; run with --apply to update and back up.")
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        print(f"STOP: {error}", file=sys.stderr)
        return 1
    return 0

if __name__ == "__main__":
    sys.exit(main())

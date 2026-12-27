#!/usr/bin/env python3
"""Synthetic upgrade fixture; no game or upstream implementation files."""
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch
import apply_current as u

with TemporaryDirectory() as directory:
    root = Path(directory) / "checkout"
    root.mkdir()
    for rel in u.tp.EXPECTED:
        p = root / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes((u.VERSIONS / "full" / p.name).read_bytes())
    (root / u.REGISTRY).write_bytes(b"x" * 12000)
    exe = root / u.EBOOT
    exe.parent.mkdir(parents=True, exist_ok=True)
    exe.write_bytes(b"synthetic test executable")
    with patch.object(u.full, "git", return_value=u.REV):
        label, changes = u.plan(root)
        assert label == "Full Edition" and len(changes) == 2
        assert all(u.sha((root/p).read_bytes()) == h for p,h in u.tp.EXPECTED.items())
        u.install(root, changes)
        assert u.plan(root) == ("already current", {})
        backups = list((root.parent / "backups").iterdir())
        assert len(backups) == 1 and (backups[0] / u.EBOOT).read_bytes() == exe.read_bytes()
        assert all(u.sha((backups[0]/p).read_bytes()) == h for p,h in u.tp.EXPECTED.items())
        (root / u.HEADER).write_text("modified source")
        try:
            u.plan(root)
        except ValueError:
            pass
        else:
            raise AssertionError("Unknown source should fail")
print("Unified installer: backup, exact upgrade, already-current and mismatch guards PASS")

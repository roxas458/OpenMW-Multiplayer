"""Compare exact ordered data-root inventories; not a VFS or network handshake.
Use only selected game/mod data directories, not a home directory or save profile.
No game data is copied; the output contains relative filenames and SHA-256 hashes.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import stat
import sys

def checked(path):
    info = path.lstat()
    if stat.S_ISLNK(info.st_mode) or getattr(info, "st_file_attributes", 0) & 0x400:
        raise ValueError(f"Link or reparse point is not supported: {path.name}")
    return info

def inventory(roots):
    result = []
    for root in roots:
        root = Path(root)
        if not stat.S_ISDIR(checked(root).st_mode):
            raise ValueError("Expected data directory")
        files = {}
        def on_error(error):
            raise error
        for parent, dirs, names in os.walk(root, followlinks=False, onerror=on_error):
            parent = Path(parent)
            for name in dirs:
                if not stat.S_ISDIR(checked(parent / name).st_mode):
                    raise ValueError("Non-directory entry")
            for name in names:
                path = parent / name
                before = checked(path)
                if not stat.S_ISREG(before.st_mode):
                    raise ValueError("Non-regular resource")
                relative = path.relative_to(root).as_posix()
                key = relative.casefold()
                if key in files:
                    raise ValueError(f"Case-colliding resource: {relative}")
                digest = hashlib.sha256()
                with path.open("rb") as stream:
                    for chunk in iter(lambda: stream.read(1024 * 1024), b""):
                        digest.update(chunk)
                after = checked(path)
                if (before.st_size, before.st_mtime_ns, before.st_ino) != (after.st_size, after.st_mtime_ns, after.st_ino):
                    raise ValueError(f"Resource changed during scan: {relative}")
                files[key] = [relative, before.st_size, digest.hexdigest()]
        result.append([files[key] for key in sorted(files)])
    return {"schema": 1, "roots": result}

def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("roots", nargs="+", type=Path, help="Game/mod data roots in actual configured order")
    parser.add_argument("--expected", type=Path, help="Compare against previously exported JSON")
    args = parser.parse_args(argv)
    try:
        actual = inventory(args.roots)
        if args.expected is None:
            print(json.dumps(actual, ensure_ascii=True, indent=2))
            return 0
        expected = json.loads(args.expected.read_text(encoding="utf-8-sig"))
        if expected != actual:
            print("RESOURCE_INVENTORY_MISMATCH: roots/order, names, size or content differs", file=sys.stderr)
            return 2
        print("RESOURCE_INVENTORY_MATCH")
        return 0
    except (OSError, ValueError) as error:
        print(f"Resource inventory failed: {error}", file=sys.stderr)
        return 1

if __name__ == "__main__":
    raise SystemExit(main())

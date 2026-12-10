#!/usr/bin/env python3
"""Set the persistent boot preference in an existing options file while the game is closed."""
import argparse
import os
from pathlib import Path
from tempfile import NamedTemporaryFile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("options", type=Path, help="options in the game's save folder")
    parser.add_argument("value", choices=("on", "off"))
    args = parser.parse_args()
    path = args.options
    if not path.is_file():
        parser.error("save preferences once with DEFAULTS in the pause menu, then close the game")
    data = bytearray(path.read_bytes())
    if len(data) == 39 and data[:2] == bytes((39, 1)):
        data[:2] = bytes((40, 2))
        data.append(0)
    elif not ((len(data) == 40 and data[:2] == bytes((40, 2))) or
              (len(data) == 41 and data[:2] == bytes((41, 3)) and data[40] <= 1)) or data[39] > 1:
        parser.error("unknown options format; not changed")
    data[39] = int(args.value == "on")
    with NamedTemporaryFile(dir=path.parent, delete=False) as f:
        tmp = Path(f.name)
    try:
        tmp.write_bytes(data)
        os.chmod(tmp, path.stat().st_mode & 0o777)
        tmp.replace(path)
    finally:
        tmp.unlink(missing_ok=True)


if __name__ == "__main__":
    main()

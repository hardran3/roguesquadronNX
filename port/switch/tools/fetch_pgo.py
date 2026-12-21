#!/usr/bin/env python3
"""Copies the Switch PGO streams from FTP into a folder under logs/ (leaves console files alone).

  python3 port/switch/tools/fetch_pgo.py logs/switch-pgo-1 [--host 192.168.0.78] [--port 5000]

Then merge them with:
  python3 port/switch/tools/pgo_merge.py logs/switch-pgo-1 --all --gen-build port/switch/build-pgo-gen/rs64recomp.nro
"""
import argparse
import ftplib
import re
import sys
from pathlib import Path

DEFAULT_HOST = "192.168.0.78"
DEFAULT_PORT = 5000
DEFAULT_REMOTE_DIR = "/switch/rs64recomp/pgo"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("dest", help="local folder for the streams (for example logs/switch-pgo-1)")
    parser.add_argument("--host", default=DEFAULT_HOST)
    parser.add_argument("--port", type=int, default=DEFAULT_PORT)
    parser.add_argument("--remote-dir", default=DEFAULT_REMOTE_DIR)
    args = parser.parse_args()

    dest = Path(args.dest)
    dest.mkdir(parents=True, exist_ok=True)
    ftp = ftplib.FTP()
    try:
        ftp.connect(args.host, args.port, timeout=15)
        ftp.login()
        names = []
        ftp.retrlines(f"LIST {args.remote_dir}", names.append)
        files = []
        for line in names:
            parts = line.split(None, 8)
            if len(parts) < 9:
                continue
            name = parts[8].strip()
            if re.fullmatch(r"rs64_pgo_\d+\.stream", name):
                files.append((name, int(parts[4])))
        if not files:
            print(f"No rs64_pgo_*.stream in {args.remote_dir} on {args.host}:{args.port}.")
            return 1
        for name, size in sorted(files):
            remote = f"{args.remote_dir}/{name}"
            local = dest / name
            with local.open("wb") as handle:
                ftp.retrbinary(f"RETR {remote}", handle.write)
            print(f"{name}: {local.stat().st_size} bytes (remote {size})")
        return 0
    finally:
        try:
            ftp.quit()
        except Exception:
            pass


if __name__ == "__main__":
    sys.exit(main())

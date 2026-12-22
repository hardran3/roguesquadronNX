#!/usr/bin/env python3
"""Upload the Switch app, the run env file and staged mods to the SD card by FTP.

Default host: 192.168.0.78:5000, anonymous, folder /switch/rs64recomp.
The app goes to the root; the env file goes to config/roguesq_env.txt; mods go to mods/
(folder mods as folders, .nrm files as files). Existing files in mods/ are kept.
Retries when the Switch is asleep or the network is busy. Checks the size on the SD card after each file.

Examples:
    python3 port/switch/tools/upload.py --run 127
    python3 port/switch/tools/upload.py --nro port/switch/build-release/rs64recomp.nro --only-nro --with-mods
    python3 port/switch/tools/upload.py --run 128 --with-mods
    python3 port/switch/tools/upload.py --only-mods --mods port/switch/stage/mods
"""
import argparse
import ftplib
import hashlib
import os
import sys
import time

DEFAULT_NRO = "port/switch/build-pgo-use-heavy-diag/rs64recomp.nro"
REMOTE_DIR = "/switch/rs64recomp"
STAGE_MODS = "port/switch/stage/mods"


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def _cwd(ftp, path):
    ftp.cwd("/")
    for part in path.strip("/").split("/"):
        ftp.cwd(part)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--host", default="192.168.0.78")
    ap.add_argument("--port", type=int, default=5000)
    ap.add_argument("--run", type=int, help="shortcut for --env logs/switch-run<N>/roguesq_env.txt")
    ap.add_argument("--nro", default=DEFAULT_NRO)
    ap.add_argument("--env", help="path to roguesq_env.txt (default: from --run)")
    ap.add_argument("--only-env", action="store_true", help="do not upload the NRO")
    ap.add_argument("--only-nro", action="store_true", help="do not upload the env file")
    ap.add_argument("--mods", help="upload staged mods from this folder into mods/ (keeps existing user mods)")
    ap.add_argument("--with-mods", action="store_true", help=f"same as --mods {STAGE_MODS}")
    ap.add_argument("--only-mods", action="store_true", help="upload only the staged mods")
    ap.add_argument("--tries", type=int, default=8)
    ap.add_argument("--wait", type=float, default=4.0, help="seconds between tries")
    args = ap.parse_args()

    env = args.env or (f"logs/switch-run{args.run}/roguesq_env.txt" if args.run else None)
    mods_dir = args.mods or (STAGE_MODS if args.with_mods else None)
    files = []
    if not args.only_env and not args.only_mods:
        files.append((args.nro, "rs64recomp.nro"))
    if not args.only_nro and not args.only_mods:
        if not env:
            ap.error("give --run N or --env PATH (or use --only-nro or --only-mods)")
        files.append((env, "config/roguesq_env.txt"))
    if args.only_mods and not mods_dir:
        ap.error("--only-mods needs --mods PATH or --with-mods")
    if mods_dir:
        if not os.path.isdir(mods_dir):
            print(f"missing mods folder: {mods_dir}")
            return 2
        for entry in sorted(os.listdir(mods_dir)):
            path = os.path.join(mods_dir, entry)
            if os.path.isfile(path):
                files.append((path, "mods/" + entry))
            elif os.path.isdir(path):
                for base, dirs, names in os.walk(path):
                    dirs.sort()
                    for name in sorted(names):
                        full = os.path.join(base, name)
                        rel = os.path.relpath(full, mods_dir).replace(os.sep, "/")
                        files.append((full, "mods/" + rel))

    if not files:
        ap.error("nothing to upload")

    for src, _ in files:
        if not os.path.isfile(src):
            print(f"missing file: {src}")
            return 2

    for attempt in range(1, args.tries + 1):
        try:
            ftp = ftplib.FTP()
            ftp.connect(args.host, args.port, timeout=15)
            ftp.login("anonymous", "anonymous")
            ftp.cwd(REMOTE_DIR)
            for src, name in files:
                _cwd(ftp, REMOTE_DIR)
                parts = name.split("/")
                for part in parts[:-1]:
                    try:
                        ftp.cwd(part)
                    except ftplib.error_perm:
                        ftp.mkd(part)
                        ftp.cwd(part)
                leaf = parts[-1]
                with open(src, "rb") as f:
                    ftp.storbinary("STOR " + leaf, f)
                remote = ftp.size(leaf)
                local = os.path.getsize(src)
                if remote != local:
                    raise RuntimeError(f"{name}: remote size {remote} != local size {local}")
                print(f"sent {name}: {local} bytes, sha256 {sha256(src)}")
                _cwd(ftp, REMOTE_DIR)
            ftp.quit()
            return 0
        except Exception as e:
            print(f"try {attempt}/{args.tries}: {type(e).__name__}: {e}")
            if attempt < args.tries:
                time.sleep(args.wait)

    print("UPLOAD FAILED")
    return 1


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Merges Switch PGO stream files into the profile folder for RS64_PGO=use.

Adapted from Renut's tools/pgo_merge.py (same project family, GPL-3.0).

The instrumented build (RS64_PGO=generate) writes sdmc:/switch/rs64recomp/pgo/rs64_pgo_<N>.stream every 60 seconds
and on exit. Copy that folder to the PC, then run:

  python3 port/switch/tools/pgo_merge.py <folder with .stream files> [<profile folder>] [--gen-build <NRO>] [--all]

The profile folder defaults to port/pgo (the build's RS64_PGO_DIR). Streams name files in the profile folder of the
PC/container path that built the instrumented NRO (/work/port/pgo), so when the toolchain is only in the devkitPro
container this script runs gcov-tool there with the repository mounted at /work.

merge-stream ADDS to .gcda files already there, so this stops when the profile folder already has .gcda files.
Pass --all for several sessions of the SAME instrumented build (for example 1X and 2X). Never mix streams from
different builds.
"""
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
DEFAULT_PROFILE_DIR = os.path.join(REPO_ROOT, 'port', 'pgo')
LOCAL_TOOL = os.path.join(os.environ.get('DEVKITPRO', '/opt/devkitpro'),
                          'devkitA64', 'bin', 'aarch64-none-elf-gcov-tool')
CONTAINER_IMAGE = os.environ.get('RS64_PODMAN_IMAGE', 'docker.io/devkitpro/devkita64')


def container_prefix():
    """Runs the tool inside devkitPro's container with the repository at /work (the instrumented build path)."""
    return [
        'podman', 'run', '--rm',
        '-v', f'{REPO_ROOT}:/work',
        '-w', '/work',
        CONTAINER_IMAGE,
        'bash', '-lc',
        'export DEVKITPRO=/opt/devkitpro; '
        'export PATH=/opt/devkitpro/devkitA64/bin:/opt/devkitpro/portlibs/switch/bin:$PATH; '
        'exec aarch64-none-elf-gcov-tool merge-stream "$1"',
        'merge',
    ]


def merge_stream(stream_path):
    if os.path.exists(LOCAL_TOOL):
        return subprocess.run([LOCAL_TOOL, 'merge-stream', stream_path]).returncode
    # The container sees only the repository at /work. Streams must be inside it.
    rel = os.path.relpath(os.path.abspath(stream_path), REPO_ROOT)
    if rel.startswith('..'):
        sys.exit(f'stream is outside the repository, cannot mount it at /work: {stream_path}')
    stream_in_container = '/work/' + rel.replace(os.sep, '/')
    return subprocess.run(container_prefix() + [stream_in_container]).returncode


def main():
    args = sys.argv[1:]
    many = '--all' in args
    args = [a for a in args if a != '--all']
    gen_build = None
    if '--gen-build' in args:
        i = args.index('--gen-build')
        if i + 1 >= len(args):
            sys.exit('--gen-build needs the instrumented NRO path')
        gen_build = args[i + 1]
        del args[i:i + 2]
    if not args:
        sys.exit(__doc__)
    streams = os.path.abspath(args[0])
    out = os.path.abspath(args[1]) if len(args) > 1 else DEFAULT_PROFILE_DIR
    files = sorted(f for f in os.listdir(streams) if f.startswith('rs64_pgo_') and f.endswith('.stream'))
    if not files:
        sys.exit('no rs64_pgo_*.stream in ' + streams)
    for f in files:
        print('  %s written %s' % (f, time.strftime('%Y-%m-%d %H:%M',
                                                    time.localtime(os.path.getmtime(os.path.join(streams, f))))))
    if len(files) > 1 and not many:
        sys.exit(f'{len(files)} streams in {streams}: pass --all only for sessions of the SAME instrumented build')
    if gen_build:
        if not os.path.exists(gen_build):
            sys.exit('--gen-build: no such file ' + gen_build)
        built = os.path.getmtime(gen_build)
        old = [f for f in files if os.path.getmtime(os.path.join(streams, f)) < built]
        if old:
            sys.exit('stream(s) older than the instrumented build %s (%s): %s' % (
                gen_build, time.strftime('%Y-%m-%d %H:%M', time.localtime(built)), ', '.join(old)))
    os.makedirs(out, exist_ok=True)
    if any(f.endswith('.gcda') for _, _, fs in os.walk(out) for f in fs):
        sys.exit(out + ' already has .gcda files: move them aside first (merge-stream would add to them)')
    if not os.path.exists(LOCAL_TOOL):
        print('gcov-tool not on the host; merging with podman image ' + CONTAINER_IMAGE)
    for f in files:
        path = os.path.join(streams, f)
        print('merging %s (%.1f MB)' % (f, os.path.getsize(path) / 1048576.0), flush=True)
        if merge_stream(path):
            sys.exit('gcov-tool merge-stream failed on ' + path)
    count = sum(1 for _, _, fs in os.walk(out) for f in fs if f.endswith('.gcda'))
    if not count:
        sys.exit(f'no .gcda file in {out} after merging: streams name another profile folder '
                 f'(expected /work/port/pgo from the container build)')
    r = subprocess.run([sys.executable, os.path.join(HERE, 'pgo_summary.py'), out, str(len(files))])
    if r.returncode:
        sys.exit('pgo_summary.py failed')
    print('%d session(s) merged into %d file(s) in %s' % (len(files), count, out))


if __name__ == '__main__':
    main()

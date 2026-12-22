#!/usr/bin/env python3
"""Fetch Switch app logs and print quick frame-time summaries.

The game writes one [frameprof] line per second plus [frameprof HITCH] lines to
logs/rs64recomp.err.log. This script reads an existing run directory, or fetches the
current app logs over FTP into the next logs/switch-runNN directory and reads it.

Usage:
  python3 port/switch/tools/analyze_frames.py
  python3 port/switch/tools/analyze_frames.py logs/switch-run79
  python3 port/switch/tools/analyze_frames.py --fetch --clean-remote
  python3 port/switch/tools/analyze_frames.py --fetch-only --dest logs/switch-run81/1x

--fetch never deletes console files unless --clean-remote is also given. Only
rs64recomp*.log files are deleted, after all fetched files are saved locally.
--dest saves into an explicit directory instead of creating the next run folder.
"""

from __future__ import annotations

import argparse
import ftplib
import math
import posixpath
import re
import statistics
import sys
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
LOGS_DIR = ROOT / "logs"
DEFAULT_FTP_HOST = "192.168.0.78"
DEFAULT_FTP_PORT = 5000
DEFAULT_FTP_DIR = "/switch/rs64recomp"

FRAMEPROF_RE = re.compile(
    r"^\[frameprof\] present=([0-9.]+) fps display=([0-9.]+) fps \| "
    r"period ms min/avg/max=([0-9.]+)/([0-9.]+)/([0-9.]+) \| "
    r"dl us/frame=([0-9.]+) tasks/frame=([0-9.]+) \| "
    r"present us avg/max=([0-9.]+)/([0-9.]+) \| other ms/frame=([0-9.]+)"
)
HITCH_RE = re.compile(
    r"^\[frameprof HITCH\] period=([0-9.]+)ms walk_last=([0-9.]+)ms "
    r"snap=([0-9.]+)ms present=([0-9.]+)ms"
)
SYNCPROF_RE = re.compile(
    r"^\[syncprof\] fullSync ([0-9.]+) ms/s over ([0-9]+) calls "
    r"\(avg ([0-9.]+) ms/call\) \| ([0-9.]+) ms/frame \| walk ([0-9.]+) ms/frame"
)
WAITPROF_RE = re.compile(
    r"^\[waitprof\] walk total=([0-9.]+) wait=([0-9.]+) compute=([0-9.]+) "
    r"\(([^)]*)\) \| fsync total=([0-9.]+) wait=([0-9.]+) compute=([0-9.]+) "
    r"\(([^)]*)\) ms/frame"
)
THREADS_RE = re.compile(
    r"^\[threads\] game ([0-9]+)%, gfx ([0-9]+)%, rsp ([0-9]+)%, vi ([0-9]+)%, "
    r"timer ([0-9]+)%, main ([0-9]+)%, rt64 ([0-9]+)%"
)
SETTINGS_RE = re.compile(r"^\[settings\] roguesq_video\.json: ([A-Za-z0-9_]+): (.*) -> (.*)$")
SWITCH_GFX_RE = re.compile(
    r"^\[RT64\] Switch: deko3d, resolution ([^,]+), ([^,]+), hud=([^,]+), threePoint=(\S+)"
)
SHADER_FINAL_RE = re.compile(r"^\[shader-cache\] ([0-9]+) compiled this run, longest ([0-9.]+) ms")
SHADER_STEP_RE = re.compile(r"^\[shader-cache\] ([0-9]+) compiled, longest ([0-9.]+) ms")
VIDEO_SETTINGS_RE = re.compile(r"^\[RT64\] video settings: (.+)$")


@dataclass
class Window:
    idx: int
    present: float
    display: float
    period_min: float
    period_avg: float
    period_max: float
    dl_us: float
    tasks: float
    present_avg_us: float
    present_max_us: float
    other_ms: float
    phase: int


@dataclass
class Hitch:
    t: int
    period: float
    walk: float
    snap: float
    present: float
    phase: int


@dataclass
class Phase:
    phase_id: int
    label: str
    start: int = 0
    end: int = 0
    windows: list[Window] = field(default_factory=list)
    hitch_count: int = 0


@dataclass
class ParsedRun:
    path: Path
    files: list[Path]
    windows: list[Window] = field(default_factory=list)
    hitches: list[Hitch] = field(default_factory=list)
    phases: list[Phase] = field(default_factory=list)
    syncs: list[dict[str, float]] = field(default_factory=list)
    waits: list[dict[str, float]] = field(default_factory=list)
    threads: list[dict[str, float]] = field(default_factory=list)
    settings_changes: list[tuple[int, str, str, str]] = field(default_factory=list)
    config_line: str = ""
    video_settings: str = ""
    shader_final: str = ""
    shader_step: str = ""
    exit_lines: list[str] = field(default_factory=list)
    crash_nonempty: bool = False


def normalize_res(text: str) -> str:
    text = text.strip().rstrip("xX").lower()
    try:
        value = float(text)
        if value.is_integer():
            return f"{int(value)}X"
        return f"{value:g}X"
    except ValueError:
        return text


def parse_number_map(text: str) -> dict[str, float]:
    result: dict[str, float] = {}
    for item in text.split():
        if "=" not in item:
            continue
        key, value = item.split("=", 1)
        try:
            result[key] = float(value)
        except ValueError:
            pass
    return result


def mean(values: list[float]) -> float:
    return sum(values) / len(values) if values else 0.0


def percentile(values: list[float], p: float) -> float:
    if not values:
        return 0.0
    ordered = sorted(values)
    if len(ordered) == 1:
        return ordered[0]
    pos = (len(ordered) - 1) * p / 100.0
    low = int(math.floor(pos))
    high = int(math.ceil(pos))
    if low == high:
        return ordered[low]
    return ordered[low] + (ordered[high] - ordered[low]) * (pos - low)


def stat_line(values: list[float], unit: str = "") -> str:
    if not values:
        return "n/a"
    return (
        f"median={statistics.median(values):.1f}{unit} "
        f"mean={mean(values):.1f}{unit} "
        f"p10={percentile(values, 10):.1f}{unit} "
        f"p90={percentile(values, 90):.1f}{unit} "
        f"min={min(values):.1f}{unit} max={max(values):.1f}{unit}"
    )


def select_log_files(target: Path) -> list[Path]:
    if target.is_file():
        return [target]
    txt_files = sorted(target.glob("*.txt"))
    if txt_files:
        files = txt_files
    else:
        files = sorted(target.glob("*.log"))
    return sorted(files, key=lambda p: (0 if "err" in p.name.lower() else 1, p.name))


def parse_run(target: Path) -> ParsedRun:
    run = ParsedRun(path=target, files=select_log_files(target))
    current_res = "?"
    display_settings: dict[str, str] = {}
    phase_break = False
    next_phase_id = 0
    current_phase_id = 0
    current_phase = Phase(0, "?")

    def ensure_phase(start: int) -> Phase:
        nonlocal current_phase
        if not run.phases:
            current_phase = Phase(0, current_res)
            current_phase.start = start
            run.phases.append(current_phase)
            return current_phase
        if phase_break:
            current_phase = Phase(len(run.phases), current_res)
            current_phase.start = start
            run.phases.append(current_phase)
        return current_phase

    for file in run.files:
        try:
            text = file.read_text(encoding="utf-8", errors="replace")
        except OSError as exc:
            print(f"warning: cannot read {file}: {exc}", file=sys.stderr)
            continue
        if file.name.endswith(".crash.log.txt") or file.name == "rs64recomp.crash.log":
            run.crash_nonempty = run.crash_nonempty or bool(text.strip())

        for line in text.splitlines():
            if line.startswith("[frameprof]"):
                m = FRAMEPROF_RE.match(line)
                if not m:
                    continue
                values = [float(x) for x in m.groups()]
                idx = len(run.windows) + 1
                if phase_break or not run.phases:
                    phase = ensure_phase(idx)
                    phase_break = False
                else:
                    phase = current_phase
                w = Window(
                    idx=idx,
                    present=values[0],
                    display=values[1],
                    period_min=values[2],
                    period_avg=values[3],
                    period_max=values[4],
                    dl_us=values[5],
                    tasks=values[6],
                    present_avg_us=values[7],
                    present_max_us=values[8],
                    other_ms=values[9],
                    phase=phase.phase_id,
                )
                run.windows.append(w)
                phase.windows.append(w)
                phase.end = idx
            elif line.startswith("[frameprof HITCH]"):
                m = HITCH_RE.match(line)
                if not m:
                    continue
                t = len(run.windows) + 1
                h = Hitch(
                    t=t,
                    period=float(m.group(1)),
                    walk=float(m.group(2)),
                    snap=float(m.group(3)),
                    present=float(m.group(4)),
                    phase=current_phase.phase_id,
                )
                run.hitches.append(h)
                if run.phases:
                    run.phases[h.phase].hitch_count += 1
            elif line.startswith("[syncprof]"):
                m = SYNCPROF_RE.match(line)
                if m:
                    run.syncs.append({
                        "ms_per_s": float(m.group(1)),
                        "calls": float(m.group(2)),
                        "avg_call_ms": float(m.group(3)),
                        "ms_per_frame": float(m.group(4)),
                        "walk_ms_per_frame": float(m.group(5)),
                    })
            elif line.startswith("[waitprof]"):
                m = WAITPROF_RE.match(line)
                if m:
                    entry = {
                        "walk_total": float(m.group(1)),
                        "walk_wait": float(m.group(2)),
                        "walk_compute": float(m.group(3)),
                        "fsync_total": float(m.group(5)),
                        "fsync_wait": float(m.group(6)),
                        "fsync_compute": float(m.group(7)),
                    }
                    for prefix, text_cats in (("walk", m.group(4)), ("fsync", m.group(8))):
                        for key, value in parse_number_map(text_cats).items():
                            entry[f"{prefix}_{key}"] = value
                    run.waits.append(entry)
            elif line.startswith("[threads]"):
                m = THREADS_RE.match(line)
                if m:
                    names = ("game", "gfx", "rsp", "vi", "timer", "main", "rt64")
                    run.threads.append({name: float(m.group(i + 1)) for i, name in enumerate(names)})
            elif line.startswith("[settings]"):
                m = SETTINGS_RE.match(line)
                if m:
                    key, old, new = m.groups()
                    run.settings_changes.append((len(run.windows), key, old, new))
                    display_settings[key] = new
                    if key == "resolutionScale":
                        new_res = normalize_res(new)
                        if new_res != current_res:
                            current_res = new_res
                            if run.windows:
                                phase_break = True
            elif line.startswith("[RT64] Switch: deko3d"):
                m = SWITCH_GFX_RE.match(line)
                if m:
                    new_res = normalize_res(m.group(1))
                    if new_res != current_res:
                        current_res = new_res
                        if run.windows:
                            phase_break = True
                    if not run.config_line:
                        run.config_line = line
            elif line.startswith("[RT64] video settings:"):
                m = VIDEO_SETTINGS_RE.match(line)
                if m and not run.video_settings:
                    run.video_settings = m.group(1)
            elif line.startswith("[shader-cache]"):
                m = SHADER_FINAL_RE.match(line)
                if m:
                    run.shader_final = f"{m.group(1)} compiled, longest {m.group(2)} ms"
                else:
                    m = SHADER_STEP_RE.match(line)
                    if m:
                        run.shader_step = f"{m.group(1)} compiled, longest {m.group(2)} ms"
            elif "[CVNX] step: back to the loader" in line or "game threads stopped" in line:
                run.exit_lines.append(line.strip())

    for phase in run.phases:
        phase.label = phase.label or "?"
    return run


def bucket_size(total: int) -> int:
    if total <= 0:
        return 5
    target = max(5, math.ceil(total / 30.0 / 5.0) * 5)
    for size in (5, 10, 15, 20, 30, 45, 60, 90, 120, 180, 300, 600):
        if size >= target:
            return size
    return target


def print_report(run: ParsedRun, bucket_override: int | None, show_timeline: bool) -> bool:
    if not run.windows:
        print(f"== {run.path} ==")
        print("No [frameprof] lines found.")
        return False

    windows = run.windows
    total = len(windows)
    print(f"== {run.path} ==")
    if run.files:
        print("logs: " + ", ".join(p.name for p in run.files))
    if run.config_line:
        print("config: " + run.config_line.removeprefix("[RT64] Switch: deko3d, "))
    if run.video_settings:
        wanted = ("resolutionScale", "widescreen", "hudPlacement", "legacyTerrain",
                  "framebufferWriteback", "frameInterpolation", "targetFramerate")
        pairs = []
        for key in wanted:
            m = re.search(rf"(?:^|\s){re.escape(key)}=(\S+)", run.video_settings)
            if m:
                pairs.append(f"{key}={m.group(1)}")
        if pairs:
            print("settings: " + " ".join(pairs))
    print(f"time: {total} one-second windows (~{total} s), hitches: {len(run.hitches)} "
          f"({len(run.hitches) / total:.1f}/s)")

    print("present fps: " + stat_line([w.present for w in windows]))
    display_values = [w.display for w in windows if w.display > 0]
    if display_values:
        print("display fps: " + stat_line(display_values))
    print("period avg ms: " + stat_line([w.period_avg for w in windows]))
    print("window max ms: " + stat_line([w.period_max for w in windows]))
    print("dl ms/frame: " + stat_line([w.dl_us / 1000.0 for w in windows]))
    print("other ms/frame: " + stat_line([w.other_ms for w in windows]))
    print("present avg us: " + stat_line([w.present_avg_us for w in windows]))

    if run.hitches:
        hp = [h.period for h in run.hitches]
        hw = [h.walk for h in run.hitches]
        hs = [h.snap for h in run.hitches]
        hpres = [h.present for h in run.hitches]
        print("hitch period ms: " + stat_line(hp))
        print("hitch walk_last ms: " + stat_line(hw))
        print("hitch snap ms: " + stat_line(hs))
        print("hitch present ms: " + stat_line(hpres))
        worst = sorted(run.hitches, key=lambda h: h.period, reverse=True)[:5]
        print("worst hitches: " + "; ".join(
            f"t~{h.t}s {h.period:.1f}ms (walk {h.walk:.1f}, snap {h.snap:.1f}, present {h.present:.2f})"
            for h in worst
        ))

    if run.phases:
        print("\nBy resolution phase:")
        print(f"  {'res':<5} {'windows':>7} {'sec':>11} {'fps avg':>8} {'fps p10':>8} "
              f"{'fps p90':>8} {'period':>7} {'dl ms':>6} {'other ms':>8} {'hitches':>7}")
        for phase in run.phases:
            if not phase.windows:
                continue
            fps = [w.present for w in phase.windows]
            print(f"  {phase.label:<5} {len(phase.windows):>7d} "
                  f"{phase.start:>5d}-{phase.end:<5d} {mean(fps):>8.1f} "
                  f"{percentile(fps, 10):>8.1f} {percentile(fps, 90):>8.1f} "
                  f"{statistics.median([w.period_avg for w in phase.windows]):>7.1f} "
                  f"{statistics.median([w.dl_us / 1000.0 for w in phase.windows]):>6.1f} "
                  f"{statistics.median([w.other_ms for w in phase.windows]):>8.1f} "
                  f"{phase.hitch_count:>7d}")

    if run.settings_changes:
        print("\nSettings changes (after ~N s):")
        for at, key, old, new in run.settings_changes:
            print(f"  ~{at:>4d}s  {key}: {old} -> {new}")

    if run.threads:
        keys = run.threads[0].keys()
        parts = [f"{key} {mean([t.get(key, 0.0) for t in run.threads]):.0f}%" for key in keys]
        print("\nthreads avg: " + ", ".join(parts))
    if run.syncs:
        keys = run.syncs[0].keys()
        parts = []
        for key in keys:
            unit = ""
            if key in ("ms_per_s", "ms_per_frame", "walk_ms_per_frame", "avg_call_ms"):
                unit = "ms"
            elif key == "calls":
                unit = "/s"
            parts.append(f"{key} {mean([s.get(key, 0.0) for s in run.syncs]):.2f}{unit}")
        print("sync avg: " + ", ".join(parts))
    if run.waits:
        keys = ["walk_total", "walk_wait", "walk_compute", "fsync_total", "fsync_wait", "fsync_compute"]
        cats = sorted({k for e in run.waits for k in e if k not in keys})
        parts = [f"{k} {mean([e.get(k, 0.0) for e in run.waits]):.2f}ms" for k in keys]
        print("wait avg: " + ", ".join(parts))
        if cats:
            print("wait cats avg: " + ", ".join(
                f"{k} {mean([e.get(k, 0.0) for e in run.waits]):.2f}ms" for k in cats
            ))
    if run.shader_final or run.shader_step:
        print("shader cache: " + (run.shader_final or run.shader_step))
    if run.exit_lines:
        print("exit: " + " | ".join(run.exit_lines))
    print("crash log: " + ("NOT EMPTY" if run.crash_nonempty else "empty"))

    if show_timeline:
        size = bucket_override or bucket_size(total)
        print(f"\nTimeline ({size}s buckets):")
        print(f"  {'sec':>11} {'fps avg':>8} {'fps min':>8} {'fps max':>8} "
              f"{'display':>7} {'period':>7} {'max ms':>7} {'dl ms':>6} {'other ms':>8} {'hitches':>7}")
        for start in range(0, total, size):
            end = min(total, start + size)
            chunk = windows[start:end]
            if not chunk:
                continue
            fps = [w.present for w in chunk]
            disp = [w.display for w in chunk if w.display > 0]
            hitch_count = sum(1 for h in run.hitches if start + 1 <= h.t <= end)
            print(f"  {start + 1:>5d}-{end:<5d} {mean(fps):>8.1f} {min(fps):>8.1f} "
                  f"{max(fps):>8.1f} {mean(disp):>7.1f} "
                  f"{mean([w.period_avg for w in chunk]):>7.1f} "
                  f"{max(w.period_max for w in chunk):>7.1f} "
                  f"{mean([w.dl_us / 1000.0 for w in chunk]):>6.1f} "
                  f"{mean([w.other_ms for w in chunk]):>8.1f} {hitch_count:>7d}")
    print()
    return True


def next_run_dir() -> Path:
    highest = 0
    if LOGS_DIR.is_dir():
        for child in LOGS_DIR.iterdir():
            m = re.fullmatch(r"switch-run(\d+)", child.name)
            if m and child.is_dir():
                highest = max(highest, int(m.group(1)))
    return LOGS_DIR / f"switch-run{highest + 1}"


def list_remote_files(ftp: ftplib.FTP, remote_dir: str) -> list[str]:
    lines: list[str] = []
    ftp.retrlines(f"LIST {remote_dir}", lines.append)
    names: list[str] = []
    for line in lines:
        if not line.startswith("-"):
            continue
        parts = line.split(None, 8)
        if len(parts) >= 9:
            names.append(parts[8])
    return names


def save_file(ftp: ftplib.FTP, remote: str, local: Path) -> None:
    local.parent.mkdir(parents=True, exist_ok=True)
    with local.open("wb") as f:
        ftp.retrbinary(f"RETR {remote}", f.write)


def fetch_logs(host: str, port: int, remote_dir: str, clean_remote: bool,
               dest: Path | None = None) -> Path | None:
    ftp = ftplib.FTP()
    try:
        ftp.connect(host, port, timeout=15)
        ftp.login()
        logs_dir = posixpath.join(remote_dir, "logs")
        config_dir = posixpath.join(remote_dir, "config")
        try:
            names = list_remote_files(ftp, logs_dir)
        except Exception:
            names = []
        using_logs_dir = bool(names)
        if not using_logs_dir:
            # Older builds kept the logs in the root folder.
            logs_dir = remote_dir
            names = list_remote_files(ftp, logs_dir)
        remote_logs = sorted(n for n in names if n.startswith("rs64recomp") and n.endswith(".log"))
        if not remote_logs:
            print(f"No rs64recomp app logs found in {logs_dir} on {host}:{port}.")
            return None

        run_dir = dest if dest is not None else next_run_dir()
        run_dir.mkdir(parents=True, exist_ok=True)
        fetched_logs: list[str] = []
        fetched_other: list[str] = []
        for name in remote_logs:
            remote = posixpath.join(logs_dir, name)
            dest_dir = run_dir / "prev" if ".prev." in name else run_dir
            raw_path = dest_dir / name
            save_file(ftp, remote, raw_path)
            data = raw_path.read_bytes()
            raw_path.with_name(raw_path.name + ".txt").write_bytes(data.replace(b"\0", b""))
            fetched_logs.append(name)
            print(f"saved {remote} -> {raw_path.relative_to(ROOT)} (+ .txt)")

        extra = [("roguesq_video.json", config_dir if using_logs_dir else remote_dir),
                 ("missing_shader_combos.txt", logs_dir)]
        for name, folder in extra:
            try:
                folder_names = list_remote_files(ftp, folder)
            except Exception:
                folder_names = []
            if name in folder_names:
                remote = posixpath.join(folder, name)
                local = run_dir / name
                save_file(ftp, remote, local)
                fetched_other.append(name)
                print(f"saved {remote} -> {local.relative_to(ROOT)}")

        if clean_remote:
            ftp.cwd(logs_dir)
            for name in fetched_logs:
                ftp.delete(name)
            print(f"deleted {len(fetched_logs)} app log(s) from {logs_dir}; other files left untouched.")
        try:
            print(f"run dir: {run_dir.relative_to(ROOT)}")
        except ValueError:
            print(f"run dir: {run_dir}")
        return run_dir
    finally:
        try:
            ftp.quit()
        except Exception:
            pass


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("paths", nargs="*", type=Path, help="run directories or log files (default: newest run)")
    parser.add_argument("--fetch", action="store_true", help="fetch app logs from FTP first")
    parser.add_argument("--fetch-only", action="store_true", help="fetch app logs and do not analyze")
    parser.add_argument("--clean-remote", action="store_true",
                        help="after --fetch succeeds, delete the fetched app logs from the console")
    parser.add_argument("--host", default=DEFAULT_FTP_HOST)
    parser.add_argument("--port", type=int, default=DEFAULT_FTP_PORT)
    parser.add_argument("--remote-dir", default=DEFAULT_FTP_DIR)
    parser.add_argument("--dest", type=Path, default=None, help="save fetched logs in this directory")
    parser.add_argument("--bucket", type=int, default=None, help="timeline bucket size in seconds")
    parser.add_argument("--no-timeline", action="store_true", help="hide the timeline table")
    args = parser.parse_args()

    if args.clean_remote and not args.fetch:
        parser.error("--clean-remote needs --fetch")

    fetched_dir: Path | None = None
    if args.fetch or args.fetch_only:
        dest = None
        if args.dest is not None:
            dest = args.dest if args.dest.is_absolute() else (Path.cwd() / args.dest)
        fetched_dir = fetch_logs(args.host, args.port, args.remote_dir, args.clean_remote, dest)
        if fetched_dir is None:
            return 1
        if args.fetch_only:
            return 0

    targets = list(args.paths)
    if not targets:
        if fetched_dir is not None:
            targets = [fetched_dir]
        else:
            run_dirs = sorted(
                (d for d in LOGS_DIR.glob("switch-run*") if d.is_dir()),
                key=lambda d: int(d.name.removeprefix("switch-run")) if d.name.removeprefix("switch-run").isdigit() else -1,
            )
            if not run_dirs:
                print("No logs/switch-runNN directories found.")
                return 1
            targets = [run_dirs[-1]]

    ok = False
    for target in targets:
        path = target if target.is_absolute() else (Path.cwd() / target)
        if not path.exists():
            print(f"missing path: {target}", file=sys.stderr)
            continue
        ok = print_report(parse_run(path), args.bucket, not args.no_timeline) or ok
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

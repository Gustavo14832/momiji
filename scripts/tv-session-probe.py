#!/usr/bin/env python3
"""Read numeric Android TV performance data over ADB. No app changes or raw logs."""
import argparse
from array import array
from datetime import datetime, timezone
import json
from pathlib import Path
import re
import shlex
import statistics
import subprocess
import sys
import time

PACKAGES = {"recovery": "io.github.gustavo14832.momiji.tv.recovery",
            "stable": "io.github.gustavo14832.momiji.tv"}


class ProbeError(Exception):
    pass


def adb(*args):
    try:
        result = subprocess.run(["adb", *args], capture_output=True, text=True, timeout=8)
    except FileNotFoundError:
        raise ProbeError("ADB indisponível no PATH.") from None
    except subprocess.TimeoutExpired:
        raise ProbeError("A consulta ADB excedeu oito segundos.") from None
    if result.returncode:
        raise ProbeError("ADB perdeu a conexão ou recusou a consulta.")
    return result.stdout


def select_device(listing, requested=None):
    states = {}
    for line in listing.splitlines():
        if not line or line.startswith(("List of devices", "*")):
            continue
        fields = line.split()
        if len(fields) >= 2:
            states[fields[0]] = fields[1]
    if requested is None:
        if len(states) != 1:
            raise ProbeError("Conecte uma única TV por ADB ou informe --serial.")
        requested = next(iter(states))
    if states.get(requested) != "device":
        raise ProbeError("O dispositivo selecionado precisa estar conectado e autorizado.")
    return requested


def parse_times(payload):
    lines = payload.splitlines()
    if not lines or not re.fullmatch(r"[0-9]+", lines[0].strip()):
        return None, []
    period = int(lines[0])
    stamps = []
    for line in lines[1:]:
        columns = line.split()
        if len(columns) == 3 and all(v.isdecimal() for v in columns):
            stamp = int(columns[1])
            if 0 < stamp < 2**63 - 1:
                stamps.append(stamp)
    return (period if period > 0 else None), sorted(set(stamps))


class FrameHistory:
    def __init__(self):
        self.layer = None
        self.last = None
        self.intervals = array("q")
        self.discontinuities = 0

    def update(self, layer, stamps):
        if not stamps:
            return "no_reports"
        if self.layer != layer or self.last not in stamps:
            if self.last is not None:
                self.discontinuities += 1
            # Reports on a new surface or on the first poll may predate the test.
            # With no overlap we cannot know which intervals were missed.
            self.layer, self.last = layer, stamps[-1]
            return "baseline"
        previous = self.last
        for stamp in stamps:
            if stamp > self.last:
                self.intervals.append(stamp - self.last)
                self.last = stamp
        return "new_reports" if previous != self.last else "unchanged"


def summarize(intervals):
    if not intervals:
        return {"intervals": 0}
    values = sorted(intervals)
    n = len(values)
    def percentile(per_thousand):
        rank = (per_thousand * n + 999) // 1000
        return round(values[rank - 1] / 1e6, 3)
    def low(denominator):
        if n < denominator:
            return None
        tail = (n + denominator - 1) // denominator
        return round(tail * 1e9 / sum(values[-tail:]), 3)
    return {
        "intervals": n, "observed_seconds": round(sum(values) / 1e9, 3),
        "mean_fps": round(n * 1e9 / sum(values), 3),
        "mean_ms": round(statistics.fmean(values) / 1e6, 3),
        "presentation_jitter_stddev_ms": round(statistics.pstdev(values) / 1e6, 3),
        "p50_ms": percentile(500), "p95_ms": percentile(950),
        "p99_ms": percentile(990) if n >= 100 else None,
        "p999_ms": percentile(999) if n >= 1000 else None,
        "worst_ms": round(values[-1] / 1e6, 3), "low_1pct_fps": low(100),
        "low_0_1pct_fps": low(1000)
    }


def stream_layer(shell, package):
    # Filtering takes place on the TV. Only Momiji StreamActivity surfaces reach the host.
    listing = shell("dumpsys SurfaceFlinger --list 2>/dev/null | grep -F " +
                    shlex.quote(package + "/") + " | grep -F 'StreamActivity' | grep -F 'SurfaceView' || :")
    candidates = list(dict.fromkeys(line.strip() for line in listing.splitlines()
                      if "StreamActivity" in line and "SurfaceView" in line and package + "/" in line))
    active = []
    for name in candidates:
        period, stamps = parse_times(shell("dumpsys SurfaceFlinger --latency " + shlex.quote(name)))
        if stamps:
            active.append((name, period, stamps))
    if len(active) != 1:
        return None, None, [], "ambiguous_layer" if active else "no_layer_history"
    return (*active[0], "ok")


def number(pattern, payload):
    match = re.search(pattern, payload, re.MULTILINE)
    return int(match.group(1)) if match else None


AUDIO_OPEN = r"Audio output started: backend=(-?[0-9]+) rate=([0-9]+) channels=([0-9]+) format=(-?[0-9]+) effect_session=(-?[0-9]+)"
PCM_OUTPUT = r"Audio decoder output: rate=([0-9]+) channels=([0-9]+) pcm-encoding=(-?[0-9]+)"


def audio_reports(shell, package):
    # Filter inside Android, then validate again locally. Never import the session log.
    allowed = "^(" + AUDIO_OPEN + "|" + PCM_OUTPUT + ")$"
    lines = shell("pid=$(pidof " + package + "); case \"$pid\" in ''|*[!0-9]*) exit 0;; esac; "
                  "logcat -b main -d -t 4000 --pid=\"$pid\" -v raw -s Chiaki:I 2>/dev/null | "
                  "grep -E " + shlex.quote(allowed) + " | tail -n 8")
    opened, pcm = None, None
    for line in lines.splitlines():
        match = re.fullmatch(AUDIO_OPEN, line)
        if match:
            backend, rate, channels, fmt, effect = map(int, match.groups())
            opened = dict(oboe_backend_code=backend, rate_hz=rate, channels=channels,
                          oboe_format_code=fmt, allocated_effect_session=effect > 0)
        match = re.fullmatch(PCM_OUTPUT, line)
        if match:
            rate, channels, fmt = map(int, match.groups())
            pcm = dict(rate_hz=rate, channels=channels, android_pcm_encoding=fmt)
    return {"last_retained_audio_open": opened, "last_retained_decoder_output": pcm}


def runtime_sample(shell, package):
    thermal = shell("dumpsys thermalservice 2>/dev/null | grep -E '^ *Thermal Status: *[0-6] *$' || :")
    memory = shell("dumpsys meminfo " + package + " 2>/dev/null | grep -E '^ *TOTAL PSS: *[0-9]+' || :")
    return {
        "thermal_status": number(r"^ *Thermal Status: *([0-6]) *$", thermal),
        "app_pss_kib": number(r"^ *TOTAL PSS: *([0-9]+)\b", memory),
        **audio_reports(shell, package),
    }


def run(args):
    device = select_device(adb("devices"), args.serial)
    def shell(command):
        return adb("-s", device, "shell", command)
    package = PACKAGES[args.installation]
    version = number(r"^\s*versionCode=(\d+)\b", shell(
        "dumpsys package " + package + " | grep -E '^ *versionCode=[0-9]+' || :"))
    if version is None:
        raise ProbeError("Instalação selecionada ausente ou sem versão consultável.")
    history = FrameHistory()
    try:
        report = args.output.open("x", encoding="utf8")
    except FileExistsError:
        raise ProbeError("Escolha outro arquivo de saída. O arquivo existente foi preservado.") from None
    with report:
        def emit(kind, **data):
            report.write(json.dumps(dict(type=kind, **data), ensure_ascii=False, allow_nan=False) + "\n")
            report.flush()
        start = time.monotonic()
        emit("start", utc=datetime.now(timezone.utc).isoformat(timespec="seconds"), schema=1,
             package=package, version_code=version, requested_mbps=args.mbps,
             xeq_declared=args.xeq, renderer_declared=args.renderer, requested_seconds=args.seconds)
        next_health = start
        current = None
        all_polls, changed, finished = 0, 0, "complete"
        last_progress = start
        try:
            while time.monotonic() - start < args.seconds:
                poll_start = time.monotonic()
                elapsed = round(poll_start - start, 3)
                period, stamps, reason = None, [], "ok"
                if current:
                    period, stamps = parse_times(shell("dumpsys SurfaceFlinger --latency " + shlex.quote(current)))
                if not stamps or poll_start - last_progress > 3:
                    current, period, stamps, reason = stream_layer(shell, package)
                previous_count = len(history.intervals)
                state = history.update(current, stamps) if reason == "ok" else reason
                added = history.intervals[previous_count:]
                if state in ("new_reports", "baseline"):
                    last_progress = poll_start
                if state == "new_reports":
                    changed += 1
                all_polls += 1
                emit("frames", elapsed_s=elapsed, state=state, intervals=len(history.intervals),
                     new_intervals=len(added), worst_recent_ms=round(max(added) / 1e6, 3) if added else None,
                     gaps_over_1_5_period=sum(2 * v > 3 * period for v in added) if added and period else None,
                     refresh_period_ns=period)
                if poll_start >= next_health:
                    emit("runtime", elapsed_s=elapsed, **runtime_sample(shell, package))
                    next_health = poll_start + 30
                remaining = min(1 - (time.monotonic() - poll_start), args.seconds - (time.monotonic() - start))
                if remaining > 0:
                    time.sleep(remaining)
        except KeyboardInterrupt:
            finished = "interrupted"
        except ProbeError:
            finished = "adb_error"
        emit("summary", status=finished, elapsed_s=round(time.monotonic() - start, 3),
             polls=all_polls, polls_with_new_reports=changed, discontinuities=history.discontinuities,
             **summarize(history.intervals))
    if finished == "adb_error":
        raise ProbeError("A conexão ADB parou. As amostras parciais foram preservadas.")
    if not history.intervals:
        print("Nenhum intervalo de apresentação observável. Consulte os estados no JSONL.", file=sys.stderr)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--serial")
    parser.add_argument("--installation", choices=PACKAGES, default="recovery")
    parser.add_argument("--seconds", type=int, default=60)
    parser.add_argument("--mbps", type=int, choices=(15, 25, 40, 50, 60, 80, 100))
    parser.add_argument("--xeq", choices=("on", "off"), required=True)
    parser.add_argument("--renderer", choices=("vulkan", "direct"), required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if args.seconds <= 0:
        parser.error("--seconds deve ser positivo")
    try:
        run(args)
    except (OSError, ProbeError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()

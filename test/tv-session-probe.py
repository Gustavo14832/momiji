import importlib.util
import json
from pathlib import Path
import tempfile
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import patch

sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location("probe", Path(__file__).resolve().parents[1] / "scripts/tv-session-probe.py")
probe = importlib.util.module_from_spec(spec)
spec.loader.exec_module(probe)
PACKAGE = probe.PACKAGES["recovery"]
LAYER = f"SurfaceView[{PACKAGE}/com.metallic.chiaki.stream.StreamActivity]#2"


class DeviceProbe(unittest.TestCase):
    def test_device_selection(self):
        devices = "List of devices attached\na device\nb unauthorized\n"
        for explicit, listing in [(None, devices), ("b", devices), ("x", devices), (None, "")]:
            with self.assertRaises(probe.ProbeError):
                probe.select_device(listing, explicit)
        self.assertEqual(probe.select_device(devices, "a"), "a")
        self.assertEqual(probe.select_device("List of devices attached\ntv device\n"), "tv")

    def test_frame_columns_and_invalid_fences(self):
        payload = "16683333\n1 100 10\n2 0 11\n3 9223372036854775807 12\n4 100 13\n5 200 14\n"
        self.assertEqual(probe.parse_times(payload), (16683333, [100, 200]))
        self.assertEqual(probe.parse_times("denied"), (None, []))

    def test_overlap_dedup_and_surface_recreation(self):
        history = probe.FrameHistory()
        for layer, stamps, result in [
                ("a", [1,2], "baseline"), ("a", [1,2], "unchanged"), ("a", [2,7,9], "new_reports"),
                ("a", [14,17], "baseline"), ("b", [17,20], "baseline"), ("b", [20,25], "new_reports")]:
            self.assertEqual(history.update(layer, stamps), result)
        self.assertEqual(list(history.intervals), [5, 2, 5])
        self.assertEqual(history.discontinuities, 2)

    def test_percentiles_and_low_rates(self):
        self.assertEqual(probe.summarize([]), {"intervals": 0})
        self.assertIsNone(probe.summarize([10_000_000] * 999)["low_0_1pct_fps"])
        report = probe.summarize([10_000_000] * 999 + [50_000_000])
        self.assertEqual(report["worst_ms"], 50)
        self.assertEqual(report["p999_ms"], 10)
        self.assertEqual(report["low_0_1pct_fps"], 20)
        self.assertAlmostEqual(report["mean_fps"], 1000/10.04, places=3)
        self.assertAlmostEqual(report["low_1pct_fps"], 100/1.4, places=3)

    def test_multiple_active_surfaces_are_unavailable(self):
        def shell(command):
            if "--list" in command:
                return LAYER + "\n" + LAYER + "-other\n"
            return "16666667\n1 100 2\n"
        self.assertEqual(probe.stream_layer(shell, PACKAGE)[-1], "ambiguous_layer")

    def test_no_arbitrary_log_strings_persist(self):
        lines = ("Audio output started: backend=2 rate=48000 channels=2 format=1 effect_session=12345\n"
                 "Audio decoder output: rate=48000 channels=2 pcm-encoding=2\n"
                 "Audio decoder output: rate=17 channels=2 pcm-encoding=2 arbitrary-secret\n"
                 "unrelated private text\n")
        report = probe.audio_reports(lambda _: lines, PACKAGE)
        self.assertTrue(report["last_retained_audio_open"]["allocated_effect_session"])
        self.assertEqual(report["last_retained_decoder_output"]["rate_hz"], 48000)
        self.assertNotIn("12345", str(report))
        self.assertNotIn("private", str(report))
        self.assertNotIn("secret", str(report))

    def test_end_to_end_without_hardware(self):
        class Clock:
            now = 0
            def sleep(self, duration):
                self.now += duration
        clock = Clock()
        def fake_adb(*args):
            if args == ("devices",):
                return "List of devices attached\nsecret-serial device\n"
            self.assertEqual(args[:3], ("-s", "secret-serial", "shell"))
            command = args[3]
            if command.startswith("dumpsys package "):
                return "  versionCode=30 minSdk=24 targetSdk=36\n"
            if "--list" in command:
                return LAYER
            if "--latency" in command:
                return "16666667\n1 10000 1\n" + ("1 20000 1\n" if clock.now > 0 else "")
            if "thermalservice" in command:
                return "Thermal Status: 1\n"
            if "meminfo" in command:
                return "   TOTAL PSS:    183421    TOTAL RSS: 222222\n"
            if "logcat" in command:
                return "arbitrary-secret"
            self.fail(command)
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "trial.jsonl"
            args = SimpleNamespace(serial=None, installation="recovery", mbps=25,
                                   xeq="on", renderer="vulkan", output=output, seconds=2)
            with patch.object(probe, "adb", fake_adb), patch.object(probe.time, "monotonic", lambda: clock.now), \
                    patch.object(probe.time, "sleep", clock.sleep):
                probe.run(args)
                with self.assertRaises(probe.ProbeError):
                    probe.run(args)
            data = output.read_text()
            rows = [json.loads(line) for line in data.splitlines()]
            self.assertEqual(rows[-1]["intervals"], 1)
            self.assertEqual(rows[-1]["status"], "complete")
            self.assertEqual(next(r["app_pss_kib"] for r in rows if r["type"] == "runtime"), 183421)
            self.assertNotIn("secret", data)
            self.assertNotIn(LAYER, data)


if __name__ == "__main__":
    unittest.main()

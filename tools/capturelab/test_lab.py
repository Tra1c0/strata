"""Run with python tools/capturelab/test_lab.py ENGINE [DATA]. Synthetic signals only."""
import array
import json
import random
import re
import struct
import subprocess
import sys
import tempfile
import wave
import xml.etree.ElementTree as ET
from pathlib import Path


def wav(path, samples, rate=48000, channels=1):
    with wave.open(str(path), "wb") as w:
        w.setparams((channels, 2, rate, 0, "NONE", ""))
        w.writeframes(array.array("h", samples).tobytes())
    return path


def test_timing(engine, root):
    rng = random.Random(12)
    signal = [rng.randrange(-5000, 5000) for _ in range(6 * 48000)]
    dry = wav(root / "dry.wav", signal)
    def inspect(samples, source=dry):
        wet = wav(root / "wet.wav", samples)
        return json.loads(subprocess.check_output([engine, "--timing", source, wet]))
    for k in (-215, 0, 113, 6191):
        for sign in (-1, 1):
            t = inspect([sign * x for x in signal[-k:] + signal[:-k]])
            assert t["paired"] and t["lag_samples_48k"] == k and t["polarity"] == sign, t
    drift = signal[:96000] + signal[95940:-60]
    assert inspect(drift)["conflict"]
    assert not inspect(list(reversed(signal)))["paired"]
    periodic = [1000, 0, -1000, 0] * 72000
    assert not inspect(periodic, wav(root / "tone.wav", periodic))["paired"]
    assert not inspect([0] * len(signal))["paired"]
    print("Timing, polarity, drift, unrelated, periodic and silent fixtures passed.")


def test_runs(engine, data, root):
    rng = random.Random(28)
    x = [rng.randrange(-4500, 4500) for _ in range(6 * 44100)]
    source = wav(root / "stereo.wav", (v for s in x for v in (0, s)), 44100, 2)
    def run(name, channel, *args):
        d = root / name
        process = subprocess.run([engine, data, source, source, d, "0", "pair", "-3",
                                  str(channel), "2", *args], capture_output=True)
        if channel == 1 or name == "exists":
            assert process.returncode != 0
            return
        assert process.returncode == 0, process.stderr
        m = json.loads((d / "manifest.json").read_bytes())
        for card in json.loads((d / "gaps.json").read_bytes()):
            assert re.fullmatch(r"[A-Z][A-Z0-9-]{2,63}", card["case"])
        assert len(m["rank"]) == 3 and m["pair_plausible"] and not m["training_allowed"]
        assert m["target_hz"] == 44100 and m["weak"]
        assert len(m["listen"]) == 4
        for a in m["listen"]:
            assert a["peak_db_4x"] < -1 and abs(a["lufs"] - m["listen_lufs"]) < .1
        for r in m["rank"]:
            raw = (d / (r["name"] + ".strata")).read_bytes()
            assert raw[:4] == b"VC2!" and struct.unpack_from("<I", raw, 4)[0] == len(raw) - 9
            xml = ET.fromstring(raw[8:-1])
            assert len(xml.find("PARAMETERS")) == len(r["params"]) == 113
            assert bool(xml.find("Capture").get("json")) == bool(r["model"])
        return m
    run("silence", 1)
    assert (root / "silence" / "gaps.json").exists()
    (root / "exists").mkdir()
    run("exists", 2)
    assert not list((root / "exists").iterdir())
    first = run("search", 2)
    second = run("replay", 2, root / "search" / "manifest.json")
    assert second["same_windows"] and second["frozen"] and len(second["trials"]) == 3
    for r in first["rank"]:
        f = r["name"] + ".strata"
        assert (root / "search" / f).read_bytes() == (root / "replay" / f).read_bytes()
    print("Stereo resampling, error report, output isolation, blind levels, presets and replay passed.")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as td:
        test_timing(sys.argv[1], Path(td))
        if len(sys.argv) > 2:
            test_runs(sys.argv[1], sys.argv[2], Path(td))

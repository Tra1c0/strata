"""Private reference run. No network. Supply the unpacked bank and five 4-second passages."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile

import numpy as np
from scipy.io import wavfile

from .score import evaluate


def run(engine, presets, wav, starts, output, channel=1):
    rate, x = wavfile.read(wav)
    if rate != 48000 or len(starts) != 5:
        raise ValueError("Provide five start times and a 48 kHz WAV")
    if x.ndim == 1:
        x = x[:, None]
    if not 1 <= channel <= x.shape[1]:
        raise ValueError("Invalid input channel")
    x = x[:, channel - 1]
    if x.dtype.kind == "i":
        x = x.astype(float) / 2.0 ** (8 * x.itemsize - 1)
    if x.dtype.kind != "f" or not np.isfinite(x).all():
        raise ValueError("Use signed PCM or float WAV with finite samples")
    samples = [round(s * rate) for s in starts]
    if min(samples) < rate//2 or max(samples) + 4*rate > len(x):
        raise ValueError("Need 0.5 s lead-in and four seconds after each start")
    bank = json.loads(Path(__file__).with_name("bank.json").read_text(encoding="utf-8"))
    output.mkdir(parents=True, exist_ok=False)
    y = {}
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp) / "in.f32"
        np.concatenate([x[s-rate//2:s+4*rate] for s in samples]).astype("<f4").tofile(src)
        for rig in bank["rigs"]:
            key = rig["id"]
            dst = Path(tmp) / (key+".f32")
            subprocess.run([engine.resolve(), presets / (rig["name"]+".strata"), src, dst], check=True)
            data = np.fromfile(dst, "<f4").reshape(5, 216000)[:, 24000:].copy()
            if not np.isfinite(data).all() or np.min(np.std(data, axis=1)) < .00001:
                raise ValueError("Invalid or silent render for " + key)
            if np.max(abs(data)) >= .85:
                print("Check output limiting for", key)
            y[key] = data.astype(float)
            data.tofile(output / (key+".test"))
    scores = evaluate(y)
    report = {key: {"passages_db": v.tolist(), "mean_db": float(v.mean())} for key,v in scores.items()}
    (output / "scores.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("engine", "presets", "wav", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--starts", type=float, nargs=5, required=True)
    parser.add_argument("--channel", type=int, default=1)
    print(run(**vars(parser.parse_args())))

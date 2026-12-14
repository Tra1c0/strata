"""Private, reproducible G2 rhythm test with the actual renderer. No models required."""
import argparse
import json
from pathlib import Path
import random
import subprocess
import tempfile

import numpy as np
import soundfile as sf

from . import compare, touch


def trial(engine, di, out, start, channel, trim):
    if not -24 <= trim <= 24:
        raise ValueError("Check input trim")
    rate = 48000
    x = touch.excerpt(di, start, channel)
    settings = [{"amp_gen2": 1, "amp_gain": 45}, {"amp_gen2": 0, "amp_gain": 45},
                {"amp_gen2": 0, "amp_gain": 38}]
    random.SystemRandom().shuffle(settings)
    variants, audio = {}, {}
    with tempfile.TemporaryDirectory() as folder:
        src = Path(folder) / "in.wav"
        dst = Path(folder) / "out.wav"

        def render(samples, controls):
            sf.write(src, samples, rate, subtype="FLOAT")
            cmd = [str(engine.resolve()), str(src), str(dst), "--preset", "7", "--block", "128"]
            for key, value in controls.items():
                cmd += ["--set", f"{key}={value}"]
            subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)
            data, fs = sf.read(dst, always_2d=True)
            if fs != rate or len(data) != len(samples) or not np.isfinite(data).all():
                raise ValueError("Invalid render")
            return data[:, 0]

        for code, controls in zip("ABC", settings):
            controls["input"] = trim
            wet = render(x, controls)[rate // 2:]
            wet[:240] *= np.linspace(0, 1, 240)
            wet[-480:] *= np.linspace(1, 0, 480)
            lu = compare.integrated_loudness(wet, rate)
            if not np.isfinite(lu):
                raise ValueError("No measurable output")
            audio[code] = wet * 10 ** ((-21 - lu) / 20)
            # Two seconds, with a separate half-second of pre-roll per input level.
            riff = x[:rate * 5 // 2]
            steps = np.concatenate([riff * 10 ** (db / 20) for db in (-12, -6, 0)])
            raw = render(steps, dict(controls, gate_on=0)).reshape(3, -1)[:, rate // 2:]
            db = 10 * np.log10(np.mean(raw ** 2, axis=1) + 1e-30)
            variants[code] = dict(controls=controls, rms_dbfs=db.tolist(), delta_db=float(db[2] - db[0]))

    headroom = min(0., -2 - max(compare.true_peak_db(y) for y in audio.values()))
    out.mkdir(parents=True, exist_ok=False)
    for code, samples in audio.items():
        path = out / (code + ".wav")
        sf.write(path, samples * 10 ** (headroom / 20), rate, subtype="PCM_24")
        wave, _ = sf.read(path)
        variants[code].update(lufs=compare.integrated_loudness(wave, rate), peak_dbtp=compare.true_peak_db(wave))
    result = dict(start=start, channel=channel, preset=7, renderer=compare.sha256(engine),
                  source=compare.sha256(di), variants=variants)
    (out / "key.json").write_text(json.dumps(result, indent=2), encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("engine", "di", "out"):
        parser.add_argument(key, type=Path)
    parser.add_argument("--start", type=float, default=0.)
    parser.add_argument("--channel", type=int, default=1)
    parser.add_argument("--trim", type=float, default=0.)
    args = parser.parse_args()
    trial(**vars(args))

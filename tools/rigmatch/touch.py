"""One private listening trial and a controlled gain test using the real Strata renderer."""
import argparse
import json
import math
from pathlib import Path
import random
import subprocess
import tempfile

import numpy as np
import soundfile as sf

from . import compare, gen2


def excerpt(file, start, channel):
    with sf.SoundFile(file) as f:
        rate = f.samplerate
        if rate != 48000 or not 1 <= channel <= f.channels:
            raise ValueError("Select an existing channel of a 48 kHz DI")
        if not math.isfinite(start) or not 0 <= start <= len(f) / rate - 6:
            raise ValueError("Choose a start with six seconds of audio remaining")
        offset = round(start * rate)
        pre = min(offset, rate // 2)
        f.seek(offset - pre)
        x = f.read(pre + 6 * rate, always_2d=True)[:, channel - 1]
    if not np.isfinite(x).all() or not np.any(x[pre:]):
        raise ValueError("Silent or non-finite DI")
    return np.pad(x, (rate // 2 - pre, 0))


def trial(renderer, di, models, out, start, channel, trim):
    if not -24 <= trim <= 24:
        raise ValueError("Invalid input trim")
    recipe = json.loads(gen2.RECIPE.read_text(encoding="utf-8"))
    rig = recipe["rigs"]["B-Obsidian-II"]
    cap = rig["capture"]
    model = models / gen2.model_name(cap)
    if compare.sha256(model) != cap["sha256"]:
        raise ValueError("Model hash mismatch")
    x = excerpt(di, start, channel)
    sr = 48000
    variants = [(25, 0), (18, 0), (25, 100)]
    random.SystemRandom().shuffle(variants)
    results, matched = {}, {}
    with tempfile.TemporaryDirectory() as tmp:
        src, dst = Path(tmp) / "in.wav", Path(tmp) / "out.wav"

        def run(audio, params):
            sf.write(src, audio, sr, subtype="FLOAT")
            cmd = [str(renderer.resolve()), str(src), str(dst), "--capture", str(model.resolve()), "--block", "128"]
            for key, value in params.items():
                cmd.extend(["--set", f"{key}={value}"])
            subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)
            data, fs = sf.read(dst, always_2d=True)
            if fs != sr or len(data) != len(audio) or not np.isfinite(data).all():
                raise ValueError("Invalid render")
            return data[:, 0]

        for code, (gain, touch) in zip("ABC", variants):
            params = {**recipe["common"], **rig["params"], "input": trim, "amp_gain": gain, "di_touch": touch}
            y = run(x, params)[sr // 2:]
            y[:240] *= np.linspace(0, 1, 240)
            y[-480:] *= np.linspace(1, 0, 480)
            loudness = compare.integrated_loudness(y, sr)
            if not math.isfinite(loudness):
                raise ValueError("Output too quiet to compare")
            matched[code] = y * 10 ** ((-21 - loudness) / 20)
            # One render with original pre-roll before each level. No output matching here.
            steps = np.concatenate([x * 10 ** (db / 20) for db in (-12, -6, 0)])
            z = run(steps, dict(params, gate_on=0)).reshape(3, -1)[:, sr // 2:]
            rms = 10 * np.log10(np.mean(z**2, axis=1) + 1e-30)
            results[code] = dict(gain=gain, touch=touch, rms_dbfs=rms.tolist(), delta_db=float(rms[2] - rms[0]))

    headroom = min(0.0, -2 - max(compare.true_peak_db(y) for y in matched.values()))
    out.mkdir(parents=True, exist_ok=False)
    for code, y in matched.items():
        audio = y * 10 ** (headroom / 20)
        sf.write(out / (code + ".wav"), audio, sr, subtype="PCM_24")
        results[code].update(lufs=compare.integrated_loudness(audio, sr), peak_dbtp=compare.true_peak_db(audio))
    manifest = dict(start=start, channel=channel, trim=trim, renderer=compare.sha256(renderer),
                    capture=cap["sha256"], recipe=compare.sha256(gen2.RECIPE), variants=results)
    (out / "key.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("renderer", "di", "models", "out"):
        parser.add_argument(key, type=Path)
    parser.add_argument("--start", type=float, required=True)
    parser.add_argument("--channel", type=int, default=1)
    parser.add_argument("--trim", type=float, default=0.0)
    trial(**vars(parser.parse_args()))

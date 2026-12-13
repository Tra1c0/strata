"""The plugin's FX1 and the analysis tool must mean the same thing by a profile.

A synthetic DI with the source pickup goes through strata-render (FX1 solo, only the profile active);
the result is compared with the same notes through the target profile's analog model. The remaining
difference must be flat."""
import subprocess
from pathlib import Path

import numpy as np
import pytest
import soundfile as sf

from tools.dimatch.audio import Audio
from tools.dimatch.match import compare
from tools.dimatch.measure import measure_audio
from tools.dimatch.profile import load_profile
from tools.dimatch.synth import pickup_filter, pluck, profile_chain

RATE = 48000
RENDER = Path("build/strata-render_artefacts/Release/strata-render.exe")


def notes(seed):
    rng = np.random.default_rng(seed)
    parts = [np.zeros(RATE // 2, np.float32)]
    for i, m in enumerate(range(40, 66, 2)):
        for r in range(8):
            x = pluck(m, RATE, 0.8, brightness=0.8, seed=seed + 31 * i + r, position=float(rng.uniform(0.08, 0.22)))
            parts += [np.zeros(RATE // 5, np.float32), x * 0.25]
    return np.concatenate(parts)


@pytest.mark.skipif(not RENDER.exists(), reason="build strata-render first")
@pytest.mark.parametrize("target_index,target_id", [(4, "aftermath-style"), (5, "high-output-passive")])
def test_plugin_applies_the_profile_like_the_tool(tmp_path, target_index, target_id):
    source = load_profile("profiles/sources/generic-passive-ceramic.json")
    target = load_profile(f"profiles/targets/{target_id}.json")
    dry = notes(1)
    di = pickup_filter(dry, RATE, source["pickup"]["resonanceHz"], source["pickup"]["q"])
    sf.write(tmp_path / "di.wav", di, RATE, subtype="FLOAT")
    sets = {"di_solo": 1, "output": 0, "input": 0, "di_source": 0, "di_target": target_index, "di_match": 100,
            "di_tight": 0, "di_body": 0, "di_pick": 0, "di_comp": 0, "di_refresh": 0, "di_neural": 0, "di_mix": 100}
    args = [str(RENDER), str(tmp_path / "di.wav"), str(tmp_path / "out.wav")]
    for k, v in sets.items():
        args += ["--set", f"{k}={v}"]
    subprocess.run(args, check=True, capture_output=True)
    rendered, _ = sf.read(tmp_path / "out.wav", dtype="float32", always_2d=True)
    plugin = measure_audio(Audio(rendered[:, 0].copy(), RATE))
    model = measure_audio(Audio(profile_chain(dry, RATE, target), RATE))
    curve = compare(plugin, model)
    band = (curve.freqs >= 100) & (curve.freqs <= 8000)
    residual = curve.db[band] - np.median(curve.db[band])
    assert np.max(np.abs(residual)) < 1.0, dict(zip(np.round(curve.freqs[band]).astype(int), np.round(residual, 2)))

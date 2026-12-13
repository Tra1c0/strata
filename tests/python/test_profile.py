import json

import numpy as np
import pytest
import soundfile as sf

from tools.dimatch.__main__ import main
from tools.dimatch.profile import ProfileError, load_profile, save_profile, validate
from tools.dimatch.synth import peak_filter, pickup_filter, pluck

RATE = 48000

VALID = {
    "format": 1, "kind": "target", "id": "test-target", "name": "Test Target",
    "reference": "synthetic", "status": "draft",
    "pickup": {"type": "active", "resonanceHz": 9000, "q": 0.8, "levelDb": 0.0},
    "eq": [{"type": "peak", "hz": 700, "q": 1.0, "db": 2.0}],
    "dynamics": {"comp": 0.3, "pick": 0.2}, "refresh": 0.0,
}


def test_valid_profile_round_trips(tmp_path):
    path = tmp_path / "p.json"
    save_profile(VALID, path)
    assert load_profile(path) == VALID


@pytest.mark.parametrize("change", [
    lambda p: p.pop("pickup"),
    lambda p: p.update(format=2),
    lambda p: p.update(kind="other"),
    lambda p: p["pickup"].update(resonanceHz=50),
    lambda p: p["pickup"].update(q=9),
    lambda p: p["eq"].append({"type": "peak", "hz": 1000, "q": 1, "db": 20}),
    lambda p: p.update(eq=[{"type": "peak", "hz": 500, "q": 1, "db": 1}] * 7),
    lambda p: p["eq"][0].update(type="notch"),
    lambda p: p["dynamics"].update(comp=1.5),
    lambda p: p.update(status="perfect"),
])
def test_invalid_profiles_are_rejected(change):
    p = json.loads(json.dumps(VALID))
    change(p)
    with pytest.raises(ProfileError):
        validate(p)


def test_every_shipped_profile_is_valid():
    from pathlib import Path
    files = list(Path("profiles").rglob("*.json"))
    assert len(files) >= 9
    for f in files:
        validate(load_profile(f))


def write_take(folder, chain, seed):
    folder.mkdir(parents=True)
    rng = np.random.default_rng(seed)
    parts = [np.zeros(RATE, np.float32)]  # silence first: noise floor
    for i, m in enumerate(range(40, 66, 2)):
        for r in range(6):
            x = pluck(m, RATE, 0.9, brightness=0.8, seed=seed + 31 * i + r, position=float(rng.uniform(0.08, 0.22)))
            parts += [np.zeros(RATE // 5, np.float32), chain(x)]
    sf.write(folder / "notes.wav", np.concatenate(parts), RATE, subtype="PCM_24")


def test_match_command_writes_profile_and_report(tmp_path):
    write_take(tmp_path / "src", lambda x: pickup_filter(x, RATE, 2600, 2.4), 1)
    write_take(tmp_path / "ref", lambda x: peak_filter(pickup_filter(x, RATE, 5000, 1.2), RATE, 700, 1.0, 3.0), 900)
    out = tmp_path / "target.json"
    report = tmp_path / "report.html"
    code = main(["match", str(tmp_path / "src"), str(tmp_path / "ref"),
                 "--source-profile", "profiles/sources/generic-passive-ceramic.json",
                 "--id", "synthetic-target", "--name", "Synthetic Target", "--reference", "synthetic test",
                 "--out", str(out), "--report", str(report)])
    assert code == 0
    profile = load_profile(out)
    validate(profile)
    assert profile["status"] == "matched"
    assert profile["pickup"]["resonanceHz"] > 3000
    html = report.read_text(encoding="utf8")
    assert "Synthetic Target" in html and "data:image/png;base64," in html


def test_match_command_explains_missing_overlap(tmp_path, capsys):
    write_take(tmp_path / "src", lambda x: x, 1)
    (tmp_path / "ref").mkdir()
    sf.write(tmp_path / "ref" / "one.wav", pluck(70, RATE, 1.0), RATE)
    code = main(["match", str(tmp_path / "src"), str(tmp_path / "ref"),
                 "--source-profile", "profiles/sources/generic-passive-ceramic.json",
                 "--id", "x", "--name", "X", "--reference", "x", "--out", str(tmp_path / "x.json")])
    assert code == 2
    assert "shared notes" in capsys.readouterr().err

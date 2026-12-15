"""Small, synthetic checks for the local R1.1 comparison. No capture downloads."""
import hashlib
import json
from pathlib import Path
import xml.etree.ElementTree as ET

import numpy as np
import pytest

from tools.rigmatch.reference import trial
from tools.rigmatch.reference.score import select_rigs


def manifest():
    return json.loads(Path(trial.__file__).with_name("bank.json").read_text(encoding="utf-8"))


def test_selections_keep_the_original_nine_presets_and_exclude_full_rig_from_heads():
    bank = manifest()
    assert len(select_rigs(bank, "all")) == 11
    assert [r["id"] for r in select_rigs(bank, "legacy")] == [
        "solo", "rift", "edge", "dual", "red", "peavey", "mark", "bad", "full"]
    assert {r["id"] for r in select_rigs(bank, "heads")} == set(bank["comparison"])
    assert "full" not in bank["comparison"]
    with pytest.raises(ValueError):
        select_rigs(bank, "unknown")


def test_dynamics_preserves_level_steps_and_excludes_preroll():
    passages = np.full((5, 216000), .125, dtype=np.float32)
    passages[:, :24000] = 1
    steps = trial.level_steps(passages)
    assert steps.shape == (3, 5, 120000)
    assert trial.response(steps)["median_db"] == pytest.approx(12)
    assert trial.response(np.sqrt(steps))["change_db"] == pytest.approx([6]*5)
    steps[0, 3, 24000:] = 0
    with pytest.raises(ValueError):
        trial.response(steps)


def test_comparison_rejects_mixed_inputs_ir_and_model(tmp_path, monkeypatch):
    bank = manifest()
    sha = lambda v: hashlib.sha256(v.encode()).hexdigest()
    monkeypatch.setattr(trial, "SLOT_HASHES", (sha("left"), sha("right")))
    files = []
    for model in ["red", "peavey"]:
        bank["assets"][model]["sha256"] = sha(model)
        rig = next(r for r in bank["rigs"] if r["id"] == model)
        root = ET.Element("STRATA")
        params = ET.SubElement(root, "PARAMETERS")
        values = dict(bank["base"], amp_model=3, amp_gain=50, amp_damping=0, amp_impact=0,
                      eq_on=0, pedal_on=1, cab_b_on=1)
        for k, v in values.items():
            ET.SubElement(params, "PARAM", id=k, value=str(v))
        slots = ET.SubElement(root, "Impulses")
        for i, data in enumerate(["left", "right"]):
            ET.SubElement(slots, "Slot", index=str(i), rate="96000", data=data)
        ET.SubElement(root, "Capture", calibrate="0", quality="full", cab="1", json=model)
        path = tmp_path / (model+".strata")
        xml = ET.tostring(root)
        raw = b"VC2!" + len(xml).to_bytes(4, "little") + xml + b"\0"
        path.write_bytes(raw)
        files.append((rig, path))
    trial.verify_heads(bank, files)
    for before, after in [(b'input" value="0', b'input" value="1'), (b"right", b"wrong"),
                          (b"peavey", b"edited"), (b"VC2!", b"oops")]:
        path.write_bytes(raw.replace(before, after))
        with pytest.raises(ValueError):
            trial.verify_heads(bank, files)

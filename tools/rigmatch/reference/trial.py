"""Private reference run. No network. Supply the unpacked bank and five 4-second passages."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import xml.etree.ElementTree as ET

import numpy as np
from scipy.io import wavfile

from .score import evaluate, select_rigs


# SHA256 of the two encoded JUCE buffers, after the PCM24 to float conversion.
SLOT_HASHES = (
    "8c5c8cc16c55253244c860844a343789223be4d1ca7598276d944f9659291878",
    "8c1505a26cdbdd2bab72390701357cba326fc4313e7561ef2288d12918167e90",
)


def preset_xml(path):
    raw = path.read_bytes()
    if raw[:4] != b"VC2!" or int.from_bytes(raw[4:8], "little") != len(raw)-9 or raw[-1]:
        raise ValueError(f"Bad preset header in {path.name}")
    return ET.fromstring(raw[8:-1])


def verify_heads(bank, files):
    """Reject mixed banks or altered external stages before starting any renders."""
    common = None
    for rig, path in files:
        root = preset_xml(path)
        params = root.findall("./PARAMETERS/PARAM")
        values = {e.attrib["id"]: float(e.attrib["value"]) for e in params}
        fixed = {k:v for k,v in values.items() if not k.startswith("amp_")}
        required = ("amp_on", "fx1_on", "fx2_on", "gate_on", "pedal_on", "cab_on",
                    "cab_a_on", "cab_b_on")
        disabled = ("bypass", "di_solo", "eq_on", "amp_impact", "amp_damping", "fx3_on")
        if (len(params) != len(values) or set(values) != set(bank["base"])
                or not np.isfinite(list(values.values())).all()
                or any(values[k] != 1 for k in required) or any(values[k] for k in disabled)
                or (common is not None and fixed != common)):
            raise ValueError(f"Check the shared chain and input in {path.name}")
        common = fixed
        slots = root.findall("./Impulses/Slot")
        if len(slots) != 2 or any(
                e.get("index") != str(i) or e.get("rate") != "96000"
                or hashlib.sha256(e.attrib["data"].encode()).hexdigest() != SLOT_HASHES[i]
                for i, e in enumerate(slots)):
            raise ValueError(f"Check V30 impulses in {path.name}")
        cap = root.find("Capture")
        model = rig["model"]
        if cap is None or cap.get("calibrate") != "0" or cap.get("quality") != "full":
            raise ValueError(f"Check capture settings in {path.name}")
        if model:
            ref = bank["assets"][model]
            if (cap.get("cab") != "1" or values["amp_model"] != 3
                    or abs(values["amp_gain"] - (50 + (13-ref["dbu"])/.4)) > .0001
                    or hashlib.sha256(cap.get("json", "").encode()).hexdigest() != ref["sha256"]):
                raise ValueError(f"Check model and gain in {path.name}")
        else:
            expected = {**bank["base"], **rig["controls"], "amp_damping": 0, "amp_impact": 0}
            if cap.get("json") or any(values[k] != v for k, v in expected.items() if k.startswith("amp_")):
                raise ValueError(f"Check Obsidian II settings in {path.name}")


def level_steps(passages):
    # First two seconds of each passage plus the original 500 ms lead-in.
    short = passages[:, :120000]
    return np.stack([short * 10**(step/20) for step in (-12, -6, 0)]).astype("<f4")


def response(rendered):
    audio = rendered.astype(float).reshape(3, 5, 120000)[:, :, 24000:]
    rms = np.sqrt(np.mean(audio**2, axis=-1))
    if not np.isfinite(rms).all() or rms.min() < 1e-6:
        raise ValueError("Check playing level in the first two seconds of every passage")
    levels = 20 * np.log10(rms)
    change = levels[2] - levels[0]
    return {"rms_dbfs": levels.tolist(), "change_db": change.tolist(),
            "median_db": float(np.median(change)), "peak": float(np.max(np.abs(audio)))}


def measure_response(engine, path, source, tmp):
    # Copy in the temporary directory so the original bank always retains its gate.
    root = preset_xml(path)
    gate = root.find("./PARAMETERS/PARAM[@id='gate_on']")
    if gate is None:
        raise ValueError(f"Gate missing in {path.name}")
    gate.set("value", "0")
    xml = ET.tostring(root, encoding="utf-8")
    preset, dst = tmp / "gate-off.strata", tmp / "levels.f32"
    preset.write_bytes(b"VC2!" + len(xml).to_bytes(4, "little") + xml + b"\0")
    subprocess.run([engine.resolve(), preset, source, dst], check=True)
    data = np.fromfile(dst, "<f4")
    dst.unlink()
    return response(data)


def run(engine, presets, wav, starts, output, channel=1, mode="all", summary_only=False, dynamics=False):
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
    prefix = "AB - " if mode == "heads" else ""
    files = [(r, presets / (prefix+r["name"]+".strata")) for r in select_rigs(bank, mode)]
    if mode == "heads":
        verify_heads(bank, files)
    output.mkdir(parents=True, exist_ok=False)
    y, levels = {}, {}
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp) / "in.f32"
        passages = np.stack([x[s-rate//2:s+4*rate] for s in samples]).astype("<f4")
        passages.tofile(src)
        if dynamics:
            steps = Path(tmp) / "steps.f32"
            level_steps(passages).tofile(steps)
        for rig, path in files:
            key = rig["id"]
            dst = Path(tmp) / (key+".f32")
            subprocess.run([engine.resolve(), path.resolve(), src, dst], check=True)
            data = np.fromfile(dst, "<f4").reshape(5, 216000)[:, 24000:].copy()
            dst.unlink()
            if not np.isfinite(data).all() or np.min(np.std(data, axis=1)) < .00001:
                raise ValueError("Invalid or silent render for " + key)
            if np.max(abs(data)) >= .85:
                print("Check output limiting for", key)
            y[key] = data.astype(float)
            if not summary_only:
                data.tofile(output / (key+".test"))
            if dynamics:
                levels[key] = measure_response(engine, path, steps, Path(tmp))
    if dynamics:
        (output / "dynamics.json").write_text(json.dumps(levels, indent=2), encoding="utf-8")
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
    parser.add_argument("--mode", choices=("all", "legacy", "heads"), default="all")
    parser.add_argument("--summary-only", action="store_true", help="Skip audio files")
    parser.add_argument("--dynamics", action="store_true", help="Also test -12/-6/0 dB input with gate off")
    print(run(**vars(parser.parse_args())))

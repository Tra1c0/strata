"""Generate Strata 0.4.4 v3 presets from local hash-pinned NAMs. No network or audio access."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
from urllib.parse import unquote, urlsplit
import xml.etree.ElementTree as ET

RECIPE = Path(__file__).with_name("gen2.json")
TRIMS = {"Live": 0.2, "Cubase": -10.98, "WAV": -12.0}


def model_name(capture):
    return Path(unquote(urlsplit(capture["url"]).path)).name


def encode(recipe, rig, trim, models):
    params = {**recipe["common"], **rig["params"], "input": trim}
    if recipe["version"] != 3 or len(params) != 118 or not all(map(math.isfinite, params.values())):
        raise ValueError("Expected 118 finite parameters for Strata 0.4.4")
    if not -24 <= trim <= 24:
        raise ValueError("Input trim outside -24..24 dB")
    capture = rig.get("capture")
    if (params["amp_model"] == 3) != bool(capture):
        raise ValueError("Capture and amp model disagree")
    root = ET.Element("STRATA", version="3", program=str(rig["program"]), inputChannel="0")
    controls = ET.SubElement(root, "PARAMETERS")
    for key, value in sorted(params.items()):
        ET.SubElement(controls, "PARAM", id=key, value=str(value))
    ET.SubElement(root, "Impulse", name="", length="0", data="0.")
    ET.SubElement(root, "Impulses")
    node = ET.SubElement(root, "Capture", calibrate="0", interfaceDbu="12",
                         quality="full", cab="1" if capture else "0")
    if capture:
        name = model_name(capture)
        raw = (models / name).read_bytes()
        if hashlib.sha256(raw).hexdigest() != capture["sha256"]:
            raise ValueError(f"Unexpected SHA-256 for {name}")
        node.set("file", name)
        node.set("json", raw.decode("utf-8"))
    ET.SubElement(root, "Midi")
    ET.SubElement(root, "Metronome", bpm="120", level="-12")
    xml = ET.tostring(root, encoding="utf-8", xml_declaration=True)
    return b"VC2!" + struct.pack("<I", len(xml)) + xml + b"\0"


def build(models, out, touch=0.0, damping=0.0, impact=0.0, g2_cab=False):
    if not (0 <= damping <= 100 and 0 <= impact <= 100):
        raise ValueError("Amp controls outside 0..100 %")
    if not 0 <= touch <= 100:
        raise ValueError("Touch outside 0..100 %")
    recipe = json.loads(RECIPE.read_text(encoding="utf-8"))
    recipe["common"].update(di_touch=touch, amp_damping=damping, amp_impact=impact, cab_gen2=int(g2_cab))
    # Validate both assets before creating any files. Never overwrite an earlier run.
    files = {out / mode / (name + ".strata"): encode(recipe, rig, trim, models)
             for name, rig in recipe["rigs"].items() for mode, trim in TRIMS.items()}
    for path in files:
        if path.exists():
            raise FileExistsError(path)
    for path, contents in files.items():
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open("xb") as stream:
            stream.write(contents)
    return len(files)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--models", type=Path, default=Path("privat/models"))
    parser.add_argument("--out", type=Path, default=Path("privat/gen2"))
    parser.add_argument("--touch", type=float, default=0, help="FX1 Touch in percent, default 0")
    parser.add_argument("--damping", type=float, default=0, help="Pre-distortion low damping in percent")
    parser.add_argument("--impact", type=float, default=0, help="Post-distortion pick accent in percent")
    parser.add_argument("--g2-cab", action="store_true", help="Use the new synthetic cabinet bank")
    args = parser.parse_args()
    try:
        count = build(args.models, args.out, args.touch, args.damping, args.impact, args.g2_cab)
    except (ValueError, OSError) as exc:
        parser.error(str(exc))
    print(f"{count} presets in {args.out}")

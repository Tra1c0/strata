"""Small optional CLI for the native lab. No network or third-party Python packages."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
from urllib.parse import unquote, urlsplit

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]


def stage(models, out):
    book = HERE.parent / "rigmatch" / "gen2.json"
    files = {"gen2.json": book, "phrase.pcm": REPO / "assets" / "phrase.pcm",
             "result.html": HERE / "result.html"}
    for key, rig in json.loads(book.read_bytes())["rigs"].items():
        if "capture" not in rig:
            continue
        model = rig["capture"]
        p = models / Path(unquote(urlsplit(model["url"]).path)).name
        if hashlib.sha256(p.read_bytes()).hexdigest() != model["sha256"]:
            raise ValueError(f"SHA-256 mismatch for {key}")
        files[key[2:] + ".nam"] = p
    for name in ("README.md", "COPYING"):
        if (models / name).is_file():
            files[name] = models / name
    out.mkdir(parents=True, exist_ok=False)
    for name, src in files.items():
        shutil.copyfile(src, out / name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    data = commands.add_parser("stage")
    data.add_argument("--models", type=Path, required=True)
    data.add_argument("--out", type=Path, required=True)
    for action in ("reference", "pair", "replay"):
        sub = commands.add_parser(action)
        sub.add_argument("--engine", type=Path, required=True, help="Strata-Lab executable")
        sub.add_argument("--data", type=Path)
        sub.add_argument("--target", "--wet", type=Path, required=True)
        sub.add_argument("--probe", "--dry", type=Path, required=action == "pair")
        sub.add_argument("--out", type=Path, required=True)
        sub.add_argument("--start", type=float)
        sub.add_argument("--probe-start", type=float)
        sub.add_argument("--target-channel", type=int, choices=(1, 2))
        sub.add_argument("--dry-channel", type=int, choices=(1, 2))
        if action == "replay":
            sub.add_argument("--run", type=Path, required=True)
        else:
            sub.add_argument("--trim", type=float)
    a = parser.parse_args()
    if a.action == "stage":
        return stage(a.models, a.out)
    prior = {}
    extra = []
    if a.action == "replay":
        path = a.run / "manifest.json"
        prior = json.loads(path.read_bytes())
        if prior["demo"] != (a.probe is None):
            parser.error("Provide the original type of probe (demo or --dry).")
        extra = [path]
    pair = a.action == "pair" or prior.get("pair_requested")
    if a.probe_start is not None and (pair or not a.probe):
        parser.error("--probe-start requires an independent DI")
    def value(key, attr, default):
        arg = getattr(a, attr, None)
        return str(prior.get(key, default) if arg is None else arg)
    cmd = [a.engine.resolve(), a.data or a.engine.parent / "data", a.target,
           a.probe.resolve() if a.probe else "demo", a.out, value("start_s", "start", 0),
           "pair" if pair else value("probe_s", "probe_start", 0),
           value("trim_db", "trim", 0 if a.probe else -1),
           value("reference_channel", "target_channel", 1), value("di_channel", "dry_channel", 1), *extra]
    raise SystemExit(subprocess.run(cmd).returncode)


if __name__ == "__main__":
    main()

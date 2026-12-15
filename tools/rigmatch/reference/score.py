"""Score five local, aligned, 4-second mono renders per rig, little-endian float32 at 48 kHz."""
import json
from pathlib import Path
import numpy as np
from scipy import signal

CENTRES = [80,100,125,160,200,250,315,400,500,630,800,1000,1250,1600,2000,2500,3150,4000,5000,6300]
HEADS = ("red", "mark", "peavey", "bad")


def curve(y):
    if y.shape != (5, 192000) or not np.isfinite(y).all() or np.min(np.std(y, axis=1)) < .00001:
        raise ValueError("Check mono level, duration and finite samples")
    f, p = signal.welch(y, fs=48000, nperseg=8192)
    bands = [p[:, (f > h / 2**(1/6)) & (f <= h * 2**(1/6))].sum(axis=1) for h in CENTRES]
    levels = 10 * np.log10(1e-14 + np.array(bands).T)
    return levels - levels.mean(axis=1, keepdims=True)


def evaluate(renders):
    shapes = {k: curve(v) for k,v in renders.items()}
    reference = np.median([shapes[n] for n in HEADS], axis=0)
    return {k: np.mean(abs(shape-reference), axis=1) for k,shape in shapes.items() if k != "full"}


def select_rigs(bank, mode):
    if mode == "heads":
        return [r for r in bank["rigs"] if r["id"] in bank["comparison"]]
    if mode == "legacy":
        return bank["rigs"][:9]
    if mode == "all":
        return bank["rigs"]
    raise ValueError("Unknown bank")


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("all", "legacy", "heads"), default="all")
    bank = json.loads(Path(__file__).with_name("bank.json").read_text(encoding="utf-8"))
    rigs = select_rigs(bank, parser.parse_args().mode)
    data = {r["id"]: np.fromfile(r["id"]+".test", "<f4").astype(float).reshape(5,-1)
            for r in rigs if r["id"] != "full"}
    for key, scores in evaluate(data).items():
        print(key, np.round(scores, 2), round(float(scores.mean()), 2))

"""Reproducible capture x IR x trim comparison through strata-render.

Every variant renders the same DI passage with the isolated reference settings (FX1, pedals, EQ and
post FX off, tone stack and master at 0 dB, cab slot A only, mix 100 %, room 0, mic edge 30 % = 0 dB).
The script writes, under <out>/<run id>/:

  raw/<variant>.wav        engine output, 32-bit float, untouched (also _noise and _decay passages)
  raw/<variant>.json       the renderer's log: input, capture and output hashes, every parameter value
  raw/<variant>-di.wav ... measuring points after FX1, FX2, amp and cab when "taps" is true
  matched/<variant>.flac   same, constant gain to the common integrated loudness, 24 bit
  blind/<code>.flac        the matched files under neutral names (key in blind-key.json)
  metrics.csv              loudness, true peak, attack, bass decay, dynamics, HF share, noise, runtime;
                           pm_* columns come from the "decay_s" passage (palm mutes with gaps)
  manifest.json            git revision, input hash, model and IR hashes, every parameter, seed

Private DI recordings stay local: nothing here copies audio into the repository.

usage: python -m tools.rigmatch.compare config.json   (see round-a.example.json)

Config keys: renderer, input (DI file), input_gain_db, passage_s / decay_s / noise_s ([start, end] in
seconds), out, run_id, block, output_db, target_lufs, seed, taps, captures [{id, path}], cabs (factory
cabinet indices), gains (amp_gain values: 50 = 0 dB capture trim, 0.4 dB per step), reuse_raw.
Each capture adds one "nocab" check render at gain 50: if it already sounds like a cabinet, the capture
includes one. Exit status 0 when the matched loudness spread is <= 0.2 LU and every true peak < -1 dBTP.
"""
from __future__ import annotations

import csv
import hashlib
import json
import random
import subprocess
import sys
import time
from dataclasses import dataclass
from pathlib import Path

import numpy as np
import soundfile as sf
from scipy import signal

# ---------------------------------------------------------------- loudness (ITU-R BS.1770-4)


def _k_weighting(fs: float):
    """K-weighting as two biquads, designed for any sample rate (same analog prototype as BS.1770)."""
    # Stage 1: high shelf, +4 dB above ~1.5 kHz.
    f0, gain_db, q = 1681.974450955533, 3.999843853973347, 0.7071752369554196
    k = np.tan(np.pi * f0 / fs)
    vh = 10 ** (gain_db / 20)
    vb = vh ** 0.4996667741545416
    a0 = 1 + k / q + k * k
    b1 = [(vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0]
    a1 = [1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0]
    # Stage 2: high pass at ~38 Hz.
    f0, q = 38.13547087602444, 0.5003270373238773
    k = np.tan(np.pi * f0 / fs)
    a0 = 1 + k / q + k * k
    b2 = [1, -2, 1]
    a2 = [1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0]
    return (b1, a1), (b2, a2)


def integrated_loudness(x: np.ndarray, fs: float) -> float:
    """Integrated loudness in LUFS of a (frames, channels) array."""
    x = np.atleast_2d(x.T).T if x.ndim == 1 else x
    (b1, a1), (b2, a2) = _k_weighting(fs)
    y = signal.lfilter(b2, a2, signal.lfilter(b1, a1, x, axis=0), axis=0)
    block, hop = int(0.4 * fs), int(0.1 * fs)
    if len(y) < block:
        return -np.inf
    starts = np.arange(0, len(y) - block + 1, hop)
    power = np.array([np.mean(y[s:s + block] ** 2, axis=0).sum() for s in starts])
    lk = -0.691 + 10 * np.log10(power + 1e-30)
    keep = lk > -70
    if not keep.any():
        return -np.inf
    rel = -0.691 + 10 * np.log10(np.mean(power[keep])) - 10
    keep &= lk > rel
    return float(-0.691 + 10 * np.log10(np.mean(power[keep])))


def true_peak_db(x: np.ndarray) -> float:
    up = signal.resample_poly(x, 4, 1, axis=0)
    return float(20 * np.log10(np.max(np.abs(up)) + 1e-30))


# ---------------------------------------------------------------- performance measures


def _envelope_db(x: np.ndarray, fs: float, ms: float) -> np.ndarray:
    a = np.exp(-1.0 / (ms * 1e-3 * fs))
    e = signal.lfilter([1 - a], [1, -a], np.abs(x))
    return 20 * np.log10(e + 1e-12)


def onsets(di: np.ndarray, fs: float, rise_db: float = 10.0, floor_db: float = -50.0, gap_ms: float = 60.0):
    """Sample positions where the DI envelope jumps by rise_db within 10 ms above floor_db (relative to peak)."""
    env = _envelope_db(di, fs, 2.0)
    env -= env.max()
    lag = int(0.010 * fs)
    rise = env[lag:] - env[:-lag]
    cand = np.flatnonzero((rise > rise_db) & (env[lag:] > floor_db)) + lag
    out, last = [], -10 ** 9
    for c in cand:
        if c - last > gap_ms * 1e-3 * fs:
            out.append(int(c))
            last = c
    return np.array(out, dtype=int)


def stops(di: np.ndarray, fs: float, drop_db: float = 15.0, play_db: float = -35.0):
    """Sample positions where the DI falls by drop_db within 40 ms from a playing level."""
    env = _envelope_db(di, fs, 3.0)
    env -= env.max()
    lag = int(0.040 * fs)
    fall = env[:-lag] - env[lag:]
    cand = np.flatnonzero((fall > drop_db) & (env[:-lag] > play_db))
    out, last = [], -10 ** 9
    for c in cand:
        if c - last > int(0.15 * fs):
            out.append(int(c))
            last = c
    return np.array(out, dtype=int)


def measures(di: np.ndarray, y: np.ndarray, fs: float) -> dict:
    """Attack, bass decay after stops, dynamic slope and HF share of a mono output y for input di."""
    on = onsets(di, fs)
    w = lambda a, b: (int(a * 1e-3 * fs), int(b * 1e-3 * fs))
    (a0, a1), (s0, s1) = w(5, 20), w(40, 120)
    attack, ins, outs = [], [], []
    for t in on:
        if t + s1 >= len(y):
            continue
        e1, e2 = np.mean(y[t + a0:t + a1] ** 2), np.mean(y[t + s0:t + s1] ** 2)
        if e2 > 0:
            attack.append(10 * np.log10(e1 / e2 + 1e-30))
        ins.append(20 * np.log10(np.max(np.abs(di[t:t + a1])) + 1e-12))
        outs.append(20 * np.log10(np.max(np.abs(y[t:t + a1])) + 1e-12))
    slope = float(np.polyfit(ins, outs, 1)[0]) if len(ins) > 4 and np.ptp(ins) > 3 else float("nan")

    # Bass decay: time for the <150 Hz output envelope to fall 20 dB after a stop, skipping overlaps.
    sos = signal.butter(4, 150, "low", fs=fs, output="sos")
    low = _envelope_db(signal.sosfilt(sos, y), fs, 5.0)
    decays = []
    for t in stops(di, fs):
        nxt = on[on > t]
        limit = int(min(len(y), (nxt[0] if len(nxt) else len(y)), t + int(0.6 * fs)))
        if limit - t < int(0.05 * fs):
            continue
        ref = low[t]
        below = np.flatnonzero(low[t:limit] < ref - 20)
        if len(below):
            decays.append(below[0] / fs * 1e3)
    # Low-end articulation between fast notes (palm-mute chugs rarely leave room for a full decay):
    # how far the <150 Hz envelope falls from just after one onset to just before the next.
    depths = []
    for t0, t1 in zip(on[:-1], on[1:]):
        if t1 - t0 < int(0.060 * fs) or t1 >= len(low):
            continue
        peak = np.max(low[t0:t0 + int(0.030 * fs)])
        dip = np.min(low[t1 - int(0.015 * fs):t1])
        depths.append(peak - dip)
    spec = np.abs(np.fft.rfft(y * np.hanning(len(y)))) ** 2
    f = np.fft.rfftfreq(len(y), 1 / fs)
    hf = 10 * np.log10(spec[f > 5000].sum() / (spec.sum() + 1e-30) + 1e-30)
    fizz = 10 * np.log10(spec[(f > 6000) & (f < 12000)].sum() / (spec[(f > 500) & (f < 3000)].sum() + 1e-30))
    return {
        "onsets": int(len(on)),
        "attack_db": float(np.median(attack)) if attack else float("nan"),
        "stops": int(len(decays)),
        "bass_decay_ms": float(np.median(decays)) if decays else float("nan"),
        "lf_depth_db": float(np.median(depths)) if depths else float("nan"),
        "dyn_slope": slope,
        "hf_share_db": float(hf),
        "fizz_ratio_db": float(fizz),
    }


# ---------------------------------------------------------------- rendering


REFERENCE = {
    # FX1, pedals, EQ and post FX off; amp neutral; cab slot A only, mix 100 %, room 0, mic edge 30 % = 0 dB.
    "bypass": 0, "di_solo": 0, "input": 0, "transpose": 12,
    "fx1_on": 0, "fx2_on": 0, "amp_on": 1, "cab_on": 1, "eq_on": 0, "fx3_on": 0,
    "amp_bass": 0, "amp_mid": 0, "amp_treble": 0, "amp_presence": 0, "amp_master": 0,
    "cab_a_on": 1, "cab_b_on": 0, "cab_mix": 100, "cab_room": 0, "cab_micedge": 30, "cab_level": 0,
    "cab_a_level": 0, "cab_a_pan": 0, "cab_a_delay": 0, "cab_a_phase": 0, "cab_with_capture": 0,
}


@dataclass
class Variant:
    name: str
    capture: Path
    cab: int | None      # factory cabinet index, or None for cab off
    gain: float          # amp_gain; 50 = 0 dB capture trim, 0.4 dB per step


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def reference_params(v: Variant, output_db: float) -> dict:
    params = dict(REFERENCE, amp_gain=v.gain, output=output_db)
    if v.cab is None:
        params["cab_on"] = 0
    else:
        params["cab_model"] = v.cab
    return params


def render(binary: Path, src: Path, dst: Path, v: Variant, output_db: float, block: int,
           taps: bool = False) -> tuple[dict, float]:
    """Renders src to dst. The renderer writes dst with .json next to it: hashes and every parameter value."""
    params = reference_params(v, output_db)
    cmd = [str(binary), str(src), str(dst), "--preset", "0", "--block", str(block), "--capture", str(v.capture),
           "--log", str(dst.with_suffix(".json"))]
    if taps:
        cmd.append("--taps")
    for k, val in params.items():
        cmd += ["--set", f"{k}={val}"]
    t = time.perf_counter()
    subprocess.run(cmd, check=True, capture_output=True, text=True)
    return params, time.perf_counter() - t


def render_log(dst: Path) -> dict:
    """The renderer's own record of a render, without machine-specific paths."""
    path = dst.with_suffix(".json")
    if not path.exists():
        return {}
    log = json.loads(path.read_text())

    def strip(entry):
        if isinstance(entry, dict):
            return {k: strip(v) for k, v in entry.items() if k != "path"}
        return entry
    return strip(log)


def main(config_path: str) -> int:
    cfg = json.loads(Path(config_path).read_text())
    binary = Path(cfg["renderer"])
    di_path = Path(cfg["input"])
    out_root = Path(cfg["out"])
    run_id = cfg.get("run_id") or time.strftime("%Y%m%d-%H%M%S")
    run = out_root / run_id
    for d in ("raw", "matched", "blind", "input"):
        (run / d).mkdir(parents=True, exist_ok=True)

    x, fs = sf.read(di_path, dtype="float64", always_2d=True)
    di_full = x[:, int(cfg.get("channel", 0))]
    scale = 10 ** (cfg.get("input_gain_db", 0.0) / 20)
    pre = float(cfg.get("preroll_s", 0.5))

    def excerpt(name: str, a: float, b: float) -> tuple[Path, np.ndarray]:
        seg = di_full[int((a - pre) * fs):int(b * fs)] * scale
        p = run / "input" / f"{name}.wav"
        sf.write(p, seg.astype(np.float32), int(fs), subtype="FLOAT")
        return p, seg[int(pre * fs):]

    passage_path, passage = excerpt("passage", *cfg["passage_s"])
    noise_path, _ = excerpt("noise", *cfg["noise_s"])
    # Palm mutes with gaps: attack, bass decay and dynamics are measured here, not on the riff.
    decay_path, decay = excerpt("decay", *cfg["decay_s"]) if "decay_s" in cfg else (None, None)
    taps = bool(cfg.get("taps", False))

    variants: list[Variant] = []
    for cap in cfg["captures"]:
        for cab in cfg["cabs"]:
            for g in cfg["gains"]:
                variants.append(Variant(f'{cap["id"]}_cab{cab}_g{g:g}', Path(cap["path"]), cab, g))
    checks = [Variant(f'{cap["id"]}_nocab_g50', Path(cap["path"]), None, 50) for cap in cfg["captures"]]

    block, output_db = int(cfg.get("block", 128)), float(cfg.get("output_db", -12.0))
    rows, manifest = [], {
        "run_id": run_id,
        "git": subprocess.run(["git", "rev-parse", "HEAD"], capture_output=True, text=True,
                              cwd=Path(__file__).resolve().parents[2]).stdout.strip(),
        "renderer": str(binary), "renderer_sha256": sha256(binary),
        "input": di_path.name, "input_sha256": sha256(di_path), "sample_rate": fs,
        "input_gain_db": cfg.get("input_gain_db", 0.0), "passage_s": cfg["passage_s"], "noise_s": cfg["noise_s"],
        "decay_s": cfg.get("decay_s"), "reference": REFERENCE,
        "block": block, "output_db": output_db, "target_lufs": cfg.get("target_lufs", -20.0),
        "seed": cfg.get("seed", 20261214),
        "captures": {c["id"]: {"file": Path(c["path"]).name, "sha256": sha256(Path(c["path"]))} for c in cfg["captures"]},
        "cabs": cfg["cabs"], "variants": {},
    }

    def cut(y: np.ndarray) -> np.ndarray:
        return y[int(pre * fs):]

    for v in variants + checks:
        raw = run / "raw" / f"{v.name}.wav"
        noise_raw = run / "raw" / f"{v.name}_noise.wav"
        decay_raw = run / "raw" / f"{v.name}_decay.wav"
        jobs = [(passage_path, raw, taps), (noise_path, noise_raw, False)]
        if decay_path is not None:
            jobs.append((decay_path, decay_raw, False))
        params, secs = reference_params(v, output_db), float("nan")
        for i, (src, dst, with_taps) in enumerate(jobs):
            if cfg.get("reuse_raw") and dst.exists() and dst.with_suffix(".json").exists():
                continue
            _, t = render(binary, src, dst, v, output_db, block, with_taps)
            if i == 0:
                secs = t
        y, _ = sf.read(raw, dtype="float64", always_2d=True)
        y = cut(y)
        yn, _ = sf.read(noise_raw, dtype="float64", always_2d=True)
        yn = cut(yn)
        lufs = integrated_loudness(y, fs)
        m = measures(passage, y[:, 0], fs)
        if decay_path is not None:
            yd, _ = sf.read(decay_raw, dtype="float64", always_2d=True)
            md = measures(decay, cut(yd)[:, 0], fs)
            m.update({f"pm_{k}": md[k] for k in ("onsets", "attack_db", "stops", "bass_decay_ms", "lf_depth_db",
                                                 "dyn_slope")})
        rows.append({"variant": v.name, "capture": v.capture.name, "cab": "off" if v.cab is None else v.cab,
                     "amp_gain": v.gain, "trim_db": round((v.gain - 50) * 0.4, 2),
                     "raw_peak_dbfs": float(20 * np.log10(np.max(np.abs(y)) + 1e-30)),
                     "lufs_raw": lufs, "noise_raw_dbfs": float(10 * np.log10(np.mean(yn ** 2) + 1e-30)),
                     "runtime_x_realtime": secs / (len(y) / fs + pre), **m, "_y": y, "check": v.cab is None})
        manifest["variants"][v.name] = {"params": params, "raw_sha256": sha256(raw), "render": render_log(raw)}
        print(f"{v.name}: {lufs:.1f} LUFS raw, attack {m['attack_db']:.1f} dB, fizz {m['fizz_ratio_db']:.1f} dB")

    # Common loudness, then lower everything together if a true peak exceeds -1 dBTP.
    target = float(cfg.get("target_lufs", -20.0))
    main_rows = [r for r in rows if not r["check"]]
    for r in main_rows:
        r["match_gain_db"] = target - r["lufs_raw"]
    worst = max(true_peak_db(r["_y"] * 10 ** (r["match_gain_db"] / 20)) for r in main_rows)
    shift = min(0.0, -1.0 - 0.1 - worst)
    rnd = random.Random(manifest["seed"])
    codes = [f"X{i + 1:02d}" for i in range(len(main_rows))]
    rnd.shuffle(codes)
    key = {}
    for r, code in zip(main_rows, codes):
        g = 10 ** ((r["match_gain_db"] + shift) / 20)
        z = r["_y"] * g
        r["match_gain_db"] += shift
        r["lufs_matched"] = integrated_loudness(z, fs)
        r["true_peak_dbtp"] = true_peak_db(z)
        r["noise_matched_dbfs"] = r["noise_raw_dbfs"] + r["match_gain_db"]
        mono = z[:, 0] if np.allclose(z[:, 0], z[:, 1], atol=1e-7) else z
        sf.write(run / "matched" / f'{r["variant"]}.flac', mono, int(fs), subtype="PCM_24")
        sf.write(run / "blind" / f"{code}.flac", mono, int(fs), subtype="PCM_24")
        key[code] = r["variant"]
        r["blind_code"] = code
    manifest["common_shift_db"] = shift
    (run / "blind-key.json").write_text(json.dumps(dict(sorted(key.items())), indent=2))
    (run / "manifest.json").write_text(json.dumps(manifest, indent=2))

    fields = [k for k in rows[0] if not k.startswith("_")] + ["match_gain_db", "lufs_matched", "true_peak_dbtp",
                                                               "noise_matched_dbfs", "blind_code"]
    with open(run / "metrics.csv", "w", newline="") as f:
        wr = csv.DictWriter(f, fieldnames=list(dict.fromkeys(fields)), extrasaction="ignore")
        wr.writeheader()
        for r in rows:
            wr.writerow({k: (round(v, 3) if isinstance(v, float) else v) for k, v in r.items() if not k.startswith("_")})
    spread = max(r["lufs_matched"] for r in main_rows) - min(r["lufs_matched"] for r in main_rows)
    tp = max(r["true_peak_dbtp"] for r in main_rows)
    print(f"run {run_id}: {len(main_rows)} variants, loudness spread {spread:.2f} LU, max true peak {tp:.2f} dBTP")
    return 0 if spread <= 0.2 and tp < -1.0 else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))

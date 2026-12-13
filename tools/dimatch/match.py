"""Comparing a source recording with a reference: per-pitch harmonic differences -> one smooth curve."""
from __future__ import annotations

from dataclasses import dataclass

import numpy as np

from .measure import Measurement, third_octaves

MIN_SHARED = 8


class NotEnoughOverlap(ValueError):
    pass


@dataclass
class Curve:
    freqs: np.ndarray       # node frequencies (third octaves)
    db: np.ndarray          # reference minus source, mean over 200 Hz-2 kHz set to 0
    weight: np.ndarray      # observations supporting each node
    shared_pitches: int


def _mean_harmonics(notes, max_count):
    """Average levels per harmonic index over several takes of one pitch (relative and absolute)."""
    k = min(min(len(n.harmonics.freqs) for n in notes), max_count)
    freqs = np.mean([n.harmonics.freqs[:k] for n in notes], axis=0)

    def power_mean_db(arrays):
        # average in power, not in dB: a partial sitting in a pick-position notch on one take
        # must not drag the mean down by tens of dB
        return 10 * np.log10(np.mean([10 ** (a / 10) for a in arrays], axis=0) + 1e-30)

    rel = power_mean_db([n.harmonics.levels_db[:k] for n in notes])
    absolute = power_mean_db([n.harmonics.absolute_db()[:k] for n in notes])
    return freqs, rel, absolute


def _noise_at(measurement: Measurement, freqs: np.ndarray) -> np.ndarray:
    if measurement.noise is None:
        return np.full_like(freqs, -200.0)
    return np.interp(np.log(freqs), np.log(measurement.noise.freqs), measurement.noise.levels_db)


def compare(source: Measurement, reference: Measurement, smooth: float = 2.0, max_harmonics: int = 160) -> Curve:
    src, ref = source.by_pitch(), reference.by_pitch()
    shared = sorted(set(src) & set(ref))
    if len(shared) < MIN_SHARED:
        raise NotEnoughOverlap(
            f"Only {len(shared)} shared notes between source and reference; at least {MIN_SHARED} are needed. "
            "Play single notes in the same range (and tuning) as the reference.")
    fmax = min(source.fmax, reference.fmax)
    nodes = third_octaves(80.0, min(fmax, 16000.0))
    log_nodes = np.log(nodes)

    rows, values, pitch_index = [], [], []
    for p_i, pitch in enumerate(shared):
        fs, rs, abs_s = _mean_harmonics(src[pitch], max_harmonics)
        fr, rr, abs_r = _mean_harmonics(ref[pitch], max_harmonics)
        k = min(len(fs), len(fr))
        f = 0.5 * (fs[:k] + fr[:k])
        d = rr[:k] - rs[:k]
        # Partials buried near either noise floor cannot be compared or restored.
        ok = (abs_s[:k] > _noise_at(source, f) + 6) & (abs_r[:k] > _noise_at(reference, f) + 6)
        ok &= (f >= nodes[0]) & (f <= nodes[-1])
        for fi, di in zip(f[ok], d[ok]):
            rows.append(np.log(fi))
            values.append(di)
            pitch_index.append(p_i)

    rows = np.array(rows)
    values = np.array(values)
    pitch_index = np.array(pitch_index)
    n_nodes, n_pitch = len(nodes), len(shared)

    # Linear interpolation weights of each observation onto the node grid (log frequency).
    A = np.zeros((len(rows), n_nodes + n_pitch))
    pos = np.clip(np.searchsorted(log_nodes, rows) - 1, 0, n_nodes - 2)
    t = (rows - log_nodes[pos]) / (log_nodes[pos + 1] - log_nodes[pos])
    A[np.arange(len(rows)), pos] = 1 - t
    A[np.arange(len(rows)), pos + 1] = t
    A[np.arange(len(rows)), n_nodes + pitch_index] = 1.0   # free level offset per pitch

    # Smoothness (second differences) and an anchor: mean over 200 Hz-2 kHz is 0.
    reg = []
    for i in range(1, n_nodes - 1):
        r = np.zeros(n_nodes + n_pitch)
        r[i - 1], r[i], r[i + 1] = smooth, -2 * smooth, smooth
        reg.append(r)
    anchor = np.zeros(n_nodes + n_pitch)
    mid = (nodes >= 200) & (nodes <= 2000)
    anchor[:n_nodes][mid] = 10.0 / mid.sum()
    M = np.vstack([A, np.array(reg), anchor])
    v = np.concatenate([values, np.zeros(len(reg)), [0.0]])
    solution, *_ = np.linalg.lstsq(M, v, rcond=None)
    db = np.clip(solution[:n_nodes], -12.0, 12.0)

    weight = np.zeros(n_nodes)
    np.add.at(weight, pos, 1 - t)
    np.add.at(weight, pos + 1, t)
    return Curve(nodes, db, weight, len(shared))


def refresh_from(source: Measurement, reference: Measurement) -> float:
    """How much string refresh the source needs (0-1): faster treble decay than the reference."""
    def median_decay(m: Measurement, band: int):
        vals = [n.decays[band] for n in m.notes if band in n.decays]
        return float(np.median(vals)) if vals else None

    ratios = []
    for band in (2000, 4000, 8000):
        s, r = median_decay(source, band), median_decay(reference, band)
        if s is not None and r is not None and r < 0:
            ratios.append(s / r)
    if not ratios:
        return 0.0
    ratio = float(np.median(ratios))
    return float(np.clip((ratio - 1.0) / 1.5, 0.0, 1.0))

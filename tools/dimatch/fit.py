"""Fitting the plugin's parametric chain (pickup swap + EQ bands) to a comparison curve."""
from __future__ import annotations

from dataclasses import dataclass, field

import numpy as np
from scipy.optimize import least_squares

from .match import Curve

BAND_CENTRES = (150.0, 400.0, 900.0, 2000.0, 4500.0, 9000.0)


@dataclass
class PickupModel:
    resonance_hz: float
    q: float
    level_db: float = 0.0
    active: bool = False


@dataclass
class Band:
    type: str      # "peak", "lowshelf", "highshelf"
    hz: float
    q: float
    db: float


@dataclass
class FittedProfile:
    pickup: PickupModel
    eq: list[Band] = field(default_factory=list)
    rms_error_db: float = 0.0


def pickup_db(model: PickupModel, f: np.ndarray) -> np.ndarray:
    """Magnitude of the analog second-order resonant lowpass, normalised to 0 dB at DC."""
    x = f / model.resonance_hz
    return -10 * np.log10((1 - x * x) ** 2 + (x / model.q) ** 2)


def band_db(b: Band, f: np.ndarray) -> np.ndarray:
    """Analog magnitude of RBJ peak / shelf prototypes."""
    A = 10 ** (b.db / 40)
    s = 1j * f / b.hz
    if b.type == "peak":
        h = (s * s + s * (A / b.q) + 1) / (s * s + s / (A * b.q) + 1)
    elif b.type == "lowshelf":
        sa = np.sqrt(A)
        h = A * (s * s + sa / b.q * s + A) / (A * s * s + sa / b.q * s + 1)
    else:
        sa = np.sqrt(A)
        h = A * (A * s * s + sa / b.q * s + 1) / (s * s + sa / b.q * s + A)
    return 20 * np.log10(np.abs(h))


def model_db(profile: FittedProfile, source: PickupModel, f: np.ndarray) -> np.ndarray:
    out = pickup_db(profile.pickup, f) - pickup_db(source, f) + profile.pickup.level_db
    for b in profile.eq:
        out = out + band_db(b, f)
    return out


def _solve(curve: Curve, source: PickupModel, bands: list[tuple[str, float]], start: FittedProfile | None):
    """Least squares over the pickup terms plus the given bands (type, start frequency)."""
    f = curve.freqs
    w = np.sqrt(np.clip(curve.weight, 0, None)) + 0.2

    def unpack(p):
        pickup = PickupModel(float(np.exp(p[0])), float(np.exp(p[1])), float(p[2]), source.active)
        eq = [Band(kind, float(c * np.exp(p[3 + 3 * i])), float(np.exp(p[4 + 3 * i])), float(p[5 + 3 * i]))
              for i, (kind, c) in enumerate(bands)]
        return FittedProfile(pickup, eq)

    def residual(p):
        r = (model_db(unpack(p), source, f) - curve.db) * w
        # pull band gains towards 0 so the pickup terms explain what they can
        return np.concatenate([r, 0.3 * p[5::3]])

    if start is None:
        p0 = [np.log(source.resonance_hz), np.log(source.q), 0.0]
    else:
        p0 = [np.log(start.pickup.resonance_hz), np.log(start.pickup.q), start.pickup.level_db]
    lo = [np.log(1000.0), np.log(0.3), -24.0]
    hi = [np.log(20000.0), np.log(6.0), 24.0]
    for i, _ in enumerate(bands):
        prev = start.eq[i] if start is not None and i < len(start.eq) else None
        p0 += [np.log(prev.hz / bands[i][1]) if prev else 0.0, np.log(prev.q) if prev else 0.0, prev.db if prev else 0.0]
        lo += [np.log(0.6), np.log(0.5), -12.0]
        hi += [np.log(1.6), np.log(3.0), 12.0]
    result = least_squares(residual, np.array(p0), bounds=(np.array(lo), np.array(hi)))
    prof = unpack(result.x)
    used = curve.weight > 0
    err = model_db(prof, source, f[used]) - curve.db[used]
    prof.rms_error_db = float(np.sqrt(np.mean((err - np.mean(err)) ** 2)))
    return prof


def fit(curve: Curve, source: PickupModel, max_bands: int = len(BAND_CENTRES), min_gain_db: float = 0.15) -> FittedProfile:
    """Pickup swap first, then EQ bands one at a time, each kept only if it lowers the error noticeably."""
    best = _solve(curve, source, [], None)
    chosen: list[tuple[str, float]] = []
    candidates = [("lowshelf", BAND_CENTRES[0])] + [("peak", c) for c in BAND_CENTRES[1:-1]] + [("highshelf", BAND_CENTRES[-1])]
    while len(chosen) < max_bands:
        trials = []
        for cand in candidates:
            if cand in chosen:
                continue
            trials.append((_solve(curve, source, chosen + [cand], best), cand))
        if not trials:
            break
        prof, cand = min(trials, key=lambda t: t[0].rms_error_db)
        if best.rms_error_db - prof.rms_error_db < min_gain_db:
            break
        best, chosen = prof, chosen + [cand]
    best.eq = [b for b in best.eq if abs(b.db) >= 0.25]
    return best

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


def fit(curve: Curve, source: PickupModel, bands: int = len(BAND_CENTRES)) -> FittedProfile:
    f = curve.freqs
    w = np.sqrt(np.clip(curve.weight, 0, None)) + 0.2
    centres = BAND_CENTRES[:bands]

    def unpack(p):
        pickup = PickupModel(float(np.exp(p[0])), float(np.exp(p[1])), float(p[2]), source.active)
        eq = []
        for i, c in enumerate(centres):
            kind = "lowshelf" if i == 0 else "highshelf" if i == len(centres) - 1 else "peak"
            eq.append(Band(kind, float(c * np.exp(p[3 + 3 * i])), float(np.exp(p[4 + 3 * i])), float(p[5 + 3 * i])))
        return FittedProfile(pickup, eq)

    def residual(p):
        prof = unpack(p)
        r = (model_db(prof, source, f) - curve.db) * w
        # gentle pull of band gains towards 0, so the pickup terms explain what they can
        return np.concatenate([r, 0.05 * p[5::3]])

    p0 = [np.log(source.resonance_hz), np.log(source.q), 0.0]
    lo = [np.log(1000.0), np.log(0.3), -24.0]
    hi = [np.log(20000.0), np.log(6.0), 24.0]
    for _ in centres:
        p0 += [0.0, np.log(1.0), 0.0]
        lo += [np.log(0.6), np.log(0.3), -12.0]
        hi += [np.log(1.6), np.log(4.0), 12.0]
    result = least_squares(residual, np.array(p0), bounds=(np.array(lo), np.array(hi)))
    prof = unpack(result.x)
    used = curve.weight > 0
    err = model_db(prof, source, f[used]) - curve.db[used]
    prof.rms_error_db = float(np.sqrt(np.mean((err - np.mean(err)) ** 2)))
    # drop bands that do almost nothing
    prof.eq = [b for b in prof.eq if abs(b.db) >= 0.25]
    return prof

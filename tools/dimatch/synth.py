"""Synthetic guitar-like test signals with known ground truth (no recordings needed)."""
from __future__ import annotations

import numpy as np
from scipy.signal import bilinear, lfilter


def pluck(midi: float, rate: int, seconds: float, brightness: float = 0.5, decay: float = 2.0,
          seed: int = 0, position: float | None = None) -> np.ndarray:
    """Karplus-Strong string. brightness 0..1 shapes excitation and loop filter, decay = T60 in seconds.

    With `position` (0..0.5, fraction of the string length) the string starts from a triangular
    pick shape plus a little noise, like a real pick; without it from a noise burst."""
    f0 = 440.0 * 2 ** ((midi - 69) / 12)
    n = len_samples = int(seconds * rate)
    period = rate / f0
    # Loop: delay N plus a two-tap averager (half a sample) -> N = period - 0.5
    delay = max(2, int(round(period - 0.5)))
    rng = np.random.default_rng(seed)
    if position is None:
        burst = rng.uniform(-1, 1, delay)
    else:
        k = max(1, int(round(position * delay)))
        shape = np.concatenate([np.linspace(0, 1, k, endpoint=False), np.linspace(1, 0, delay - k)])
        burst = shape - shape.mean() + 0.05 * rng.uniform(-1, 1, delay)
    # Darker excitation for low brightness: one-pole lowpass over the burst
    a = 0.15 + 0.8 * (1 - brightness)
    burst = lfilter([1 - a], [1, -a], burst)
    x = np.zeros(len_samples)
    x[:delay] = burst
    # Loop gain for the requested T60, loop filter mixes current/previous sample
    g = 10 ** (-3 / (decay * f0))
    c1 = 0.5 * (1 - 0.6 * brightness)
    c0 = 1 - c1
    a_coeffs = np.zeros(delay + 2)
    a_coeffs[0] = 1
    a_coeffs[delay] = -g * c0
    a_coeffs[delay + 1] = -g * c1
    y = lfilter([1.0], a_coeffs, x)
    y = y / (np.max(np.abs(y)) + 1e-12) * 0.5
    return y.astype(np.float32)


def pickup_coefficients(rate: int, f0: float, q: float) -> tuple[np.ndarray, np.ndarray]:
    """Second-order resonant lowpass of a passive pickup (coil inductance with cable capacitance)."""
    w0 = 2 * rate * np.tan(np.pi * f0 / rate)  # pre-warped so the resonance lands on f0
    return bilinear([w0 * w0], [1.0, w0 / q, w0 * w0], fs=rate)


def pickup_filter(x: np.ndarray, rate: int, f0: float, q: float) -> np.ndarray:
    b, a = pickup_coefficients(rate, f0, q)
    return lfilter(b, a, x).astype(np.float32)


def peak_filter(x: np.ndarray, rate: int, hz: float, q: float, db: float) -> np.ndarray:
    """RBJ peaking EQ, same design as the plugin's MatchEq."""
    A = 10 ** (db / 40)
    w = 2 * np.pi * hz / rate
    alpha = np.sin(w) / (2 * q)
    b = [1 + alpha * A, -2 * np.cos(w), 1 - alpha * A]
    a = [1 + alpha / A, -2 * np.cos(w), 1 - alpha / A]
    return lfilter(b, a, x).astype(np.float32)


def shelf_filter(x: np.ndarray, rate: int, kind: str, hz: float, q: float, db: float) -> np.ndarray:
    """RBJ low or high shelf, same design as the plugin's MatchEq."""
    A = 10 ** (db / 40)
    w = 2 * np.pi * hz / rate
    c, alpha = np.cos(w), np.sin(w) / (2 * q)
    sa = 2 * np.sqrt(A) * alpha
    if kind == "lowshelf":
        b = [A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa)]
        a = [(A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa]
    else:
        b = [A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa)]
        a = [(A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa]
    return lfilter(b, a, x).astype(np.float32)


def profile_chain(x: np.ndarray, rate: int, profile: dict) -> np.ndarray:
    """A DI through the target profile's pickup and EQ (what the plugin aims for)."""
    pk = profile["pickup"]
    y = pickup_filter(x, rate, pk["resonanceHz"], pk["q"])
    for band in profile["eq"]:
        if band["type"] == "peak":
            y = peak_filter(y, rate, band["hz"], band["q"], band["db"])
        else:
            y = shelf_filter(y, rate, band["type"], band["hz"], band["q"], band["db"])
    return y

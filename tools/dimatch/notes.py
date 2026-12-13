"""Finding single notes in a DI recording: onsets and pitch."""
from __future__ import annotations

from dataclasses import dataclass

import numpy as np

from .audio import Audio

HOP = 240           # 5 ms at 48 kHz
FMIN, FMAX = 30.0, 1400.0


@dataclass
class Note:
    start: int       # sample index of the onset
    end: int         # sample index where the note has decayed or the next one starts
    f0: float        # Hz
    midi: float
    peak_db: float   # dBFS of the loudest 5 ms frame


def _frame_db(x: np.ndarray) -> np.ndarray:
    frames = len(x) // HOP
    if frames == 0:
        return np.zeros(0)
    power = np.mean(x[: frames * HOP].reshape(frames, HOP).astype(np.float64) ** 2, axis=1)
    return 10 * np.log10(power + 1e-20)


def yin(x: np.ndarray, rate: int, fmin: float = FMIN, fmax: float = FMAX, threshold: float = 0.2) -> float | None:
    """YIN fundamental estimate of a short segment; None when no clear period is found."""
    tau_min = int(rate / fmax)
    tau_max = int(rate / fmin)
    w = len(x) - tau_max
    if w < tau_max:
        return None
    x = x.astype(np.float64)
    # Difference function via cumulative sums and FFT autocorrelation
    energy = np.cumsum(np.concatenate(([0.0], x * x)))
    n = 1 << int(np.ceil(np.log2(len(x) + w)))
    fx = np.fft.rfft(x, n)
    fw = np.fft.rfft(x[:w], n)
    corr = np.fft.irfft(fx * np.conj(fw), n)[: tau_max + 1]
    taus = np.arange(tau_max + 1)
    d = energy[w] + (energy[taus + w] - energy[taus]) - 2 * corr
    d[0] = 0
    cmnd = np.ones_like(d)
    running = np.cumsum(d[1:])
    cmnd[1:] = d[1:] * np.arange(1, tau_max + 1) / np.maximum(running, 1e-20)
    for tau in range(max(tau_min, 2), tau_max - 1):
        if cmnd[tau] < threshold and cmnd[tau] <= cmnd[tau + 1]:
            # parabolic refinement
            a, b, c = cmnd[tau - 1], cmnd[tau], cmnd[tau + 1]
            den = a + c - 2 * b
            shift = 0.5 * (a - c) / den if abs(den) > 1e-12 else 0.0
            return rate / (tau + shift)
    return None


def find_notes(audio: Audio, min_db: float = -50.0, rise_db: float = 9.0) -> list[Note]:
    """Plucked notes: a level jump of rise_db within 25 ms above min_db starts a note."""
    x, rate = audio.samples, audio.rate
    db = _frame_db(x)
    if len(db) == 0:
        return []
    onsets: list[int] = []
    refractory = int(0.08 * rate / HOP)
    look = 5  # frames (25 ms)
    last = -refractory
    i = look
    while i < len(db):
        base = db[max(0, i - look - 6): i - look + 1].min()
        if db[i] > min_db and db[i] - base > rise_db and i - last >= refractory:
            # walk back to the start of the rise
            j = i
            while j > 0 and db[j - 1] < db[j] - 1.0 and db[j - 1] > base + 1.0:
                j -= 1
            onsets.append(j)
            last = i
            # skip to the local maximum
            while i + 1 < len(db) and db[i + 1] >= db[i]:
                i += 1
        i += 1

    notes: list[Note] = []
    for k, frame in enumerate(onsets):
        stop = onsets[k + 1] if k + 1 < len(onsets) else len(db)
        seg = db[frame:stop]
        peak = float(seg.max())
        below = np.nonzero(seg < max(peak - 45.0, min_db - 10))[0]
        end_frame = frame + (int(below[0]) if len(below) else len(seg))
        start = frame * HOP
        end = end_frame * HOP
        a = start + int(0.02 * rate)
        b = a + int(0.12 * rate) + int(rate / FMIN)
        f0 = yin(x[a:min(b, end)], rate) if min(b, end) - a > int(rate / FMIN) * 2 else None
        if f0 is None:
            continue
        midi = 69 + 12 * np.log2(f0 / 440.0)
        notes.append(Note(start, end, float(f0), float(midi), peak))
    return notes

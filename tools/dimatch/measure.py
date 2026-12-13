"""Measurements of single notes: harmonic levels, band decay rates, noise floor."""
from __future__ import annotations

from dataclasses import dataclass, field
from pathlib import Path

import numpy as np
from scipy.signal import butter, sosfiltfilt

from .audio import Audio, load
from .notes import Note, find_notes

DECAY_BANDS = (250, 500, 1000, 2000, 4000, 8000)
AUDIO_SUFFIXES = {".wav", ".flac", ".mp3", ".aif", ".aiff", ".ogg"}


@dataclass
class Harmonics:
    freqs: np.ndarray      # Hz of each found partial, in order
    levels_db: np.ndarray  # level relative to the note's total harmonic power
    total_db: float = -200.0  # total harmonic power in dBFS (window-normalised)

    def absolute_db(self) -> np.ndarray:
        return self.levels_db + self.total_db


@dataclass
class Spectrum:
    freqs: np.ndarray      # third-octave centres
    levels_db: np.ndarray  # dBFS per band


@dataclass
class NoteMeasure:
    midi: int
    f0: float
    peak_db: float
    harmonics: Harmonics
    decays: dict[int, float]
    file: str = ""


@dataclass
class Measurement:
    notes: list[NoteMeasure] = field(default_factory=list)
    noise: Spectrum | None = None
    fmax: float = 20000.0
    lossy_low_bitrate: bool = False

    def by_pitch(self) -> dict[int, list[NoteMeasure]]:
        out: dict[int, list[NoteMeasure]] = {}
        for n in self.notes:
            out.setdefault(n.midi, []).append(n)
        return out


def third_octaves(lo: float = 80.0, hi: float = 16000.0) -> np.ndarray:
    k = np.arange(np.floor(3 * np.log2(lo / 1000)), np.ceil(3 * np.log2(hi / 1000)) + 1)
    return 1000.0 * 2 ** (k / 3)


def harmonics(audio: Audio, note: Note, count: int | None = None, window_ms: float = 300.0) -> Harmonics:
    rate = audio.rate
    if count is None:  # every partial up to the analysed bandwidth, at most 160
        count = int(np.clip(min(audio.fmax, 16000.0) / note.f0, 1, 160))
    a = note.start + int(0.01 * rate)
    b = min(note.end, a + int(window_ms / 1000 * rate))
    seg = audio.samples[a:b].astype(np.float64)
    if len(seg) < int(rate / note.f0) * 4:
        return Harmonics(np.zeros(0), np.zeros(0))
    win = np.hanning(len(seg))
    n = 1 << int(np.ceil(np.log2(len(seg) * 4)))
    mag = np.abs(np.fft.rfft(seg * win, n))
    bin_hz = rate / n
    freqs, power = [], []
    predicted = note.f0
    spacing = note.f0
    for k in range(1, count + 1):
        if predicted > min(audio.fmax, 0.45 * rate):
            break
        half = 0.25 * note.f0
        lo = max(1, int((predicted - half) / bin_hz))
        hi = min(len(mag) - 2, int((predicted + half) / bin_hz))
        if hi <= lo:
            break
        i = lo + int(np.argmax(mag[lo:hi + 1]))
        # parabolic peak interpolation in dB
        y0, y1, y2 = (20 * np.log10(mag[j] + 1e-20) for j in (i - 1, i, i + 1))
        den = y0 - 2 * y1 + y2
        shift = 0.5 * (y0 - y2) / den if abs(den) > 1e-9 else 0.0
        f = (i + shift) * bin_hz
        level = y1 - 0.25 * (y0 - y2) * shift
        if freqs:
            spacing = f - freqs[-1] if f > freqs[-1] else spacing
        freqs.append(f)
        power.append(10 ** (level / 10))
        predicted = f + spacing
    if not freqs:
        return Harmonics(np.zeros(0), np.zeros(0))
    power = np.array(power)
    levels = 10 * np.log10(power / power.sum())
    # scale so a full-scale sine reads 0 dBFS: peak of a Hann-windowed sine is A * sum(win) / 2
    total = 10 * np.log10(power.sum() / (win.sum() / 2) ** 2 + 1e-30)
    return Harmonics(np.array(freqs), levels, float(total))


def decay_rates(audio: Audio, note: Note, bands=DECAY_BANDS, seconds: float = 1.5,
                floor_db: float = -90.0) -> dict[int, float]:
    """Slope in dB/s of each octave band, from 50 ms after the onset for up to `seconds`."""
    rate = audio.rate
    a = note.start + int(0.05 * rate)
    b = min(note.end, a + int(seconds * rate))
    seg = audio.samples[a:b].astype(np.float64)
    out: dict[int, float] = {}
    frame = int(0.01 * rate)
    if len(seg) < frame * 20:
        return out
    for band in bands:
        if band * 1.41 >= min(audio.fmax, 0.45 * rate):
            continue
        sos = butter(4, [band / 1.41, band * 1.41], btype="bandpass", fs=rate, output="sos")
        y = sosfiltfilt(sos, seg)
        frames = len(y) // frame
        level = 10 * np.log10(np.mean(y[: frames * frame].reshape(frames, frame) ** 2, axis=1) + 1e-30)
        t = np.arange(frames) * frame / rate
        usable = level > max(floor_db, level.max() - 50)
        if usable.sum() < 10:
            continue
        slope = np.polyfit(t[usable], level[usable], 1)[0]
        out[band] = float(slope)
    return out


def noise_floor(audio: Audio, window_s: float = 0.5) -> Spectrum:
    """Third-octave spectrum of the quietest stretch (the 'silence' part of a session)."""
    x, rate = audio.samples.astype(np.float64), audio.rate
    if len(x) < 64:
        return Spectrum(third_octaves(), np.full(len(third_octaves()), -200.0))
    w = int(window_s * rate)
    if len(x) < w:
        w = len(x)
    hop = max(1, w // 4)
    starts = range(0, max(1, len(x) - w + 1), hop)
    quiet = min(starts, key=lambda s: float(np.mean(x[s:s + w] ** 2)))
    seg = x[quiet:quiet + w] * np.hanning(w)
    spec = np.abs(np.fft.rfft(seg)) ** 2 / (np.sum(np.hanning(w) ** 2) * rate / 2)
    freqs = np.fft.rfftfreq(w, 1 / rate)
    centres = third_octaves()
    levels = []
    for c in centres:
        band = (freqs >= c / 2 ** (1 / 6)) & (freqs < c * 2 ** (1 / 6))
        p = spec[band].sum() * (rate / w) if band.any() else 1e-30
        levels.append(10 * np.log10(p + 1e-30))
    return Spectrum(centres, np.array(levels))


def measure_audio(audio: Audio, min_db: float = -50.0) -> Measurement:
    m = Measurement(fmax=audio.fmax, lossy_low_bitrate=bool(audio.lossy and (audio.bitrate_kbps or 0) < 192))
    for note in find_notes(audio, min_db=min_db):
        h = harmonics(audio, note)
        if len(h.freqs) < 3:
            continue
        m.notes.append(NoteMeasure(int(round(note.midi)), note.f0, note.peak_db, h, decay_rates(audio, note), audio.path))
    m.noise = noise_floor(audio)
    return m


def measure_folder(path: str | Path, warn=print) -> Measurement:
    """All notes of all audio files in a folder (recursively), with the lowest noise floor found.
    Hidden files (".", "._" metadata from zip archives) are skipped; unreadable files are reported and skipped."""
    total = Measurement()
    files = sorted(p for p in Path(path).rglob("*")
                   if p.suffix.lower() in AUDIO_SUFFIXES and not p.name.startswith("."))
    for f in files:
        try:
            m = measure_audio(load(f))
        except (RuntimeError, ValueError, OSError) as e:
            warn(f"Übersprungen (nicht lesbar): {f} – {e}")
            continue
        total.notes += m.notes
        total.fmax = min(total.fmax, m.fmax)
        total.lossy_low_bitrate |= m.lossy_low_bitrate
        if m.noise is not None and (total.noise is None or np.median(m.noise.levels_db) < np.median(total.noise.levels_db)):
            total.noise = m.noise
    return total

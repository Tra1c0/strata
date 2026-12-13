"""Loading audio as mono float32 at the analysis rate."""
from __future__ import annotations

from dataclasses import dataclass
from math import gcd
from pathlib import Path

import numpy as np
import soundfile as sf
from scipy.signal import resample_poly

RATE = 48000


@dataclass
class Audio:
    samples: np.ndarray          # mono float32
    rate: int = RATE
    lossy: bool = False          # decoded from a lossy format (MP3)
    bitrate_kbps: int | None = None
    path: str = ""

    @property
    def fmax(self) -> float:
        """Highest frequency worth analysing: lossy encoders remove or smear the top octave."""
        return 15000.0 if self.lossy else 20000.0


def load(path: str | Path) -> Audio:
    path = Path(path)
    info = sf.info(str(path))
    data, rate = sf.read(str(path), dtype="float32", always_2d=True)
    mono = data.mean(axis=1).astype(np.float32)
    if rate != RATE:
        g = gcd(RATE, rate)
        mono = resample_poly(mono, RATE // g, rate // g).astype(np.float32)
    lossy = info.format.upper() in {"MPEG", "MP3", "OGG"}
    bitrate = None
    if lossy and info.duration > 0:
        bitrate = int(round(path.stat().st_size * 8 / info.duration / 1000))
    return Audio(mono, RATE, lossy, bitrate, str(path))

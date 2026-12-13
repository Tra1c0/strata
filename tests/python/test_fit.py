import numpy as np
import pytest
from scipy.signal import freqz

from tools.dimatch.audio import Audio
from tools.dimatch.fit import PickupModel, fit, model_db
from tools.dimatch.match import NotEnoughOverlap, compare, refresh_from
from tools.dimatch.measure import measure_audio
from tools.dimatch.synth import peak_filter, pickup_coefficients, pickup_filter, pluck

RATE = 48000
SOURCE = (3200.0, 2.2)
TARGET = (5500.0, 1.1)
PEAK = (700.0, 1.0, 3.0)


def take(midis, chain, seed0, decay=2.0, takes=8):
    """Several takes per note with the pick at a slightly different place each time, like real playing."""
    rng = np.random.default_rng(seed0)
    parts = []
    for i, m in enumerate(midis):
        for r in range(takes):
            x = pluck(m, RATE, 1.0, brightness=0.8, decay=decay, seed=seed0 + 97 * i + r,
                      position=float(rng.uniform(0.08, 0.22)))
            parts += [np.zeros(RATE // 5, np.float32), chain(x)]
    parts.append(np.zeros(RATE // 2, np.float32))
    return measure_audio(Audio(np.concatenate(parts), RATE))


def source_chain(x):
    return pickup_filter(x, RATE, *SOURCE)


def target_chain(x):
    return peak_filter(pickup_filter(x, RATE, *TARGET), RATE, *PEAK)


def expected_db(freqs):
    bs, as_ = pickup_coefficients(RATE, *SOURCE)
    bt, at = pickup_coefficients(RATE, *TARGET)
    A = 10 ** (PEAK[2] / 40); w = 2 * np.pi * PEAK[0] / RATE; alpha = np.sin(w) / (2 * PEAK[1])
    _, hs = freqz(bs, as_, worN=freqs, fs=RATE)
    _, ht = freqz(bt, at, worN=freqs, fs=RATE)
    _, hp = freqz([1 + alpha * A, -2 * np.cos(w), 1 - alpha * A], [1 + alpha / A, -2 * np.cos(w), 1 - alpha / A],
                  worN=freqs, fs=RATE)
    return 20 * np.log10(np.abs(ht * hp / hs))


def aligned_error(got, want, freqs):
    band = (freqs >= 100) & (freqs <= 8000)
    d = got[band] - want[band]
    return np.max(np.abs(d - np.median(d)))


def test_compare_recovers_the_difference_between_two_pickups():
    midis = list(range(40, 66, 2))
    curve = compare(take(midis, source_chain, 1), take(midis, target_chain, 5000))
    assert aligned_error(curve.db, expected_db(curve.freqs), curve.freqs) < 1.0


def test_fit_reproduces_the_curve_with_pickup_and_bands():
    midis = list(range(40, 66, 2))
    curve = compare(take(midis, source_chain, 1), take(midis, target_chain, 5000))
    profile = fit(curve, PickupModel(*SOURCE))
    model = model_db(profile, PickupModel(*SOURCE), curve.freqs)
    assert aligned_error(model, expected_db(curve.freqs), curve.freqs) < 1.0
    assert profile.rms_error_db < 1.0


def test_different_tunings_are_compared_on_shared_notes_only():
    source = take(list(range(33, 58)), source_chain, 11)      # lower tuning
    reference = take(list(range(40, 65)), target_chain, 7000)  # higher tuning
    curve = compare(source, reference)
    assert curve.shared_pitches == len(range(40, 58))
    assert aligned_error(curve.db, expected_db(curve.freqs), curve.freqs) < 1.5


def test_too_little_overlap_is_refused():
    with pytest.raises(NotEnoughOverlap):
        compare(take([40, 42, 44, 46, 48], source_chain, 1), take([40, 42, 44, 46, 48, 60, 62, 64], target_chain, 9))


def test_faster_treble_decay_asks_for_refresh():
    midis = [40, 45, 50]
    old = take(midis, source_chain, 3, decay=0.8)
    new = take(midis, source_chain, 3, decay=2.0)
    assert refresh_from(old, new) > 0.3
    assert refresh_from(new, new) < 0.05

"""Measurements used by the capture comparison (tools/rigmatch/compare.py)."""
import numpy as np
import pytest

from tools.rigmatch import compare

FS = 48000


def sine(freq, db, seconds=3.0, fs=FS):
    t = np.arange(int(seconds * fs)) / fs
    return 10 ** (db / 20) * np.sin(2 * np.pi * freq * t)


def test_loudness_of_a_full_scale_1k_sine_matches_bs1770():
    # BS.1770: a 0 dBFS 997 Hz sine in one channel reads -3.01 LUFS.
    x = sine(997, 0.0)
    assert compare.integrated_loudness(np.stack([x, np.zeros_like(x)], axis=1), FS) == pytest.approx(-3.01, abs=0.05)


def test_loudness_follows_gain():
    x = sine(1000, -20.0)[:, None]
    assert compare.integrated_loudness(x * 0.5, FS) - compare.integrated_loudness(x, FS) == pytest.approx(-6.02, abs=0.02)


def test_true_peak_sees_intersample_overs():
    # fs/4 sine at 45 degrees: samples peak at -3 dB, the waveform at 0 dB.
    n = np.arange(4800)
    x = np.sin(np.pi / 2 * n + np.pi / 4)[:, None]
    assert np.max(np.abs(x)) == pytest.approx(0.7071, abs=1e-3)
    assert compare.true_peak_db(x) == pytest.approx(0.0, abs=0.5)


def test_onsets_and_stops_find_separate_notes():
    rng = np.random.default_rng(1)
    x = np.zeros(4 * FS)
    starts = [0.5, 1.5, 2.5]
    for s in starts:
        a = int(s * FS)
        x[a:a + int(0.3 * FS)] = 0.3 * rng.standard_normal(int(0.3 * FS))
    on = compare.onsets(x, FS) / FS
    st = compare.stops(x, FS) / FS
    assert len(on) == 3 and np.allclose(on, starts, atol=0.02)
    assert len(st) == 3 and np.allclose(st, [s + 0.3 for s in starts], atol=0.05)


def test_reference_settings_switch_off_everything_but_amp_and_cab_a():
    ref = compare.REFERENCE
    assert ref["fx1_on"] == ref["fx2_on"] == ref["eq_on"] == ref["fx3_on"] == 0
    assert ref["amp_on"] == ref["cab_on"] == ref["cab_a_on"] == 1 and ref["cab_b_on"] == 0
    assert ref["cab_mix"] == 100 and ref["cab_room"] == 0 and ref["cab_micedge"] == 30


def test_low_end_depth_is_larger_when_notes_stop_sooner():
    # 80 Hz chugs every 125 ms: a short release leaves a deeper dip before the next chug.
    def chugs(release_s):
        t = np.arange(int(3 * FS)) / FS
        env = np.zeros_like(t)
        for start in np.arange(0.1, 2.9, 0.125):
            k = t >= start
            env[k] = np.where(t[k] - start < 0.06, 1.0, np.exp(-(t[k] - start - 0.06) / release_s))
        y = env * np.sin(2 * np.pi * 80 * t)
        return y

    di = chugs(0.005)
    tight = compare.measures(di, chugs(0.005), FS)["lf_depth_db"]
    loose = compare.measures(di, chugs(0.05), FS)["lf_depth_db"]
    assert tight > loose + 6

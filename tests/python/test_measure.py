import numpy as np
from scipy.signal import freqz

from tools.dimatch.audio import Audio
from tools.dimatch.measure import decay_rates, harmonics, noise_floor
from tools.dimatch.notes import find_notes
from tools.dimatch.synth import peak_filter, pickup_coefficients, pickup_filter, pluck

RATE = 48000


def one_note(x):
    audio = Audio(np.concatenate([np.zeros(RATE // 4, np.float32), x, np.zeros(RATE // 4, np.float32)]), RATE)
    notes = find_notes(audio)
    assert len(notes) == 1
    return audio, notes[0]


def test_harmonic_levels_follow_a_known_filter():
    dry = pluck(45, RATE, 1.5, brightness=0.9, decay=3.0, seed=7)
    wet = peak_filter(pickup_filter(dry, RATE, 3500, 2.0), RATE, 800, 1.0, 6.0)
    a, na = one_note(dry)
    b, nb = one_note(wet)
    ha = harmonics(a, na)
    hb = harmonics(b, nb)
    k = min(len(ha.freqs), len(hb.freqs))
    freqs = ha.freqs[:k]
    use = (freqs < 8000) & (ha.levels_db[:k] > -60)
    measured = hb.levels_db[:k][use] - ha.levels_db[:k][use]
    b1, a1 = pickup_coefficients(RATE, 3500, 2.0)
    _, h1 = freqz(b1, a1, worN=freqs[use], fs=RATE)
    A = 10 ** (6 / 40); w = 2 * np.pi * 800 / RATE; alpha = np.sin(w) / 2
    _, h2 = freqz([1 + alpha * A, -2 * np.cos(w), 1 - alpha * A], [1 + alpha / A, -2 * np.cos(w), 1 - alpha / A],
                  worN=freqs[use], fs=RATE)
    expected = 20 * np.log10(np.abs(h1 * h2))
    error = (measured - expected) - np.median(measured - expected)   # levels are relative per note
    assert np.max(np.abs(error)) < 1.0


def test_decay_rate_tracks_string_damping():
    slow, ns = one_note(pluck(40, RATE, 3.0, brightness=0.7, decay=2.0, seed=1))
    fast, nf = one_note(pluck(40, RATE, 3.0, brightness=0.7, decay=1.0, seed=1))
    d_slow = decay_rates(slow, ns)[250]
    d_fast = decay_rates(fast, nf)[250]
    assert d_slow < 0 and d_fast < 0
    assert abs(d_slow - (-30.0)) < 0.2 * 30
    assert 1.7 < d_fast / d_slow < 2.3


def test_lossy_audio_limits_the_analysed_range():
    x = pluck(64, RATE, 1.0, brightness=1.0, decay=2.0, seed=4)
    audio, note = one_note(x)
    audio.lossy = True
    h = harmonics(audio, note)
    assert len(h.freqs) > 5
    assert h.freqs.max() < 15000


def test_noise_floor_is_found_in_the_quietest_part():
    rng = np.random.default_rng(2)
    noise = (rng.standard_normal(RATE * 3) * 10 ** (-80 / 20)).astype(np.float32)
    x = np.concatenate([noise, pluck(45, RATE, 1.0, seed=3) + noise[:RATE]])
    floor = noise_floor(Audio(x.astype(np.float32), RATE))
    assert np.all(floor.levels_db < -60)


def test_folder_skips_empty_hidden_and_broken_files(tmp_path):
    import soundfile as sf
    from tools.dimatch.measure import measure_folder
    sf.write(tmp_path / "good.wav", np.concatenate([np.zeros(RATE // 4, np.float32), pluck(45, RATE, 1.0, seed=2)]), RATE)
    sf.write(tmp_path / "empty.wav", np.zeros(0, np.float32), RATE)
    (tmp_path / "._good.wav").write_bytes(b"\x00\x05\x16\x07 mac metadata")
    (tmp_path / "broken.wav").write_bytes(b"RIFF....not really")
    warnings = []
    m = measure_folder(tmp_path, warn=warnings.append)
    assert len(m.notes) == 1
    assert any("broken.wav" in w for w in warnings)
    assert not any("._good" in w for w in warnings)

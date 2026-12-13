import numpy as np

from tools.dimatch.audio import Audio
from tools.dimatch.notes import find_notes
from tools.dimatch.synth import pluck

RATE = 48000


def sequence(midis, gap_s=0.4, note_s=1.2):
    parts, onsets = [], []
    pos = 0
    for m in midis:
        silence = np.zeros(int(gap_s * RATE), np.float32)
        tone = pluck(m, RATE, note_s, brightness=0.6, decay=1.5, seed=m)
        parts += [silence, tone]
        onsets.append(pos + len(silence))
        pos += len(silence) + len(tone)
    parts.append(np.zeros(int(gap_s * RATE), np.float32))
    return Audio(np.concatenate(parts), RATE), onsets


def test_finds_every_pluck_with_its_pitch_and_onset():
    midis = [33, 40, 45, 52, 59, 64]
    audio, onsets = sequence(midis)
    notes = find_notes(audio)
    assert len(notes) == len(midis)
    for note, midi, onset in zip(notes, midis, onsets):
        assert abs(note.midi - midi) < 0.3
        assert abs(note.start - onset) < 0.010 * RATE


def test_silence_has_no_notes():
    assert find_notes(Audio(np.zeros(RATE * 2, np.float32), RATE)) == []


def test_low_noise_is_not_a_note():
    rng = np.random.default_rng(3)
    noise = (rng.standard_normal(RATE * 2) * 10 ** (-70 / 20)).astype(np.float32)
    assert find_notes(Audio(noise, RATE)) == []

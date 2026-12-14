import numpy as np
import pytest
import soundfile as sf

from tools.rigmatch.touch import excerpt


def test_excerpt_from_start_preserves_first_frame_and_channel(tmp_path):
    p = tmp_path / "source.wav"
    x = np.zeros((48000 * 7, 2))
    x[:, 0] = 0.75
    x[0, 1] = 0.5
    x[48000, 1] = -0.5
    sf.write(p, x, 48000, subtype="FLOAT")
    a = excerpt(p, 0, 2)
    assert a.size == 312000
    assert np.all(a[:24000] == 0)
    assert np.array_equal(a[24000:], x[:288000, 1])
    assert np.array_equal(excerpt(p, 1, 2), x[24000:, 1])
    for start, channel in [(1.1, 1), (-0.1, 1), (0, 3)]:
        with pytest.raises(ValueError):
            excerpt(p, start, channel)


def test_refuse_silent_or_nonfinite_di(tmp_path):
    p = tmp_path / "silent.wav"
    for value in (0, np.nan):
        sf.write(p, np.full(288000, value, dtype=float), 48000, subtype="FLOAT")
        with pytest.raises(ValueError):
            excerpt(p, 0, 1)

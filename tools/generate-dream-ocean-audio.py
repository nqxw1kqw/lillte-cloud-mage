"""Soạn nhạc Dream Core và tổng hợp âm biển sâu, tiếng cá mập bằng NumPy."""

from pathlib import Path
import wave

import numpy as np


ROOT = Path(__file__).resolve().parents[1] / "assets/sounds"
RATE = 32000
TAU = 2 * np.pi


def timeline(seconds):
    return np.arange(round(seconds * RATE)) / RATE


def hz(note):
    return 440 * 2 ** ((note - 69) / 12)


def add_note(mix, start, voice, pan):
    offset = round(start * RATE) % len(mix)
    stereo = voice[:, None] * np.sqrt([(1 - pan) / 2, (1 + pan) / 2])
    split = min(len(voice), len(mix) - offset)
    mix[offset:offset + split] += stereo[:split]
    mix[:len(voice) - split] += stereo[split:]


def dream_music():
    beat = .8
    phrase = 8 * beat
    chords = [(50, 57, 61, 64), (47, 54, 57, 62), (43, 54, 57, 59), (45, 52, 59, 62),
              (50, 57, 61, 66), (42, 52, 57, 61), (43, 50, 59, 66), (45, 52, 59, 61)]
    melody = [(69, 73, 76, 74), (73, 69, 66), (71, 74, 78, 76), (71, 69, 64),
              (69, 73, 78, 81), (76, 73, 69), (71, 78, 74, 69), (71, 64, 73)]
    mix = np.zeros((round(len(chords) * phrase * RATE), 2))
    for index, chord in enumerate(chords):
        start = index * phrase
        # Các hợp âm chồng đuôi qua cả ranh giới cuối vòng để không ngắt nhạc.
        t = timeline(phrase + 1.6)
        sustain = (1 - np.exp(-t / .75)) * np.clip((phrase + 1.6 - t) / 2, 0, 1) ** 2
        for n, note in enumerate(chord):
            phase = TAU * hz(note) * t
            drift = .16 * np.sin(TAU * .31 * t + n)
            voice = np.sin(phase + drift) + .34 * np.sin(phase * 1.003 - drift)
            voice += .19 * np.sin(2 * phase + drift)
            add_note(mix, start, .095 * sustain * voice, (-.46, .32, -.16, .54)[n])
        bass = np.sin(TAU * hz(chord[0] - 12) * t)
        add_note(mix, start, .12 * sustain * bass, 0)
        for hit, note in enumerate(melody[index]):
            t = timeline(3.4)
            phase = TAU * hz(note) * t
            key = np.sin(phase + .85 * np.exp(-3.2 * t) * np.sin(phase * 2.01))
            key += .21 * np.exp(-2.5 * t) * np.sin(phase * 3)
            key *= (1 - np.exp(-t / .012)) * np.exp(-t / .83) * np.minimum(1, (3.4 - t) / .2)
            onset = start + (0.5, 2.25, 4.5, 6.0)[hit] * beat
            add_note(mix, onset, .34 * key, -.16 + .13 * hit)
    dry = mix.copy()
    for delay, gain in ((.30, .14), (.60, .10), (.91, .06), (1.51, .035)):
        mix += gain * np.roll(dry[:, ::-1], round(delay * RATE), axis=0)
    return mix


def ocean_noise(t, seed, center, width):
    rng = np.random.default_rng(seed)
    frequencies = np.fft.rfftfreq(len(t), 1 / RATE)
    band = np.exp(-.5 * ((frequencies - center) / width) ** 2) * np.minimum(1, frequencies / 32) ** 2
    spectrum = np.fft.rfft(rng.normal(size=len(t))) * band
    signal = np.fft.irfft(spectrum, len(t))
    return signal / np.std(signal)


def deep_sea():
    t = timeline(18)
    pressure = ocean_noise(t, 139, 92, 57)
    channels = []
    for c in range(2):
        swell = .64 + .23 * np.cos(TAU * t / 18 + c * .48)
        current = ocean_noise(t, 142 + c, 290, 125)
        overtone = np.sin(TAU * 84 * t + .6 * np.sin(TAU * t / 9))
        channels.append(swell * (.43 * pressure + .22 * current + .13 * overtone))
    return np.column_stack(channels)


def shark_growls():
    # Ba tiếng riêng có khoảng thở dài. Game định vị nguồn mono theo cá mập.
    output = np.zeros(round(24 * RATE))
    for start, length, root, seed in ((1.6, 3.3, 64, 6), (12.8, 2.7, 76, 7), (16.6, 1.45, 57, 8)):
        t = timeline(length)
        u = t / length
        f0 = root * (1.18 - .41 * u + .06 * np.sin(3 * np.pi * u))
        phase = TAU * np.cumsum(f0) / RATE
        throat = np.zeros_like(t)
        for harmonic in range(1, 14):
            partial = harmonic * f0
            formant = np.exp(-((partial - (290 - 75 * u)) / 90) ** 2)
            formant += .55 * np.exp(-((partial - (630 - 90 * u)) / 145) ** 2)
            throat += (.30 + formant) / harmonic ** .65 * np.sin(harmonic * phase)
        rasp = ocean_noise(t, seed, 440, 230)
        breath = .73 + .27 * np.sin(TAU * 19 * t + 1.2 * np.sin(TAU * 3 * t))
        voice = (throat * breath + .19 * rasp) * np.sin(np.pi * u) ** 1.4
        offset = round(start * RATE)
        for echo, gain in ((0, 1), (.16, .23), (.38, .12)):
            first = offset + round(echo * RATE)
            output[first:first + len(t)] += gain * voice
    return output[:, None]


def write_wav(path, samples, peak):
    samples = samples * (peak / np.max(np.abs(samples)))
    pcm = np.rint(samples * 32767).astype("<i2")
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), "wb") as stream:
        stream.setparams((pcm.shape[1], 2, RATE, 0, "NONE", "not compressed"))
        stream.writeframes(pcm.tobytes())


if __name__ == "__main__":
    write_wav(ROOT / "dreamcore/cloud-memory.wav", dream_music(), .79)
    write_wav(ROOT / "ocean/deep-current.wav", deep_sea(), .56)
    write_wav(ROOT / "ocean/shark-growl.wav", shark_growls(), .77)

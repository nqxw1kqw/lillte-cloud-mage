"""Tạo hai vòng âm nước bằng thư viện chuẩn Python, không cần dịch vụ hoặc khóa API."""

import array
import hashlib
import json
import math
from pathlib import Path
import random
import sys
import wave

RATE = 44100
ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "assets/sounds/ocean"


def underwater_bed():
    rng = random.Random(73129)
    count, overlap = 16 * RATE, RATE
    channels = []
    for channel in range(2):
        signal = array.array("f")
        slow = fast = 0.0
        for i in range(count + overlap):
            t = i / RATE
            noise = rng.uniform(-1, 1)
            slow += 0.009 * (noise - slow)
            fast += 0.065 * (noise - fast)
            swell = 0.8 + 0.16 * math.sin(math.tau * t / 8 + channel * 0.7)
            rumble = 0.018 * math.sin(math.tau * 43 * t + channel * 0.3)
            rumble += 0.009 * math.sin(math.tau * 67 * t + 0.4 * math.sin(math.tau * t / 16))
            signal.append(swell * (slow * 2.6 + (fast - slow) * 0.18) + rumble)
        # Đầu vòng nối với phần tiếp diễn của cuối vòng trước khi trở lại tín hiệu gốc.
        for i in range(overlap):
            blend = i / (overlap - 1)
            blend = blend * blend * (3 - 2 * blend)
            signal[i] = signal[count + i] * (1 - blend) + signal[i] * blend
        channels.append(signal[:count])
    return channels


def bubble_stream():
    rng = random.Random(95213)
    count = 13 * RATE
    channels = [array.array("f", [0.0]) * count for _ in range(2)]
    for _ in range(54):
        start = rng.randrange(count)
        duration = rng.uniform(0.10, 0.32)
        frequency = rng.uniform(380, 1450)
        amplitude = rng.uniform(0.07, 0.23)
        pan = rng.uniform(-0.75, 0.75)
        phase = 0.0
        for i in range(int(duration * RATE)):
            t = i / RATE
            phase += math.tau * frequency * math.exp(-t * 4.5) / RATE
            envelope = (1 - math.exp(-t * 190)) * math.exp(-t * 24)
            envelope *= (1 - t / duration) ** 2
            value = amplitude * envelope * (math.sin(phase) + 0.12 * math.sin(phase * 2))
            for channel in range(2):
                gain = math.sqrt((1 + (pan if channel else -pan)) * 0.5)
                channels[channel][(start + i) % count] += value * gain
                channels[channel][(start + i + int(RATE * 0.073)) % count] += value * gain * 0.18
                channels[channel][(start + i + int(RATE * 0.137)) % count] += value * gain * 0.08
    return channels


def write_loop(name, channels, peak):
    # Làm trơn vài mili giây quanh mối nối, tránh một bước nhảy PCM khi lặp.
    window = RATE // 200
    for channel in channels:
        first, last = channel[0], channel[-1]
        midpoint = (first + last) * 0.5
        for i in range(window):
            weight = 0.5 + 0.5 * math.cos(math.pi * i / (window - 1))
            channel[i] += (midpoint - first) * weight
            channel[-1 - i] += (midpoint - last) * weight
    maximum = max(abs(value) for channel in channels for value in channel)
    scale = peak / maximum
    samples = array.array("h")
    energy, delta, seam = 0.0, 0, 0
    previous = [round(channel[-1] * scale * 32767) for channel in channels]
    for i in range(len(channels[0])):
        for c, channel in enumerate(channels):
            value = round(channel[i] * scale * 32767)
            samples.append(value)
            energy += (value / 32767) ** 2
            delta = max(delta, abs(value - previous[c]))
            if i == 0:
                seam = max(seam, abs(value - previous[c]))
            previous[c] = value
    if sys.byteorder != "little":
        samples.byteswap()
    path = OUTPUT / name
    with wave.open(str(path), "wb") as wav:
        wav.setparams((2, 2, RATE, 0, "NONE", "not compressed"))
        wav.writeframes(samples.tobytes())
    rms = math.sqrt(energy / len(samples))
    assert maximum > 0 and peak < 1 and seam < 0.01 * 32767
    return {
        "file": name, "seconds": len(channels[0]) / RATE,
        "sample_rate": RATE, "channels": 2, "bits": 16,
        "peak_dbfs": round(20 * math.log10(peak), 2),
        "rms_dbfs": round(20 * math.log10(rms), 2),
        "loop_seam_step": seam, "max_sample_step": delta,
        "bytes": path.stat().st_size,
        "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
    }


if __name__ == "__main__":
    OUTPUT.mkdir(parents=True, exist_ok=True)
    manifest = {
        "generator": "tools/generate-ocean-audio.py",
        "source": "Procedural synthesis; Python standard library only",
        "external_recordings": False, "api_calls": 0,
        "files": [
            write_loop("underwater-bed.wav", underwater_bed(), 0.50),
            write_loop("bubble-stream.wav", bubble_stream(), 0.36),
        ],
    }
    (OUTPUT / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(manifest, indent=2))

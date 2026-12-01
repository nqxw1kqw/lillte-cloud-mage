"""Tổng hợp gió, tiếng ngân và cánh bướm bằng Python chuẩn, không dùng API."""

import array
import importlib.util
import json
import math
from pathlib import Path
import random

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("ocean_generator", Path(__file__).with_name("generate-ocean-audio.py"))
writer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(writer)
RATE = writer.RATE
writer.OUTPUT = ROOT / "assets/sounds/butterfly"


def meadow_wind():
    rng = random.Random(29105)
    count, overlap = RATE * 18, RATE
    channels = []
    for c in range(2):
        signal = array.array("f")
        low = mid = 0.0
        for i in range(count + overlap):
            t = i / RATE
            noise = rng.uniform(-1, 1)
            low += .0018 * (noise - low)
            mid += .035 * (noise - mid)
            swell = .66 + .17 * math.sin(math.tau * t / 9 + c * .4) + .08 * math.sin(math.tau * t / 6)
            signal.append(swell * (mid - low))
        for i in range(overlap):
            blend = i / (overlap - 1)
            blend = blend * blend * (3 - 2 * blend)
            signal[i] = signal[count + i] * (1 - blend) + signal[i] * blend
        channels.append(signal[:count])
    return channels


def fairy_chimes():
    rng = random.Random(78331)
    count = RATE * 24
    channels = [array.array("f", [0]) * count for _ in range(2)]
    # Thang ngũ cung, tiếng ngân thưa để không lấn át không gian yên tĩnh.
    notes = [659.255, 783.991, 880.0, 1046.502, 1174.659, 1318.510]
    for event in range(12):
        start = int((event * 2 + rng.uniform(.15, .9)) * RATE)
        frequency = rng.choice(notes)
        pan, amplitude = rng.uniform(-.7, .7), rng.uniform(.14, .24)
        duration = 2.4
        for i in range(int(duration * RATE)):
            t = i / RATE
            envelope = (1 - math.exp(-t * 35)) * math.exp(-t * 2.7) * (1 - t / duration) ** 2
            value = amplitude * envelope * (math.sin(math.tau * frequency * t) + .18 * math.sin(math.tau * frequency * 2 * t))
            for c in range(2):
                gain = math.sqrt((1 + (pan if c else -pan)) * .5)
                for delay, echo in [(0, 1), (.173, .18), (.337, .08)]:
                    channels[c][(start + i + int(delay * RATE)) % count] += value * gain * echo
    # Tiếng cánh rất nhẹ, ngắn và rải rác; tránh âm vo ve liên tục.
    for _ in range(20):
        start = rng.randrange(count)
        pan = rng.uniform(-.85, .85)
        filtered = 0.0
        duration = .32
        for i in range(int(duration * RATE)):
            t = i / RATE
            filtered += .07 * (rng.uniform(-1, 1) - filtered)
            envelope = math.sin(math.pi * t / duration) ** 2
            pulse = (.5 + .5 * math.sin(math.tau * 21 * t)) ** 3
            for c in range(2):
                channels[c][(start + i) % count] += .045 * filtered * envelope * pulse * math.sqrt((1 + (pan if c else -pan)) * .5)
    return channels


if __name__ == "__main__":
    writer.OUTPUT.mkdir(parents=True, exist_ok=True)
    manifest = {
        "generator": "tools/generate-butterfly-audio.py",
        "source": "Procedural synthesis; Python standard library only",
        "external_recordings": False, "api_calls": 0,
        "files": [writer.write_loop("meadow-wind.wav", meadow_wind(), .24),
                  writer.write_loop("fairy-chimes.wav", fairy_chimes(), .34)],
    }
    # Giữ manifest đang dùng của bản ElevenLabs khi tạo lại lớp dự phòng.
    (writer.OUTPUT / "procedural-manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(manifest, indent=2))

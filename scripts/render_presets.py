#!/usr/bin/env python3
import math
import os
import struct
import subprocess
import sys
import wave
from dataclasses import dataclass
from pathlib import Path


@dataclass
class Preset:
    slug: str
    title: str
    drive_db: float
    distortion_mix: float
    filter_cutoff: float
    filter_mode: str
    filter_res: float
    chorus_mix: float
    chorus_rate: float
    chorus_depth_ms: float
    delay_ms: float
    delay_feedback: float
    delay_mix: float
    reverb_mix: float
    reverb_size: float
    threshold_db: float
    ratio: float
    width: float
    dry_wet: float
    output_gain_db: float


PRESETS = [
    Preset(
        "01_init_motion",
        "01 INIT - MOTION",
        drive_db=9.0,
        distortion_mix=0.62,
        filter_cutoff=4200.0,
        filter_mode="lowpass",
        filter_res=1.2,
        chorus_mix=0.35,
        chorus_rate=0.70,
        chorus_depth_ms=8.0,
        delay_ms=320.0,
        delay_feedback=0.32,
        delay_mix=0.24,
        reverb_mix=0.22,
        reverb_size=0.52,
        threshold_db=-18.0,
        ratio=4.0,
        width=1.00,
        dry_wet=0.82,
        output_gain_db=-1.0,
    ),
    Preset(
        "02_vocal_space",
        "02 VOCAL SPACE",
        drive_db=4.5,
        distortion_mix=0.28,
        filter_cutoff=6800.0,
        filter_mode="highpass",
        filter_res=0.85,
        chorus_mix=0.18,
        chorus_rate=0.38,
        chorus_depth_ms=5.0,
        delay_ms=185.0,
        delay_feedback=0.22,
        delay_mix=0.16,
        reverb_mix=0.34,
        reverb_size=0.68,
        threshold_db=-22.0,
        ratio=3.2,
        width=1.28,
        dry_wet=0.72,
        output_gain_db=-1.5,
    ),
    Preset(
        "03_bass_width",
        "03 BASS WIDTH",
        drive_db=12.0,
        distortion_mix=0.58,
        filter_cutoff=5200.0,
        filter_mode="lowpass",
        filter_res=1.45,
        chorus_mix=0.36,
        chorus_rate=0.72,
        chorus_depth_ms=11.0,
        delay_ms=92.0,
        delay_feedback=0.18,
        delay_mix=0.10,
        reverb_mix=0.12,
        reverb_size=0.34,
        threshold_db=-16.0,
        ratio=5.5,
        width=1.65,
        dry_wet=0.88,
        output_gain_db=-2.0,
    ),
]


def run(cmd):
    subprocess.run(cmd, check=True)


def decode_to_wav(source: Path, decoded: Path):
    decoded.parent.mkdir(parents=True, exist_ok=True)
    run(["afconvert", str(source), "-f", "WAVE", "-d", "LEI16", str(decoded)])


def read_wav(path: Path):
    with wave.open(str(path), "rb") as wf:
        channels = wf.getnchannels()
        rate = wf.getframerate()
        frames = wf.getnframes()
        width = wf.getsampwidth()
        if channels != 2 or width != 2:
            raise RuntimeError(f"Expected 16-bit stereo WAV, got {channels} channels, {width} bytes")
        raw = wf.readframes(frames)

    values = struct.unpack("<" + "h" * (len(raw) // 2), raw)
    left = [values[i] / 32768.0 for i in range(0, len(values), 2)]
    right = [values[i] / 32768.0 for i in range(1, len(values), 2)]
    return rate, left, right


def write_wav(path: Path, rate: int, left, right):
    peak = max(max(abs(x) for x in left), max(abs(x) for x in right), 1e-9)
    scale = 0.98 / peak if peak > 0.98 else 1.0
    frames = bytearray()
    for l, r in zip(left, right):
        li = max(-32768, min(32767, int(l * scale * 32767.0)))
        ri = max(-32768, min(32767, int(r * scale * 32767.0)))
        frames.extend(struct.pack("<hh", li, ri))

    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(rate)
        wf.writeframes(frames)


def db_to_gain(db):
    return 10.0 ** (db / 20.0)


def one_pole_filter(samples, rate, cutoff, mode):
    cutoff = max(20.0, min(rate * 0.45, cutoff))
    alpha = 1.0 - math.exp(-2.0 * math.pi * cutoff / rate)
    low = 0.0
    out = []
    for x in samples:
        low += alpha * (x - low)
        out.append(x - low if mode == "highpass" else low)
    return out


def distortion(samples, preset):
    drive = db_to_gain(preset.drive_db)
    return [x + (math.tanh(x * drive) - x) * preset.distortion_mix for x in samples]


def chorus(samples, rate, preset, phase_offset=0.0):
    max_delay = int(rate * 0.04)
    buf = [0.0] * (max_delay + 4)
    pos = 0
    out = []
    base_ms = 12.0
    depth = preset.chorus_depth_ms
    for i, x in enumerate(samples):
        lfo = 0.5 + 0.5 * math.sin(2.0 * math.pi * preset.chorus_rate * i / rate + phase_offset)
        delay = (base_ms + depth * lfo) * rate / 1000.0
        read = (pos - delay) % len(buf)
        i0 = int(read)
        frac = read - i0
        delayed = buf[i0] * (1.0 - frac) + buf[(i0 + 1) % len(buf)] * frac
        buf[pos] = x
        pos = (pos + 1) % len(buf)
        out.append(x + (delayed - x) * preset.chorus_mix)
    return out


def delay(samples, rate, preset):
    delay_samples = max(1, int(rate * preset.delay_ms / 1000.0))
    buf = [0.0] * (delay_samples + 1)
    pos = 0
    out = []
    for x in samples:
        delayed = buf[pos]
        buf[pos] = x + delayed * preset.delay_feedback
        pos = (pos + 1) % len(buf)
        out.append(x + (delayed - x) * preset.delay_mix)
    return out


def reverb(samples, rate, preset):
    taps_ms = [37, 59, 83, 127, 181]
    taps = [max(1, int(rate * ms * (0.65 + preset.reverb_size) / 1000.0)) for ms in taps_ms]
    buffers = [[0.0] * (tap + 1) for tap in taps]
    positions = [0] * len(taps)
    gains = [0.48, 0.38, 0.31, 0.23, 0.17]
    out = []
    for x in samples:
        wet = 0.0
        for n, buf in enumerate(buffers):
            p = positions[n]
            delayed = buf[p]
            wet += delayed * gains[n]
            buf[p] = x + delayed * (0.22 + preset.reverb_size * 0.28)
            positions[n] = (p + 1) % len(buf)
        out.append(x + (wet - x) * preset.reverb_mix)
    return out


def compressor(samples, rate, preset):
    threshold = db_to_gain(preset.threshold_db)
    attack = math.exp(-1.0 / (rate * 0.006))
    release = math.exp(-1.0 / (rate * 0.120))
    env = 0.0
    out = []
    for x in samples:
        level = abs(x)
        coeff = attack if level > env else release
        env = coeff * env + (1.0 - coeff) * level
        gain = 1.0
        if env > threshold:
            over = env / threshold
            gain = over ** ((1.0 / preset.ratio) - 1.0)
        out.append(x * gain)
    return out


def width(left, right, amount):
    out_l, out_r = [], []
    for l, r in zip(left, right):
        mid = 0.5 * (l + r)
        side = 0.5 * (l - r) * amount
        out_l.append(mid + side)
        out_r.append(mid - side)
    return out_l, out_r


def process(rate, left, right, preset):
    dry_l = list(left)
    dry_r = list(right)

    l = distortion(left, preset)
    r = distortion(right, preset)

    l = one_pole_filter(l, rate, preset.filter_cutoff, preset.filter_mode)
    r = one_pole_filter(r, rate, preset.filter_cutoff, preset.filter_mode)

    l = chorus(l, rate, preset, 0.0)
    r = chorus(r, rate, preset, math.pi * 0.5)

    l = delay(l, rate, preset)
    r = delay(r, rate, preset)

    l = reverb(l, rate, preset)
    r = reverb(r, rate, preset)

    l = compressor(l, rate, preset)
    r = compressor(r, rate, preset)
    l, r = width(l, r, preset.width)

    out_gain = db_to_gain(preset.output_gain_db)
    wet = preset.dry_wet
    l = [(d + (w - d) * wet) * out_gain for d, w in zip(dry_l, l)]
    r = [(d + (w - d) * wet) * out_gain for d, w in zip(dry_r, r)]
    return l, r


def stats(left, right):
    peak = max(max(abs(x) for x in left), max(abs(x) for x in right), 1e-9)
    rms = math.sqrt(sum((l * l + r * r) * 0.5 for l, r in zip(left, right)) / len(left))
    return peak, rms


def main():
    if len(sys.argv) != 3:
        raise SystemExit("usage: render_presets.py input.mp3 output_dir")

    source = Path(sys.argv[1]).expanduser().resolve()
    out_dir = Path(sys.argv[2]).expanduser().resolve()
    out_dir.mkdir(parents=True, exist_ok=True)
    decoded = out_dir / "zvuk-litvina_decoded_source.wav"

    decode_to_wav(source, decoded)
    rate, left, right = read_wav(decoded)
    source_peak, source_rms = stats(left, right)
    print(f"source rate={rate} frames={len(left)} peak={source_peak:.4f} rms={source_rms:.4f}")

    for preset in PRESETS:
        out_l, out_r = process(rate, list(left), list(right), preset)
        peak, rms = stats(out_l, out_r)
        wav_path = out_dir / f"zvuk-litvina_{preset.slug}.wav"
        write_wav(wav_path, rate, out_l, out_r)
        print(f"{preset.title}: {wav_path} peak={peak:.4f} rms={rms:.4f}")


if __name__ == "__main__":
    main()

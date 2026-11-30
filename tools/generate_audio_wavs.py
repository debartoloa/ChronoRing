import math
import os
import struct
import wave

SAMPLE_RATE = 8000
OUT_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "data", "audio")


def write_wav(filename, samples):
    os.makedirs(OUT_DIR, exist_ok=True)
    path = os.path.join(OUT_DIR, filename)
    with wave.open(path, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        frames = bytearray()
        for s in samples:
            clamped = max(-32767, min(32767, int(s * 32767.0)))
            frames.extend(struct.pack("<h", clamped))
        wf.writeframes(bytes(frames))
    print(f"Generated {path} ({os.path.getsize(path)} bytes, {len(samples) / SAMPLE_RATE:.2f}s)")


def gen_bell_ring(duration_s, amp=0.75):
    n = int(SAMPLE_RATE * duration_s)
    out = []
    for i in range(n):
        t = i / SAMPLE_RATE
        # Hammer strike modulation at 22 Hz + metallic harmonics
        env = 0.55 + 0.45 * abs(math.sin(2.0 * math.pi * 11.0 * t))
        fade = min(1.0, t / 0.02) * min(1.0, (duration_s - t) / 0.05)
        sig = (
            0.55 * math.sin(2.0 * math.pi * 880.0 * t)
            + 0.30 * math.sin(2.0 * math.pi * 1760.0 * t)
            + 0.15 * math.sin(2.0 * math.pi * 2640.0 * t)
        )
        out.append(amp * env * fade * sig)
    return out


def gen_silence(duration_s):
    return [0.0] * int(SAMPLE_RATE * duration_s)


def gen_siren(duration_s=2.0, amp=0.75):
    n = int(SAMPLE_RATE * duration_s)
    out = []
    for i in range(n):
        t = i / SAMPLE_RATE
        freq = 660.0 if int(t / 0.5) % 2 == 0 else 880.0
        fade = min(1.0, t / 0.02) * min(1.0, (duration_s - t) / 0.02)
        sig = 0.8 * math.sin(2.0 * math.pi * freq * t) + 0.2 * math.sin(2.0 * math.pi * freq * 2.0 * t)
        out.append(amp * fade * sig)
    return out


def gen_voice_evacuate_placeholder(amp=0.75):
    # Attention chime (3-note gong) + cadence tones representing emergency announcement placeholder
    samples = []
    for freq, dur in [(523.25, 0.25), (659.25, 0.25), (783.99, 0.40)]:
        n = int(SAMPLE_RATE * dur)
        for i in range(n):
            t = i / SAMPLE_RATE
            env = math.exp(-3.5 * t) * min(1.0, t / 0.01)
            samples.append(amp * env * math.sin(2.0 * math.pi * freq * t))
    samples.extend(gen_silence(0.20))
    # Alert cadence (replace via Web UI with real recorded Italian TTS WAV)
    for freq, dur in [(440.0, 0.30), (0.0, 0.10), (587.33, 0.35), (0.0, 0.10), (440.0, 0.35)]:
        if freq == 0.0:
            samples.extend(gen_silence(dur))
        else:
            n = int(SAMPLE_RATE * dur)
            for i in range(n):
                t = i / SAMPLE_RATE
                fade = min(1.0, t / 0.015) * min(1.0, (dur - t) / 0.03)
                samples.append(0.6 * amp * fade * math.sin(2.0 * math.pi * freq * t))
    samples.extend(gen_silence(0.30))
    return samples


def main():
    write_wav("bell_standard.wav", gen_bell_ring(2.0))

    three_rings = []
    for idx in range(3):
        three_rings.extend(gen_bell_ring(0.65))
        if idx < 2:
            three_rings.extend(gen_silence(0.35))
    write_wav("bell_3_rings.wav", three_rings)

    write_wav("siren_emergency.wav", gen_siren(2.0))
    write_wav("voice_evacuate.wav", gen_voice_evacuate_placeholder())


if __name__ == "__main__":
    main()

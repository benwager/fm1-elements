# SPDX-License-Identifier: GPL-3.0-only
"""Generate original Elements oscillators and percussion. Run with Python + NumPy.
Each table shares phase across scan positions and loses high partials with pitch.
The percussion is synthesized here, so the FM-1 only has to play one-shots.
"""

from pathlib import Path
import numpy as np

rng = np.random.default_rng(72881)
rate = 44100
tau = np.pi * 2


def wave(family, pos, cap):
  k = np.arange(1, cap + 1)

  def peak(center, width):
    return np.exp(-0.5 * ((k - center) / width) ** 2)

  # Partials stay phase-coherent across frames, even on a rapid scan.
  if family == 0:  # Dark reese. The sub is generated separately.
    amp = (k > 1) * (1 - np.exp(-(k - 1) / 2)) * (1 + 0.48 * (-1.0) ** k)
    amp *= 0.62 * peak(2.6, 1.3) + peak(3 + pos * 10, 1.1 + 2 * pos) + 0.42 * peak(6 + pos * 19, 3)
    phase = 0.39 * k**1.49
  elif family == 1:  # Rounded, hollow upper register
    amp = (k > 1) * (0.68 * peak(3, 1.1) + peak(4 + pos * 5, 1.6) + 0.53 * peak(9 + pos * 9, 2))
    amp *= 1 - 0.52 * (-1.0) ** k
    phase = 0.87 * k**1.22
  elif family == 2:  # Warm string section
    amp = k ** (-1.05) * (0.91 + 0.28 * np.cos(k * 1.72)) * (1 + 1.9 * peak(3 + pos * 7, 1.9))
    phase = 0.17 * k**1.39
  elif family == 3:  # Choir with moving formants
    amp = k ** (-1.16) * (0.96 + 2.2 * peak(2 + pos * 4, 1) + 2.4 * peak(8 + pos * 5, 2))
    phase = 1.83 * np.sin(k * 2.7)
  elif family == 4:  # Muted pluck opening into a saw
    amp = k ** (-1.12) * (0.24 + 0.76 * np.abs(np.sin(k * (0.43 + 0.75 * pos))))
    phase = 0.17 * np.sin(k)
  else:  # Soft bowed glass
    amp = k ** (-1.3) * (1 + 1.8 * peak(4 + 6 * pos, 1.4) + 2.4 * peak(7 + 7 * pos, 1))
    phase = 1.23 * np.sin(1.7 * k)
  amp *= np.exp(-((k / (2.4 + pos**1.45 * 36)) ** 2))
  x = amp @ np.sin(tau * k[:, None] * np.arange(256) / 256 + phase[:, None])
  return x / max(1e-8, np.max(abs(x)), np.std(x) * 2.1)


def hit(row, soft):
  t = np.arange(int(rate * [0.32, 0.265, 0.089, 0.215, 0.31, 0.095, 0.24, 0.086][row])) / rate

  def env(sec):
    return np.exp(-t / sec)

  def band(lo, hi):
    f = np.fft.rfftfreq(len(t), 1 / rate)
    curve = (1 - np.exp(-((f / lo) ** 4))) * np.exp(-((f / hi) ** 4))
    x = np.fft.irfft(np.fft.rfft(rng.standard_normal(len(t))) * curve, n=len(t))
    return x / x.std()

  def mode(freq, fall, life, bend=0.008):
    return np.sin(tau * (freq * t + fall * bend * (1 - env(bend)))) * env(life)

  if row == 0:
    body = mode(46 if soft else 51, 108, 0.115 if soft else 0.084, 0.017)
    x = body + 0.28 * mode(97, 210, 0.035) + 0.21 * mode(420, 1500, 0.003)
    x += band(1100, 6500) * (0.07 if soft else 0.13) * env(0.003)
    x = np.tanh(1.72 * x)
  elif row == 1:
    f = 176 if soft else 201
    x = mode(f, 74, 0.047) + 0.41 * mode(f * 1.58, 140, 0.024) + 0.23 * mode(723, 98, 0.014)
    x += 0.19 * band(680, 2400) * env(0.064) + 0.44 * band(1900, 11000) * env(0.029)
    x += 0.32 * band(3600, 13000) * env(0.004)
    x = np.tanh(x * 1.72)
  elif row in [2, 4, 7]:
    life = [0.022, 0.089, 0.025][[2, 4, 7].index(row)]
    sh = 1 - env(0.006 if row == 7 else 0.00025)
    x = band(5600, 15400) + 0.37 * band(3500, 8500)
    for f in rng.uniform(4300, 13200, 23):
      x += 0.086 * mode(f, 73, 0.12)
    x = np.tanh(x * 0.54 * sh * env(life))
  elif row == 3:
    x = band(720, 6500) * env(0.055) * 0.42
    for lag in (0, 0.0073, 0.0148, 0.024):
      d = t - lag
      x += band(1050, 9000) * np.exp(-np.maximum(d, 0) / 0.005) * (d >= 0) * 0.62
    x = np.tanh(x * 1.21)
  elif row == 5:
    x = mode(426, 65, 0.026) + mode(835, 70, 0.011) + 0.8 * mode(1890, 130, 0.007)
    x += 0.32 * band(850, 10600) * env(0.008)
  else:
    x = mode(106, 83, 0.08, 0.019) + 0.37 * mode(167, 126, 0.042) + 0.18 * band(380, 2800) * env(0.009)
  # Print short shell reflections and the damping of a close or distant mic.
  y = x.copy()
  for delay in rng.uniform(0.002, 0.032, 17):
    n = int(delay * rate)
    y[n:] += x[:-n] * (0.053 if soft else 0.024) * rng.choice([-1, 1]) * np.exp(-delay * 43)
  f = np.fft.rfftfreq(len(t), 1 / rate)
  y = np.fft.irfft(np.fft.rfft(y) * (1 - np.exp(-((f / 28) ** 4))) * np.exp(-((f / (10400 if soft else 17400)) ** 4)), n=len(t))
  y *= np.minimum(t / 0.00034, 1) * np.minimum((t[-1] - t) / 0.014, 1)
  return y / max(abs(y)) * [0.97, 0.97, 0.57, 0.79, 0.51, 0.73, 0.85, 0.51][row]


def emit(values):
  data = np.rint(values * 32000).astype(int)
  return ",\n".join(",".join(map(str, data[i : i + 24])) for i in range(0, len(data), 24))


def emit_bank(f, frames):
  # Deduplicate after quantization. A shared frame can have different
  # neighbours in different pitch bands.
  unique = list(dict.fromkeys(frames))
  print("static const int16_t cyclesPCM[][257]={", file=f)
  for frame in unique:
    print("{" + frame + "},", file=f)
  print("};", file=f)
  print("static const int16_t *const waveset[6][5][5]={", file=f)
  for family in range(6):
    print("{", file=f)
    for band in range(5):
      n = (5 * family + band) * 5
      print("{" + ",".join("cyclesPCM[%d]" % unique.index(w) for w in frames[n : n + 5]) + "},", file=f)
    print("},", file=f)
  print("};", file=f)


if __name__ == "__main__":
  out = Path(__file__).resolve().parents[1] / "src" / "voice_data.h"
  with out.open("w") as f:
    print("// SPDX-License-Identifier: GPL-3.0-only\n// Generated by tools/voices.py", file=f)
    frames = []
    for family in range(6):
      for cap in (48, 24, 12, 6, 3):
        for pos in np.linspace(0, 1, 5):
          w = wave(family, pos, cap)
          frames.append(emit(np.r_[w, w[0]]))
    emit_bank(f, frames)
    lengths = []
    for kit in range(2):
      for row in range(8):
        x = hit(row, kit)
        lengths.append(len(x))
        print(f"static const int16_t skin{kit * 8 + row}[]={{" + emit(np.r_[x, 0]) + "};", file=f)
    print("static const int16_t *const skins[]={" + ",".join(f"skin{i}" for i in range(16)) + "};", file=f)
    print("static const unsigned skinLength[]={" + ",".join(map(str, lengths)) + "};", file=f)

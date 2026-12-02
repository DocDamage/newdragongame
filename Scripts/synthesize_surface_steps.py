
"""Render original boot-sole Foley using seeded physical layers and no input audio."""

import argparse
from functools import lru_cache
import hashlib
import json
from pathlib import Path
import wave

import numpy as np
from scipy.signal import butter, sosfilt, welch

RATE = 48_000
SURFACES = ("Sand", "WetSand", "Gravel", "AshDirt", "Snow")
ACTIONS = ("Walk", "Run")
ROWS = {"Sand": "Sand", "WetSand": "Mud", "Gravel": "Gravel", "AshDirt": "Dirt", "Snow": "Snow"}
DURATION = {"Sand": .24, "WetSand": .32, "Gravel": .25, "AshDirt": .22, "Snow": .28}


@lru_cache
def band(lo, hi):
    return butter(2, (lo, hi), fs=RATE, btype="bandpass", output="sos")


def grit(rng, count, lo, hi):
    noise = sosfilt(band(lo, hi), rng.standard_normal(count))
    rms = np.sqrt(np.mean(noise * noise))
    return noise / max(rms, 1.e-8)


def envelope(time, attack, decay):
    return -np.expm1(-time / attack) * np.exp(-time / decay)


def add(output, at, layer, gain):
    i = round(at * RATE)
    n = min(len(layer), len(output) - i)
    if n > 0:
        output[i:i + n] += gain * layer[:n]


def burst(output, rng, at, duration, lo, hi, gain, attack=.0028, decay=.017):
    n = round(duration * RATE)
    t = np.arange(n) / RATE
    add(output, at, grit(rng, n, lo, hi) * envelope(t, attack, decay), gain)


def particles(output, rng, start, span, count, lo, hi, gain, slow=False):
    for at in np.sort(rng.beta(1.3, 2.1, count)) * span + start:
        cut = int(rng.uniform(.70, 1.25) * lo)
        top = int(rng.uniform(.90, 1.12) * hi)
        length = rng.uniform(.008, .022) if slow else rng.uniform(.004, .013)
        decay = length * rng.uniform(.20, .39)
        burst(output, rng, at, length, cut, top, gain * rng.uniform(.28, .84), length * .15, decay)


def surface_step(surface, action, variant):
    surface_index = SURFACES.index(surface)
    running = action == "Run"
    seed = 517_081 + 7_019 * surface_index + 509 * int(running) + 67 * variant
    rng = np.random.default_rng(seed)
    duration = DURATION[surface] * rng.uniform(.93, 1.07) * (.87 if running else 1.)
    output = np.zeros(round(RATE * duration), dtype=np.float64)
    heel = rng.uniform(.002, .006)
    toe = heel + rng.uniform(.029, .045) if running else heel + rng.uniform(.050, .078)
    scrape = toe + rng.uniform(.013, .024)
    weight = 1.20 if running else .90

    burst(output, rng, heel, .089, 33, 160, .70 * weight, .0033, .020)
    burst(output, rng, heel + .001, .077, 112, 365, .42 * weight, .0029, .018)
    burst(output, rng, toe, .086, 75, 280, .33 * weight, .005, .021)

    if surface == "Sand":
        burst(output, rng, heel + .005, .11, 690, 3560, .55 * weight, .008, .029)
        burst(output, rng, scrape, .105, 900, 4250, .39 * weight, .010, .026)
        particles(output, rng, toe, .092, 28, 800, 4350, .20 * weight, slow=True)
    elif surface == "WetSand":
        burst(output, rng, heel + .002, .090, 145, 930, .60 * weight, .0034, .022)
        burst(output, rng, toe + .013, .090, 260, 1370, .49 * weight, .005, .023)
        burst(output, rng, scrape + .021, .115, 680, 2430, .10 * weight, .010, .028)
        release = toe + rng.uniform(.048, .068)
        burst(output, rng, release, .115, 141, 610, .39 * weight, .011, .033)
        burst(output, rng, release + .020, .082, 244, 795, .28 * weight, .006, .019)
        particles(output, rng, release, .048, 6, 600, 2470, .13 * weight, slow=True)
    elif surface == "Gravel":
        burst(output, rng, heel + .002, .073, 340, 2590, .52 * weight, .0025, .019)
        burst(output, rng, toe, .067, 560, 3200, .37 * weight, .0035, .019)
        particles(output, rng, heel + .002, .108, 20 if running else 15, 840, 6700, .63 * weight)
        particles(output, rng, scrape, .077, 9, 1500, 8650, .30 * weight)
    elif surface == "AshDirt":
        burst(output, rng, heel + .002, .091, 180, 1260, .57 * weight, .006, .021)
        burst(output, rng, toe, .099, 390, 1890, .30 * weight, .007, .026)
        particles(output, rng, scrape, .071, 11, 530, 2360, .22 * weight, slow=True)
    else:
        burst(output, rng, heel + .006, .111, 474, 1535, .47 * weight, .009, .037)
        burst(output, rng, heel + .008, .126, 1810, 4650, .61 * weight, .007, .034)
        burst(output, rng, toe + .008, .103, 1950, 5750, .40 * weight, .012, .027)
        particles(output, rng, heel + .015, .12, 23 if running else 18, 1580, 6240, .32 * weight, slow=True)

    output = sosfilt(butter(2, 30, fs=RATE, btype="highpass", output="sos"), output)
    tail = min(round(.024 * RATE), len(output))
    output[-tail:] *= .5 + .5 * np.cos(np.linspace(0, np.pi, tail))
    window = output[int(.002 * RATE):int(.18 * RATE)]
    target_rms = .112 if running else .090
    output *= target_rms / max(np.sqrt(np.mean(window * window)), 1.e-8)
    limit = .72 if running else .61
    output = limit * np.tanh(output / limit)
    output[-1] = 0.0
    return output, seed


def write_wav(path, data):
    pcm = np.rint(np.clip(data, -1, 1) * 32767).astype("<i2")
    with wave.open(str(path), "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(pcm.tobytes())
    return pcm


def describe(path, pcm, seed, surface, action, variant):
    x = pcm.astype(np.float64) / 32767
    peak = np.max(np.abs(x))
    hz, density = welch(x, fs=RATE, nperseg=1024)
    bands = {
        "under_250_hz": round(float(density[hz < 250].sum() / density.sum()), 3),
        "250_to_2000_hz": round(float(density[(hz >= 250) & (hz < 2000)].sum() / density.sum()), 3),
        "over_2000_hz": round(float(density[hz >= 2000].sum() / density.sum()), 3),
    }
    return dict(file=path.name, seed=seed, surface=surface, fsl_surface=ROWS[surface], action=action,
                variant=variant, duration_ms=round(1000 * len(pcm) / RATE, 1),
                peak_dbfs=round(float(20 * np.log10(peak)), 2),
                rms_dbfs=round(float(20 * np.log10(np.sqrt(np.mean(x * x)))), 2),
                non_silent=True, clipped_samples=int(np.count_nonzero(np.abs(x) >= 1.0)),
                spectral_energy_fractions=bands, sha256=hashlib.sha256(path.read_bytes()).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    arguments = parser.parse_args()
    out = arguments.folder
    waves = out / "WAV"
    waves.mkdir(parents=True, exist_ok=True)
    manifest = dict(sample_rate_hz=RATE, channels=1, pcm_bits=16,
                    provenance="Original synthetic Foley. Seeded noise, filters and envelopes only. No input recordings or sample libraries.",
                    sounds=[], preview_order=[])
    preview = []
    for surface in SURFACES:
        gap = np.zeros(int(RATE * .45))
        manifest["preview_order"].append({"surface": surface,
                                          "starts_seconds": round(sum(len(x) for x in preview) / RATE, 3)})
        for action in ACTIONS:
            for i in range(1, 4):
                sound, seed = surface_step(surface, action, i)
                path = waves / f"SW_SB_Boot_{surface}_{action}_{i:02d}.wav"
                pcm = write_wav(path, sound)
                assert np.any(pcm) and pcm[-1] == 0 and np.max(np.abs(pcm)) < 32767
                manifest["sounds"].append(describe(path, pcm, seed, surface, action, i))
                preview.extend((sound, np.zeros(int(RATE * (.22 if action == "Walk" else .14)))))
        preview.append(gap)
    write_wav(out / "Preview_SurfaceFootsteps.wav", np.concatenate(preview))
    assert len({row["sha256"] for row in manifest["sounds"]}) == 30
    (out / "surface_footsteps_manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()

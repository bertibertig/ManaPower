#!/usr/bin/env python3
"""Which Redbook track is playing? Compares a recording (s16le stereo
44.1 kHz, e.g. from `parec -d winref_null.monitor`) with Music/TrackNN.*.

    match_track.py recording.raw <Music dir> [seconds of each track to search]

Both sides are reduced to mono 11,025 Hz; the best normalized cross-
correlation per track and its offset are printed, best first.
"""

import glob
import os
import subprocess
import sys

import numpy as np

RATE = 11025


def load(path, raw=False, seconds=None):
    cmd = ["ffmpeg", "-v", "error"]
    if raw:
        cmd += ["-f", "s16le", "-ar", "44100", "-ac", "2"]
    cmd += ["-i", path]
    if seconds:
        cmd += ["-t", str(seconds)]
    cmd += ["-ac", "1", "-ar", str(RATE), "-f", "f32le", "-"]
    return np.frombuffer(subprocess.run(cmd, capture_output=True, check=True).stdout, np.float32)


def best_match(needle, hay):
    n = len(needle)
    if len(hay) < n:
        return 0.0, 0
    size = 1 << (len(hay) + n).bit_length()
    corr = np.fft.irfft(np.fft.rfft(hay, size) * np.conj(np.fft.rfft(needle, size)), size)[:len(hay) - n + 1]
    sums = np.concatenate(([0.0], np.cumsum(hay.astype(np.float64) ** 2)))
    energy = np.sqrt(np.maximum(sums[n:] - sums[:-n], 0.0))
    score = corr / (np.linalg.norm(needle) * np.maximum(energy, 1e-9))
    i = int(np.argmax(score))
    return float(score[i]), i


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    rec = load(sys.argv[1], raw=True)
    seconds = float(sys.argv[3]) if len(sys.argv) > 3 else 600
    # skip the first second (the stream starting), use up to 10 s
    needle = rec[RATE:RATE * 11]
    results = []
    for path in sorted(glob.glob(os.path.join(sys.argv[2], "Track*"))):
        score, offset = best_match(needle, load(path, seconds=seconds))
        results.append((score, os.path.basename(path), offset / RATE))
    for score, name, at in sorted(results, reverse=True)[:5]:
        print(f"{name:16s} score {score:.3f} at {at:7.2f} s")


if __name__ == "__main__":
    main()

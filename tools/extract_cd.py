#!/usr/bin/env python3
"""Extract the Mana CD image (CloneCD .img + .cue) into a folder.

    extract_cd.py <CD01.cue> <out_dir> [--music aiff|aifc-ima4|wav|none]

Writes:
  <out_dir>/cd/        the ISO 9660 data track as files (Wine drive D: for the
                       winref skill, FMV/*.avi and Realms/ terrain for the port)
  <out_dir>/cd.iso     the data track as a 2048-byte-sector ISO
  <out_dir>/Music/     one file per Redbook audio track, named by its CD track
                       number (Track02 ... Track13), as CFG/music.cfg counts
                       them. Cut from the raw image sectors, so the samples are
                       bit-identical to what MCI "cdaudio" plays on Windows.
  <out_dir>/Music/toc.txt  the disc's table of contents ("track <n> <first
                       frame> data|audio" lines and "leadout <frame>", frames
                       of 1/75 s from the start of track 1), so the port's
                       MCI cdaudio reports the same lengths and positions as
                       the CD (the game's CD check wants the disc length).

Music formats: aiff (16-bit big-endian PCM, 44.1 kHz stereo, exact; default),
aifc-ima4 (IMA 4:1, decoded by the Sound Manager itself; about a quarter of
the size, lossy), wav (for host tests). The track index pregaps (INDEX 00)
are not part of a track, as with MCI play-from-INDEX-01.

Copyright: the output is game data. It lives outside the repository (see
local.env: MANA_CD_DIR, MANA_MUSIC_DIR) and is never committed.
"""

import argparse
import os
import re
import subprocess
import sys

SECTOR = 2352
FRAMES_PER_SECOND = 75


def msf(text):
    m, s, f = (int(x) for x in text.split(":"))
    return (m * 60 + s) * FRAMES_PER_SECOND + f


def parse_cue(path):
    image = None
    tracks = []
    with open(path, encoding="latin-1") as handle:
        for line in handle:
            words = line.split()
            if not words:
                continue
            if words[0] == "FILE":
                image = re.search(r'"(.+)"', line).group(1)
            elif words[0] == "TRACK":
                tracks.append({"number": int(words[1]), "mode": words[2], "index": {}})
            elif words[0] == "INDEX":
                tracks[-1]["index"][int(words[1])] = msf(words[2])
    if image is None or not tracks:
        sys.exit(f"{path}: no FILE/TRACK entries")
    return os.path.join(os.path.dirname(path), image), tracks


def track_spans(image, tracks):
    """(track, first sector, sector count) from INDEX 01 to the next track."""
    total = os.path.getsize(image) // SECTOR
    spans = []
    for i, track in enumerate(tracks):
        start = track["index"][1]
        if i + 1 < len(tracks):
            following = tracks[i + 1]["index"]
            end = following.get(0, following[1])
        else:
            end = total
        spans.append((track, start, end - start))
    return spans


def extract_data(image, start, count, out_dir):
    iso = os.path.join(out_dir, "cd.iso")
    with open(image, "rb") as src, open(iso, "wb") as dst:
        src.seek(start * SECTOR)
        for _ in range(count):
            sector = src.read(SECTOR)
            dst.write(sector[16:16 + 2048])  # MODE1/2352: 16-byte header
    files = os.path.join(out_dir, "cd")
    os.makedirs(files, exist_ok=True)
    subprocess.run(["7z", "x", "-y", f"-o{files}", iso], check=True,
                   stdout=subprocess.DEVNULL)
    print(f"data track: {count} sectors -> {iso}, {files}/")


def extract_audio(image, track, start, count, music_dir, fmt):
    ext, codec = {"aiff": (".aiff", ["-c:a", "pcm_s16be"]),
                  "aifc-ima4": (".aifc", ["-c:a", "adpcm_ima_qt"]),
                  "wav": (".wav", ["-c:a", "pcm_s16le"])}[fmt]
    out = os.path.join(music_dir, f"Track{track['number']:02d}{ext}")
    with open(image, "rb") as src:
        src.seek(start * SECTOR)
        pcm = src.read(count * SECTOR)  # Redbook: s16le stereo 44.1 kHz
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "s16le", "-ar", "44100",
                    "-ac", "2", "-i", "-", *codec, out],
                   input=pcm, check=True)
    print(f"track {track['number']:2d}: {count / FRAMES_PER_SECOND:7.2f} s -> {out}")


def write_toc(spans, total, music_dir):
    path = os.path.join(music_dir, "toc.txt")
    with open(path, "w") as out:
        for track, start, _count in spans:
            kind = "data" if track["mode"].startswith("MODE") else "audio"
            out.write(f"track {track['number']} {start} {kind}\n")
        out.write(f"leadout {total}\n")
    print(f"toc: {len(spans)} tracks, {total} frames -> {path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("cue")
    parser.add_argument("out_dir")
    parser.add_argument("--music", default="aiff",
                        choices=["aiff", "aifc-ima4", "wav", "none"])
    args = parser.parse_args()
    image, tracks = parse_cue(args.cue)
    os.makedirs(args.out_dir, exist_ok=True)
    music_dir = os.path.join(args.out_dir, "Music")
    spans = track_spans(image, tracks)
    os.makedirs(music_dir, exist_ok=True)
    write_toc(spans, os.path.getsize(image) // SECTOR, music_dir)
    for track, start, count in spans:
        if track["mode"].startswith("MODE"):
            extract_data(image, start, count, args.out_dir)
        elif args.music != "none":
            extract_audio(image, track, start, count, music_dir, args.music)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""
split_reaperdrummer_mics.py - Unpack ReaperDrummer multi-channel WAV sample packs
(Premier Signia & Ludwig Black Cortex) into GlorpKit Studio v3.0 Smart Import
Piece / Zone / Mic folder trees with lossless mono/stereo WAV channels.

Usage:
    python3 tools/split_reaperdrummer_mics.py <input_reaperdrummer_dir> <output_dir>
"""

import argparse
import collections
import os
import re
import struct
import sys


def read_wav_pcm(path):
    """Read raw PCM frames and format metadata from a multi-channel WAV file."""
    with open(path, "rb") as f:
        riff = f.read(12)
        if len(riff) < 12 or riff[:4] != b"RIFF" or riff[8:12] != b"WAVE":
            raise ValueError(f"Not a RIFF/WAVE file: {path}")

        fmt_info = None
        data_bytes = None

        while True:
            hdr = f.read(8)
            if len(hdr) < 8:
                break
            cid = hdr[:4]
            csz = struct.unpack("<I", hdr[4:8])[0]
            if cid == b"fmt ":
                fmt_raw = f.read(csz)
                if csz & 1:
                    f.seek(1, 1)
                afmt, nch, sr, br, ba, bps = struct.unpack("<HHIIHH", fmt_raw[:16])
                if afmt == 0xFFFE and len(fmt_raw) >= 26:
                    afmt = struct.unpack("<H", fmt_raw[24:26])[0]
                fmt_info = (afmt, nch, sr, bps)
            elif cid == b"data":
                data_bytes = f.read(csz)
                break
            else:
                f.seek(csz + (csz & 1), 1)

    if fmt_info is None or data_bytes is None:
        raise ValueError(f"Missing fmt or data chunk in {path}")
    return fmt_info, data_bytes


def write_wav_pcm(path, afmt, nch, sr, bps, raw_data):
    """Write a standard PCM/float RIFF/WAVE file losslessly."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    block_align = nch * (bps // 8)
    byte_rate = sr * block_align
    data_len = len(raw_data)
    pad = data_len & 1
    riff_size = 4 + (8 + 16) + (8 + data_len + pad)

    with open(path, "wb") as f:
        f.write(b"RIFF")
        f.write(struct.pack("<I", riff_size))
        f.write(b"WAVE")
        f.write(b"fmt ")
        f.write(struct.pack("<IHHIIHH", 16, afmt, nch, sr, byte_rate, block_align, bps))
        f.write(b"data")
        f.write(struct.pack("<I", data_len))
        f.write(raw_data)
        if pad:
            f.write(b"\x00")


def extract_channels(data_bytes, total_ch, bps, chan_indices):
    """Extract 1 (mono) or 2 (stereo) interleaved channels without decoding/re-encoding."""
    samp_bytes = bps // 8
    frame_bytes = total_ch * samp_bytes
    num_frames = len(data_bytes) // frame_bytes
    out_ch = len(chan_indices)
    out = bytearray(num_frames * out_ch * samp_bytes)

    mv_in = memoryview(data_bytes)
    mv_out = memoryview(out)

    # Fast slice-copy per byte lane (pure Python, zero third-party deps, ~50x faster than per-frame loop)
    out_stride = out_ch * samp_bytes
    for out_c, src_c in enumerate(chan_indices):
        for b in range(samp_bytes):
            src_off = src_c * samp_bytes + b
            dst_off = out_c * samp_bytes + b
            mv_out[dst_off::out_stride] = mv_in[src_off : num_frames * frame_bytes : frame_bytes]

    return bytes(out)


def normalize_filename(fn):
    """Fix minor typos in ReaperDrummer filenames so Velocity & Round Robin parse cleanly."""
    stem, ext = os.path.splitext(fn)
    # e.g. "Ride Zildjian Avedis 20D 01" -> "Ride Zildjian Avedis 20 D 01"
    stem = re.sub(r"(\d)([A-Ha-h])\s+(\d+)$", r"\1 \2 \3", stem)
    # e.g. "Zildj K Hyb Clo Op1 01" -> "Zildj K Hyb Clo Op1 A 01" (when B/C/D exist alongside)
    if re.match(r"^Zildj K Hyb Clo Op1 \d+$", stem, re.I):
        stem = re.sub(r"(\s+)(\d+)$", r" A \2", stem)
    return stem + ext


def classify_premier_signia(fn, nch):
    """Return (piece_dir, zone_dir, mic_channel_map) for Premier Signia WAVs."""
    low = fn.lower()

    if low.startswith("kick"):
        piece = "01_Kick"
        zone = "Head"
        if nch == 7:
            mics = [("Kick_In", [0]), ("Kick_Out", [1]), ("Sub_Kick", [2]), ("OH", [3, 4]), ("Room", [5, 6])]
        else:
            mics = [("Kick_In", [0]), ("OH", [1, 2])]
        return piece, zone, mics

    if low.startswith("snare"):
        piece = "02_Snare"
        if "side stick" in low or "sidestick" in low:
            zone = "SideStick"
        elif "rim" in low:
            zone = "Rimshot"
        elif "edg" in low:
            zone = "Edge"
        else:
            zone = "Center"
        if nch == 6:
            mics = [("Snare_Top", [0]), ("Snare_Bottom", [1]), ("OH", [2, 3]), ("Room", [4, 5])]
        else:
            mics = [("Snare_Top", [0]), ("OH", [1, 2])]
        return piece, zone, mics

    if low.startswith("zildj k hyb"):
        piece = "03_HiHat"
        if "spl" in low:
            zone = "Splash"
        elif "ped" in low:
            zone = "Pedal"
        elif "op 3" in low or "op3" in low:
            zone = "Open_3_Edge" if "edge" in low or "edg" in low else "Open_3"
        elif "op 2" in low or "op2" in low:
            zone = "Open_2_Edge" if "edge" in low or "edg" in low else "Open_2"
        elif "op 1" in low or "op1" in low:
            zone = "Open_1_Edge" if "edge" in low or "edg" in low else "Open_1"
        else:
            zone = "Closed_Edge" if "edge" in low or "edg" in low else "Closed"
        if nch == 5:
            mics = [("HiHat_Close", [0]), ("OH", [1, 2]), ("Room", [3, 4])]
        else:
            mics = [("HiHat_Close", [0]), ("OH", [1, 2])]
        return piece, zone, mics

    if low.startswith("tom 12"):
        piece = "04_Tom_1"
        zone = "Rim" if "edg" in low else "Head"
        mics = [("Tom1_Close", [0]), ("OH", [1, 2]), ("Room", [3, 4])] if nch == 5 else [("Tom1_Close", [0])]
        return piece, zone, mics

    if low.startswith("tom 13"):
        piece = "05_Tom_2"
        zone = "Rim" if "edg" in low else "Head"
        mics = [("Tom2_Close", [0]), ("OH", [1, 2]), ("Room", [3, 4])] if nch == 5 else [("Tom2_Close", [0])]
        return piece, zone, mics

    if low.startswith("tom 16"):
        piece = "06_Floor_Tom"
        zone = "Rim" if "edg" in low else "Head"
        mics = [("FloorTom_Close", [0]), ("OH", [1, 2]), ("Room", [3, 4])] if nch == 5 else [("FloorTom_Close", [0])]
        return piece, zone, mics

    if low.startswith("cowbell"):
        piece = "07_Cowbell"
        if "muff hi" in low:
            zone = "Muffled_Hi"
        elif "muff" in low:
            zone = "Muffled"
        else:
            zone = "Open"
        mics = [("Cowbell_Close", [0]), ("OH", [1, 2]), ("Room", [3, 4])] if nch == 5 else [("Cowbell_Close", [0])]
        return piece, zone, mics

    if low.startswith("crash cymbal sabian"):
        piece = "08_Crash_1_Sabian"
        zone = "Edge" if "edge" in low or "edg" in low else "Bow"
        mics = [("OH", [0, 1]), ("Room", [2, 3])] if nch == 4 else [("OH", [0, 1])]
        return piece, zone, mics

    if low.startswith("crash fx"):
        piece = "09_Crash_2_Zildjian_EFX"
        zone = "Edge" if "edge" in low or "edg" in low else "Bow"
        mics = [("OH", [0, 1]), ("Room", [2, 3])] if nch == 4 else [("OH", [0, 1])]
        return piece, zone, mics

    if low.startswith("ride bosphorus"):
        piece = "10_Ride_1_Bosphorus"
        if "bell" in low:
            zone = "Bell"
        elif "edg" in low:
            zone = "Edge"
        else:
            zone = "Bow"
        mics = [("OH", [0, 1]), ("Room", [2, 3])] if nch == 4 else [("OH", [0, 1])]
        return piece, zone, mics

    if low.startswith("ride zildjian"):
        piece = "11_Ride_2_Zildjian"
        if "bell" in low:
            zone = "Bell"
        elif "crash" in low or "edg" in low:
            zone = "Edge"
        else:
            zone = "Bow"
        mics = [("OH", [0, 1]), ("Room", [2, 3])] if nch == 4 else [("OH", [0, 1])]
        return piece, zone, mics

    # Generic fallback
    mics = [("OH", [0, 1]), ("Room", [2, 3])] if nch == 4 else [("Close", [0])]
    return "99_Other", "Head", mics


def classify_ludwig_black_cortex(fn, nch):
    """Return (piece_dir, zone_dir, mic_channel_map) for Ludwig Black Cortex WAVs."""
    low = fn.lower()

    if low.startswith("bassdrum") or low.startswith("kick"):
        piece = "01_Kick"
        zone = "Head"
        if nch == 5:
            # Ch 0: Kick In, Ch 1: Kick Out, Ch 2: Snare Wire Bleed, Ch 3-4: Overheads L/R
            mics = [("Kick_In", [0]), ("Kick_Out", [1]), ("Snare_Bleed", [2]), ("OH", [3, 4])]
        else:
            mics = [("Kick_In", [0]), ("OH", [1, 2])]
        return piece, zone, mics

    if "snare" in low or low.startswith("ludwig 13 muffled"):
        piece = "02_Snare"
        if "side stick" in low or "sidestick" in low:
            zone = "SideStick"
        elif "rimshot" in low or "rim" in low:
            zone = "Rimshot"
        elif "muffled" in low:
            zone = "Muffled"
        elif "edge" in low or "edg" in low:
            zone = "Edge"
        else:
            zone = "Center"
        if nch == 4:
            # Ch 0: Snare Top, Ch 1: Snare Bottom, Ch 2-3: Overheads L/R
            mics = [("Snare_Top", [0]), ("Snare_Bottom", [1]), ("OH", [2, 3])]
        else:
            mics = [("Snare_Top", [0]), ("OH", [1, 2])]
        return piece, zone, mics

    if " hh " in low or low.startswith("black cortex hh"):
        piece = "03_HiHat"
        is_edge = ("edg" in low)
        if "slammed" in low:
            zone = "Splash"
        elif "ped" in low:
            zone = "Pedal"
        elif "full op" in low:
            zone = "Open_Full_Edge" if is_edge else "Open_Full"
        elif "op 4" in low:
            zone = "Open_4_Edge" if is_edge else "Open_4"
        elif "op 3" in low:
            zone = "Open_3_Edge" if is_edge else "Open_3"
        elif "op 2" in low:
            zone = "Open_2_Edge" if is_edge else "Open_2"
        elif "op 1" in low:
            zone = "Open_1_Edge" if is_edge else "Open_1"
        else:
            zone = "Closed_Edge" if is_edge else "Closed"
        if nch == 3:
            # Ch 0: HiHat Close, Ch 1-2: Overheads L/R
            mics = [("HiHat_Close", [0]), ("OH", [1, 2])]
        else:
            mics = [("HiHat_Close", [0])]
        return piece, zone, mics

    if "tom 12" in low:
        piece = "04_Tom_1_12in"
        zone = "Rim" if ("edge" in low or "edg" in low) else "Head"
        mics = [("Tom12_Close", [0]), ("Snare_Bleed", [1]), ("OH", [2, 3])] if nch == 4 else [("Tom12_Close", [0])]
        return piece, zone, mics

    if "tom 13" in low:
        piece = "05_Tom_2_13in"
        zone = "Rim" if ("edge" in low or "edg" in low) else "Head"
        mics = [("Tom13_Close", [0]), ("Snare_Bleed", [1]), ("OH", [2, 3])] if nch == 4 else [("Tom13_Close", [0])]
        return piece, zone, mics

    if "tom 14" in low:
        piece = "06_Tom_3_14in"
        zone = "Rim" if ("edge" in low or "edg" in low) else "Head"
        mics = [("Tom14_Close", [0]), ("Snare_Bleed", [1]), ("OH", [2, 3])] if nch == 4 else [("Tom14_Close", [0])]
        return piece, zone, mics

    if "floor tom 18" in low:
        piece = "08_Floor_Tom_2_18in"
        zone = "Rim" if ("edge" in low or "edg" in low) else "Head"
        mics = (
            [("FloorTom18_Close", [0]), ("Snare_Bleed", [1]), ("OH", [2, 3])]
            if nch == 4
            else [("FloorTom18_Close", [0])]
        )
        return piece, zone, mics

    if "floor tom 1" in low:
        piece = "07_Floor_Tom_1_16in"
        zone = "Rim" if ("edge" in low or "edg" in low) else "Head"
        mics = (
            [("FloorTom16_Close", [0]), ("Snare_Bleed", [1]), ("OH", [2, 3])]
            if nch == 4
            else [("FloorTom16_Close", [0])]
        )
        return piece, zone, mics

    if low.startswith("sabian 16"):
        piece = "09_Crash_1_Sabian_16"
        zone = "Edge" if ("edge" in low or "edg" in low) else "Bow"
        mics = [("OH", [0, 1])] if nch == 2 else [("OH", [0])]
        return piece, zone, mics

    if low.startswith("sabian "):
        piece = "10_Crash_2_Sabian"
        zone = "Edge" if ("edge" in low or "edg" in low) else "Bow"
        mics = [("OH", [0, 1])] if nch == 2 else [("OH", [0])]
        return piece, zone, mics

    if low.startswith("istanbul xist"):
        piece = "11_Crash_3_Istanbul_19"
        zone = "Edge" if ("edge" in low or "edg" in low) else "Bow"
        mics = [("OH", [0, 1])] if nch == 2 else [("OH", [0])]
        return piece, zone, mics

    if low.startswith("ride istanbul"):
        piece = "12_Ride_Istanbul"
        if "bell" in low:
            zone = "Bell"
        elif "edge" in low or "edg" in low:
            zone = "Edge"
        else:
            zone = "Bow"
        mics = [("OH", [0, 1])] if nch == 2 else [("OH", [0])]
        return piece, zone, mics

    mics = [("OH", [0, 1])] if nch >= 2 else [("Close", [0])]
    return "99_Other", "Head", mics


def detect_kit_type(input_dir, wav_names):
    joined = (os.path.basename(os.path.normpath(input_dir)) + " " + " ".join(wav_names[:30])).lower()
    if "signia" in joined or "premier" in joined:
        return "premier_signia"
    if "cortex" in joined or "ludwig" in joined:
        return "ludwig_black_cortex"
    raise ValueError(f"Could not detect ReaperDrummer kit type for: {input_dir}")


def split_pack(input_dir, output_dir, kit_type="auto"):
    samples_dir = os.path.join(input_dir, "samples")
    if not os.path.isdir(samples_dir):
        samples_dir = input_dir

    wav_files = sorted(f for f in os.listdir(samples_dir) if f.lower().endswith(".wav"))
    if not wav_files:
        raise RuntimeError(f"No .wav files found in {samples_dir}")

    if kit_type == "auto":
        kit_type = detect_kit_type(input_dir, wav_files)

    classifier = classify_premier_signia if kit_type == "premier_signia" else classify_ludwig_black_cortex

    os.makedirs(output_dir, exist_ok=True)

    written_count = 0
    piece_zones = collections.defaultdict(set)
    mic_counts = collections.Counter()

    for idx, fn in enumerate(wav_files, 1):
        src_path = os.path.join(samples_dir, fn)
        (afmt, nch, sr, bps), raw = read_wav_pcm(src_path)

        piece, zone, mic_specs = classifier(fn, nch)
        out_fn = normalize_filename(fn)
        piece_zones[piece].add(zone)

        for mic_name, ch_list in mic_specs:
            if max(ch_list) >= nch:
                raise ValueError(f"Channel {ch_list} out of range for {fn} ({nch}ch)")
            mic_raw = extract_channels(raw, nch, bps, ch_list)
            dst_path = os.path.join(output_dir, piece, zone, mic_name, out_fn)
            write_wav_pcm(dst_path, afmt, len(ch_list), sr, bps, mic_raw)
            written_count += 1
            mic_counts[mic_name] += 1

        if idx % 200 == 0 or idx == len(wav_files):
            print(f"  [{kit_type}] processed {idx}/{len(wav_files)} source WAVs -> {written_count} mic WAVs written...")

    print(f"\nCompleted {kit_type}:")
    print(f"  Output folder : {output_dir}")
    print(f"  Source WAVs   : {len(wav_files)}")
    print(f"  Split WAVs    : {written_count}")
    print(f"  Pieces ({len(piece_zones)}):")
    for p in sorted(piece_zones):
        zs = ", ".join(sorted(piece_zones[p]))
        print(f"    - {p}: {zs}")
    print(f"  Mics ({len(mic_counts)}):")
    for m, c in sorted(mic_counts.items()):
        print(f"    - {m}: {c} files")


def main():
    parser = argparse.ArgumentParser(description="Split ReaperDrummer multi-channel WAV packs into GlorpKit Studio folders.")
    parser.add_argument("input_dir", help="Path to ReaperDrummer pack root (or its samples/ folder)")
    parser.add_argument("output_dir", help="Destination folder for Piece/Zone/Mic WAV hierarchy")
    parser.add_argument("--kit", choices=["auto", "premier_signia", "ludwig_black_cortex"], default="auto")
    args = parser.parse_args()
    split_pack(args.input_dir, args.output_dir, args.kit)


if __name__ == "__main__":
    main()

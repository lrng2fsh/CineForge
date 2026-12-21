"""Generate deterministic original procedural SFX/music WAVs with provenance."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import wave

SAMPLE_RATE = 24000
SCHEMA = "cineforge.audio-provenance.v1"

def _write_wav(path, samples, rate=SAMPLE_RATE):
    path.parent.mkdir(parents=True, exist_ok=True)
    data = bytearray()
    for sample in samples:
        value = int(round(max(-1.0, min(1.0, sample)) * 32767.0))
        data += struct.pack("<h", value)
    with wave.open(str(path), "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(rate)
        wav.writeframes(bytes(data))

def _synthesize(kind, seed):
    if kind == "chime":
        duration = 0.55
        count = int(round(duration * SAMPLE_RATE))
        out = []
        for i in range(count):
            t = i / SAMPLE_RATE
            env = math.exp(-5.0 * t)
            out.append(0.55 * env * math.sin(2 * math.pi * 660.0 * t) +
                       0.25 * math.exp(-7.0 * t) * math.sin(2 * math.pi * 1320.0 * t))
        return out
    if kind == "step":
        duration = 0.14
        count = int(round(duration * SAMPLE_RATE))
        state = (seed * 1103515245 + 12345) & 0x7fffffff
        out = []
        for i in range(count):
            t = i / SAMPLE_RATE
            state = (state * 1103515245 + 12345) & 0x7fffffff
            noise = (state / 0x3fffffff) - 1.0
            env = math.exp(-24.0 * t)
            out.append(0.45 * env * math.sin(2 * math.pi * 95.0 * t) +
                       0.12 * env * noise)
        return out
    if kind == "loop":
        notes = [440.0, 554.365, 659.255, 880.0]
        note_len = 0.4
        duration = note_len * len(notes)
        count = int(round(duration * SAMPLE_RATE))
        out = []
        for i in range(count):
            t = i / SAMPLE_RATE
            note_index = min(len(notes) - 1, int(t / note_len))
            local = t - note_index * note_len
            env = math.sin(math.pi * min(1.0, local / note_len)) ** 2
            tone = notes[note_index]
            out.append(env * (0.38 * math.sin(2 * math.pi * tone * t) +
                              0.12 * math.sin(2 * math.pi * tone * 2.0 * t)))
        return out
    raise ValueError("Unknown audio asset kind: " + kind)

def _sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def generate_assets(output_dir, seed=42):
    output = Path(output_dir)
    output.mkdir(parents=True, exist_ok=True)
    assets = []
    for kind, duration in (("chime", 0.55), ("step", 0.14), ("loop", 1.6)):
        path = output / (kind + ".wav")
        _write_wav(path, _synthesize(kind, seed))
        assets.append({
            "id": kind,
            "path": path.name,
            "sha256": _sha256(path),
            "duration_seconds": duration,
            "sample_rate": SAMPLE_RATE,
            "channels": 1,
            "bits": 16,
        })
    manifest = {
        "schema": SCHEMA,
        "generator": "scripts/generate-audio-assets.py",
        "seed": seed,
        "author": "CineForge procedural generator",
        "license": "CC0-1.0",
        "source": "original_procedural",
        "notes": "Deterministic original procedural SFX/music motif; no external samples or third-party audio.",
        "assets": assets,
    }
    manifest_path = output / "provenance.json"
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    verify_assets(output)
    return manifest

def verify_assets(directory):
    directory = Path(directory)
    manifest_path = directory / "provenance.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    if manifest.get("schema") != SCHEMA:
        raise ValueError("Unsupported audio provenance schema")
    if manifest.get("license") != "CC0-1.0" or manifest.get("source") != "original_procedural":
        raise ValueError("Audio provenance license/source invalid")
    assets = manifest.get("assets")
    if not isinstance(assets, list) or not assets:
        raise ValueError("Audio provenance assets missing")
    for asset in assets:
        path = directory / asset["path"]
        if not path.is_file():
            raise ValueError("Missing generated audio asset: " + asset["path"])
        if _sha256(path) != asset["sha256"]:
            raise ValueError("Audio asset hash mismatch: " + asset["path"])
        with wave.open(str(path), "rb") as wav:
            if wav.getframerate() != asset["sample_rate"] or wav.getnchannels() != asset["channels"] or wav.getsampwidth() * 8 != asset["bits"]:
                raise ValueError("Audio asset format mismatch: " + asset["path"])
            duration = wav.getnframes() / wav.getframerate()
            if abs(duration - asset["duration_seconds"]) > 0.01:
                raise ValueError("Audio asset duration mismatch: " + asset["path"])
    return manifest

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    if args.verify:
        manifest = verify_assets(args.output)
        print("Verified audio provenance: " + str(args.output) + " (" + str(len(manifest["assets"])) + " assets)")
    else:
        manifest = generate_assets(args.output, args.seed)
        print("Generated audio assets: " + str(args.output) + " (" + str(len(manifest["assets"])) + " assets)")

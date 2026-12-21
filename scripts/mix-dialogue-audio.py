"""Build a deterministic normalized scene dialogue WAV from MovieIR dialogue audio cues."""
import argparse
import json
import math
from pathlib import Path
import struct
import wave

SAMPLE_RATE = 48000
PEAK_TARGET = 0.95

def read_wav(path, sample_rate=SAMPLE_RATE):
    with wave.open(str(path), 'rb') as wav:
        if wav.getsampwidth() != 2:
            raise ValueError("audio must be 16-bit PCM WAV: " + str(path))
        if wav.getnchannels() not in (1, 2):
            raise ValueError("audio must be mono or stereo: " + str(path))
        channels = wav.getnchannels()
        source_rate = wav.getframerate()
        if source_rate <= 0:
            raise ValueError("invalid audio sample rate: " + str(path))
        data = wav.readframes(wav.getnframes())
    frames = []
    fmt = "<" + ("h" * channels)
    for sample in struct.iter_unpack(fmt, data):
        frames.append((sample[0], sample[0] if channels == 1 else sample[1]))
    if not frames:
        return []
    if source_rate == sample_rate:
        return frames
    count = max(1, int(round(len(frames) * sample_rate / source_rate)))
    result = []
    for i in range(count):
        pos = i * source_rate / sample_rate
        index = min(len(frames) - 1, int(pos))
        frac = pos - index
        nxt = min(len(frames) - 1, index + 1)
        left = frames[index][0] + (frames[nxt][0] - frames[index][0]) * frac
        right = frames[index][1] + (frames[nxt][1] - frames[index][1]) * frac
        result.append((int(round(left)), int(round(right))))
    return result

def resolve_audio_path(project, resource):
    if not isinstance(resource, str) or not resource.startswith("res://audio/") or ".." in resource:
        raise ValueError("Unsafe dialogue audio path: " + str(resource))
    root = (Path(project) / "audio").resolve()
    relative = resource[len("res://audio/"):]
    if not relative or relative.startswith("/") or "\\" in relative:
        raise ValueError("Unsafe dialogue audio path: " + resource)
    target = (root / relative).resolve()
    if root not in target.parents and target != root:
        raise ValueError("Dialogue audio escapes project audio directory: " + resource)
    if not target.is_file():
        raise ValueError("Dialogue audio file not found: " + resource)
    return target

def mix_scene(scene, project, output, peak_target=PEAK_TARGET):
    fps = int(scene.get("fps", 30))
    ticks = int(scene.get("ticks", 0))
    if fps <= 0 or ticks <= 0:
        raise ValueError("Invalid scene fps/ticks")
    total_samples = int(round((ticks + 1) * SAMPLE_RATE / fps))
    if total_samples <= 0 or total_samples > 20 * 60 * SAMPLE_RATE:
        raise ValueError("Scene audio duration out of bounds")
    buffer = [[0, 0] for _ in range(total_samples)]
    mixed = False
    music = scene.get("music")
    if music:
        frames = read_wav(resolve_audio_path(project, music))
        if not frames:
            raise ValueError("Music audio is empty")
        for i in range(total_samples):
            left, right = frames[i % len(frames)]
            buffer[i][0] += int(round(left * 0.35))
            buffer[i][1] += int(round(right * 0.35))
        mixed = True
    dialogue = scene.get("dialogue", [])
    if not isinstance(dialogue, list):
        raise ValueError("dialogue must be an array")
    for line in dialogue:
        if not line.get("audio"):
            continue
        begin = int(line.get("begin", -1))
        end = int(line.get("end", -1))
        if begin < 0 or end <= begin or end > ticks:
            raise ValueError("Invalid dialogue cue bounds")
        frames = read_wav(resolve_audio_path(project, line["audio"]))
        start = int(round(begin * SAMPLE_RATE / fps))
        limit = min(len(frames), total_samples - start)
        if limit <= 0:
            raise ValueError("Dialogue audio starts outside scene")
        for i in range(limit):
            buffer[start + i][0] += frames[i][0]
            buffer[start + i][1] += frames[i][1]
        mixed = True
    sfx = scene.get("sfx", [])
    if not isinstance(sfx, list) or len(sfx) > 128:
        raise ValueError("Invalid sfx list")
    for event in sfx:
        if (not isinstance(event, dict) or set(event) != {"tick", "audio"} or
                not isinstance(event.get("tick"), int) or isinstance(event.get("tick"), bool) or
                event["tick"] < 0 or event["tick"] > ticks):
            raise ValueError("Invalid sfx event")
        frames = read_wav(resolve_audio_path(project, event["audio"]))
        start = int(round(event["tick"] * SAMPLE_RATE / fps))
        limit = min(len(frames), total_samples - start)
        for i in range(limit):
            buffer[start + i][0] += int(round(frames[i][0] * 0.85))
            buffer[start + i][1] += int(round(frames[i][1] * 0.85))
        mixed = True
    peak = max((max(abs(left), abs(right)) for left, right in buffer), default=0)
    gain = (peak_target * 32767.0 / peak) if mixed and peak > 0 else 1.0
    output.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(output), 'wb') as wav:
        wav.setnchannels(2)
        wav.setsampwidth(2)
        wav.setframerate(SAMPLE_RATE)
        out = bytearray()
        if gain == 1.0 and not mixed:
            out = bytes(4 * total_samples)
        else:
            for left, right in buffer:
                l = int(round(max(-32768.0, min(32767.0, left * gain))))
                r = int(round(max(-32768.0, min(32767.0, right * gain))))
                out += struct.pack("<hh", l, r)
        wav.writeframes(bytes(out))
    return {"samples": total_samples, "mixed": mixed, "peak": peak}

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("scene", type=Path)
    parser.add_argument("--project", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    scene_doc = json.loads(args.scene.read_text(encoding="utf-8"))
    result = mix_scene(scene_doc, args.project, args.output)
    print("Mixed dialogue audio: " + str(args.output) +
          (" ({0} samples)".format(result["samples"])))

"""Two-pass FFmpeg loudness normalization for a scene audio track."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess

def _ffmpeg():
    exe = shutil.which("ffmpeg")
    if not exe:
        raise RuntimeError("ffmpeg is required for audio normalization")
    return exe

def measure(input_path, target=-16.0, peak=-1.5, lra=11.0):
    af = f"loudnorm=I={target}:TP={peak}:LRA={lra}:print_format=json"
    proc = subprocess.run([_ffmpeg(), "-hide_banner", "-nostats", "-i", str(input_path),
                           "-af", af, "-f", "null", "-"],
                          capture_output=True, text=True, check=False)
    if proc.returncode != 0:
        raise RuntimeError("ffmpeg loudness measurement failed: " + proc.stderr[-500:])
    start = proc.stderr.rfind("{")
    end = proc.stderr.rfind("}")
    if start < 0 or end <= start:
        raise RuntimeError("ffmpeg loudnorm did not return JSON")
    data = json.loads(proc.stderr[start:end + 1])
    if data.get("input_i") in (None, "-inf", "-infinity"):
        raise ValueError("Audio track has no measurable loudness")
    return data

def normalize(input_path, output_path, target=-16.0, peak=-1.5, lra=11.0):
    input_path = Path(input_path)
    output_path = Path(output_path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    try:
        measured = measure(input_path, target, peak, lra)
    except ValueError:
        # Silent or unmeasurable track: still produce normal 48 kHz stereo PCM.
        subprocess.run([_ffmpeg(), "-y", "-hide_banner", "-nostats", "-i", str(input_path),
                        "-ar", "48000", "-ac", "2", "-c:a", "pcm_s16le", str(output_path)],
                       capture_output=True, text=True, check=True)
        return None
    af = (f"loudnorm=I={target}:TP={peak}:LRA={lra}"
          f":measured_I={measured['input_i']}:measured_TP={measured['input_tp']}"
          f":measured_LRA={measured['input_lra']}:measured_thresh={measured['input_thresh']}"
          f":offset={measured['target_offset']}:linear=true,aresample=48000")
    proc = subprocess.run([_ffmpeg(), "-y", "-hide_banner", "-nostats", "-i", str(input_path),
                           "-af", af, "-ar", "48000", "-ac", "2", "-c:a", "pcm_s16le", str(output_path)],
                          capture_output=True, text=True, check=False)
    if proc.returncode != 0:
        raise RuntimeError("ffmpeg normalization failed: " + proc.stderr[-500:])
    return measured

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--target", type=float, default=-16.0)
    parser.add_argument("--peak", type=float, default=-1.5)
    parser.add_argument("--lra", type=float, default=11.0)
    args = parser.parse_args()
    result = normalize(args.input, args.output, args.target, args.peak, args.lra)
    print("Normalized audio: " + str(args.output) + (" (measured " + result["input_i"] + " LUFS)" if result else " (silent)"))

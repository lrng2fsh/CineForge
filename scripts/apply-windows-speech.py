"""Synthesize scene dialogue lines with local Windows SAPI voices into a story JSON.
Only local System.Speech voices are used; no network or external API is called.
"""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location("cineforge_speech", Path(__file__).with_name("synthesize-dialogue.py"))
speech = importlib.util.module_from_spec(spec)
spec.loader.exec_module(speech)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("story", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--voice-map", type=Path, default=ROOT / "config/voice_map_windows_sapi.json")
    parser.add_argument("--project", type=Path, default=ROOT / "integrations/godot/demo")
    parser.add_argument("--language", default="en")
    parser.add_argument("--dialogue-mode", default="both")
    args = parser.parse_args()
    doc = json.loads(args.story.read_text(encoding="utf-8"))
    voices = json.loads(args.voice_map.read_text(encoding="utf-8"))
    registry = speech.load_language_registry(ROOT / "config/speech_languages.json")
    speech.validate_language(registry, args.language)
    project = args.project.resolve()
    audio_dir = project / "audio" / "generated" / "speech"
    audio_dir.mkdir(parents=True, exist_ok=True)
    engine = speech.Sapi()
    appearances = doc.get("appearances", {})
    count = 0
    for scene in doc.get("scenes", []):
        fps = int(scene.get("fps", 30))
        ticks = int(scene.get("ticks", 0))
        for line in scene.get("dialogue", []):
            actor = str(line["actor"])
            text = str(line.get("text", ""))
            if not text:
                raise ValueError("Empty dialogue text for " + actor)
            appearance = appearances.get(actor, {})
            style = line.get("voice", appearance.get("voice", "neutral"))
            if style not in speech.VOICE_STYLES:
                raise ValueError("Unsupported character voice style: " + str(style))
            voice = speech.resolve_voice(voices, actor, args.language, "sapi", style)
            cue_seconds = (int(line["end"]) - int(line["begin"])) / fps
            import wave
            chosen = None
            for rate in (0, 1, 2, 3, 4, 5, 6):
                key = hashlib.sha256(json.dumps(["sapi", args.language, voice, text, rate], ensure_ascii=False).encode()).hexdigest()[:24]
                candidate = audio_dir / (key + ".wav")
                if not candidate.exists():
                    temp = audio_dir / (key + ".tmp.wav")
                    try:
                        engine.synthesize(text, voice, temp, rate)
                        speech.normalize_wav_peak(temp)
                        with wave.open(str(temp), "rb") as wav:
                            d = wav.getnframes() / wav.getframerate() if wav.getframerate() else 0.0
                        if d > 0 and d <= cue_seconds:
                            temp.replace(candidate)
                            chosen = (candidate, d)
                            break
                    finally:
                        temp.unlink(missing_ok=True)
                else:
                    with wave.open(str(candidate), "rb") as wav:
                        d = wav.getnframes() / wav.getframerate() if wav.getframerate() else 0.0
                    if d > 0 and d <= cue_seconds:
                        chosen = (candidate, d)
                        break
            if chosen is None:
                raise ValueError("Speech exceeds scheduled duration: " + actor + " (" + str(round(cue_seconds, 2)) + "s)")
            target = chosen[0]
            line["voice"] = style
            line["audio"] = "res://audio/generated/speech/" + target.name
            line["amplitudes"] = speech.amplitudes(target, fps, int(line["end"]) - int(line["begin"]))
            line["visemes"] = speech.visemes_for_text(text, int(line["end"]) - int(line["begin"]))
            count += 1
        scene["dialogue_mode"] = args.dialogue_mode
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(doc, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print("Prepared spoken dialogue: " + str(count) + " lines -> " + str(args.output))


if __name__ == "__main__":
    main()

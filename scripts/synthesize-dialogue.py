"""Prepare localized MovieIR speech assets. Python 3.10+, optional Piper or OpenAI."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import urllib.request
import wave
import math
import struct

class Piper:
    def synthesize(self, text, voice, output):
        subprocess.run(["piper", "--model", voice, "--output_file", str(output)],
                       input=text, text=True, encoding="utf-8", check=True)

class OpenAI:
    def synthesize(self, text, voice, output):
        body = json.dumps({"model":"gpt-4o-mini-tts","input":text,"voice":voice,
                           "response_format":"wav"}).encode()
        req = urllib.request.Request("https://api.openai.com/v1/audio/speech", body,
              {"Authorization":"Bearer "+os.environ["OPENAI_API_KEY"],
               "Content-Type":"application/json"})
        with urllib.request.urlopen(req, timeout=120) as response:
            output.write_bytes(response.read())

class Sapi:
    """Local Windows System.Speech provider (no network or API key)."""
    def synthesize(self, text, voice, output, rate=0):
        if not isinstance(voice, str) or not re.fullmatch(r"[A-Za-z0-9 ._()\-]+", voice):
            raise ValueError("Invalid SAPI voice name")
        rate = max(-10, min(10, int(rate)))
        out = str(output).replace("'", "''")
        script = ("Add-Type -AssemblyName System.Speech;"
                  "$s=New-Object System.Speech.Synthesis.SpeechSynthesizer;"
                  "$s.SelectVoice('" + voice + "');"
                  "$s.Rate=" + str(rate) + ";"
                  "$s.SetOutputToWaveFile('" + out + "');"
                  "$t=[Console]::In.ReadToEnd();$s.Speak($t);$s.Dispose()")
        result = subprocess.run(["powershell", "-NoProfile", "-NonInteractive", "-Command", script],
                                input=text, text=True, encoding="utf-8", capture_output=True)
        if result.returncode != 0 or not output.exists() or output.stat().st_size <= 44:
            raise RuntimeError("SAPI synthesis failed: " + (result.stderr or "").strip())

PROVIDERS = {"piper": Piper, "openai": OpenAI, "sapi": Sapi}
VOICE_STYLES = {"neutral", "clear", "deep", "whisper"}
VOICE_CONFIG_SCHEMA = "cineforge.voice-map.v1"
DIALOGUE_MODES = {"both", "audio", "bubbles", "none"}
LANGUAGE_REGISTRY_SCHEMA = "cineforge.language-registry.v1"
LANGUAGE_STATUSES = {"supported", "translation_required", "feasibility_review_required"}
VOWEL_VISEMES = {"a": 3, "e": 2, "i": 1, "o": 4, "u": 4, "y": 1}

def load_language_registry(path):
    data = json.loads(Path(path).read_text(encoding="utf-8"))
    if not isinstance(data, dict) or data.get("schema") != LANGUAGE_REGISTRY_SCHEMA:
        raise ValueError("Unsupported language registry schema")
    unexpected = set(data) - {"schema", "languages"}
    if unexpected:
        raise ValueError("Unknown language registry field: " + sorted(unexpected)[0])
    languages = data.get("languages")
    if not isinstance(languages, dict) or not languages:
        raise ValueError("Language registry languages must be a non-empty object")
    for code, entry in languages.items():
        if not isinstance(code, str) or not code or len(code) > 8:
            raise ValueError("Invalid language code in registry")
        if not isinstance(entry, dict):
            raise ValueError("Language entry must be an object: " + code)
        unknown = set(entry) - {"name", "status", "notes"}
        if unknown:
            raise ValueError("Unknown language field for " + code + ": " + sorted(unknown)[0])
        if not isinstance(entry.get("name"), str) or not entry["name"]:
            raise ValueError("Language name missing for " + code)
        if entry.get("status") not in LANGUAGE_STATUSES:
            raise ValueError("Invalid language status for " + code)
        if "notes" in entry and not isinstance(entry["notes"], str):
            raise ValueError("Language notes must be a string for " + code)
    return data

def validate_language(registry, language, allow_unverified=False):
    if not isinstance(language, str) or not language:
        raise ValueError("Language code is required")
    if registry is None:
        return
    languages = registry.get("languages", {})
    if language not in languages:
        raise ValueError("Unknown language: " + language)
    entry = languages[language]
    if entry.get("status") == "feasibility_review_required" and not allow_unverified:
        raise ValueError("Language requires feasibility review: " + language +
                         " (verify provider support and pass --allow-unverified-language)")

def resolve_voice(voices, actor, language, provider, style):
    """Resolve a character style to a provider voice, preserving actor-map compatibility."""
    if not isinstance(voices, dict):
        raise ValueError("Voice configuration must be a JSON object")
    if voices.get("schema") == VOICE_CONFIG_SCHEMA:
        unexpected = set(voices) - {"schema", "actors", "styles"}
        if unexpected:
            raise ValueError("Unknown voice configuration field: " + sorted(unexpected)[0])
        actor_voices = voices.get("actors", {})
        style_voices = voices.get("styles", {})
    else:
        # Legacy format: actor ID -> language -> provider -> voice/model.
        if "schema" in voices:
            raise ValueError("Unsupported voice configuration schema")
        actor_voices = voices
        style_voices = {}
    if not isinstance(actor_voices, dict) or not isinstance(style_voices, dict):
        raise ValueError("Voice configuration actors/styles must be JSON objects")

    def configured(table, key):
        entry = table.get(key, {})
        if not isinstance(entry, dict):
            return None
        localized = entry.get(language, {})
        if not isinstance(localized, dict):
            return None
        return localized.get(provider)

    selected = configured(style_voices, style)
    if selected:
        return selected
    selected = configured(actor_voices, actor)
    if selected:
        return selected
    raise ValueError(
        "Missing speech voice for actor " + actor + " (style " + style + ", " + language + "/" + provider + ")"
    )

def visemes_for_text(text, ticks):
    """Deterministic approximate mouth shapes 0..4 from letters for each tick."""
    letters = [ch.lower() for ch in text if ch.isalpha()]
    if not letters or ticks <= 0:
        return [0] * max(0, ticks)
    result = []
    for tick in range(ticks):
        ch = letters[min(len(letters) - 1, (tick * len(letters)) // ticks)]
        result.append(VOWEL_VISEMES.get(ch, 0))
    return result

def amplitudes(path, fps, ticks):
    with wave.open(str(path)) as wav:
        if wav.getsampwidth() != 2:
            return []
        rate = wav.getframerate()
        channels = wav.getnchannels()
        if channels not in (1, 2):
            return []
        data = wav.readframes(wav.getnframes())
    frames = [x[0] for x in struct.iter_unpack("<" + ("h" * channels), data)]
    result = []
    for tick in range(ticks):
        start = int(tick * rate / fps)
        end = min(len(frames), int((tick + 1) * rate / fps))
        chunk = frames[start:end]
        rms = math.sqrt(sum(x * x for x in chunk) / len(chunk)) / 32768 if chunk else 0
        result.append(round(min(1.0, rms * 5), 4))
    return result

def normalize_wav_peak(path, target_peak=0.85):
    with wave.open(str(path), "rb") as wav:
        params = wav.getparams()
        data = wav.readframes(wav.getnframes())
    if params.sampwidth != 2 or not data:
        return False
    values = [x[0] for x in struct.iter_unpack("<h", data)]
    peak = max(abs(v) for v in values)
    if peak == 0:
        return False
    gain = (target_peak * 32767.0) / peak
    out = bytearray()
    for sample in values:
        scaled = int(round(max(-32768.0, min(32767.0, sample * gain))))
        out += struct.pack("<h", scaled)
    with wave.open(str(path), "wb") as wav:
        wav.setnchannels(params.nchannels)
        wav.setsampwidth(params.sampwidth)
        wav.setframerate(params.framerate)
        wav.writeframes(bytes(out))
    return True

def prepare(source, output, language, provider, voices, *, registry=None,
            allow_unverified_language=False, dialogue_mode="both", normalize_audio=True):
    validate_language(registry, language, allow_unverified_language)
    if dialogue_mode not in DIALOGUE_MODES:
        raise ValueError("Unsupported dialogue mode: " + str(dialogue_mode))
    doc = json.loads(source.read_text(encoding="utf-8"))
    if provider not in PROVIDERS:
        raise ValueError("Unknown speech provider")
    appearances = doc.get("appearances", {})
    if not isinstance(appearances, dict):
        raise ValueError("appearances must be a JSON object")
    engine = PROVIDERS[provider]()
    audio = output.parent / "audio"
    audio.mkdir(parents=True, exist_ok=True)
    for line in doc.get("dialogue", []):
        localized = line.get("translations", {})
        if language in localized:
            line["text"] = localized[language]
        elif language != doc.get("language", "en"):
            raise ValueError("Missing translation for "+language)
        actor = line["actor"]
        appearance = appearances.get(actor, {})
        if not isinstance(appearance, dict):
            raise ValueError("Appearance for " + actor + " must be an object")
        style = line.get("voice", appearance.get("voice", "neutral"))
        if not isinstance(style, str) or style not in VOICE_STYLES:
            raise ValueError("Unsupported character voice style: " + str(style))
        voice = resolve_voice(voices, actor, language, provider, style)
        line["voice"] = style
        key = hashlib.sha256(json.dumps([provider, language, voice, line["text"]], ensure_ascii=False).encode()).hexdigest()[:24]
        target = audio / (key+".wav")
        if not target.exists():
            temp = audio / (key+".tmp.wav")
            try:
                engine.synthesize(line["text"], voice, temp)
                with wave.open(str(temp)) as wav:
                    if wav.getnframes() == 0:
                        raise ValueError("Empty speech")
                if normalize_audio:
                    normalize_wav_peak(temp)
                temp.replace(target)
            finally:
                temp.unlink(missing_ok=True)
        with wave.open(str(target)) as wav:
            duration = wav.getnframes()/wav.getframerate()
        if duration > (line["end"]-line["begin"])/doc["fps"]:
            raise ValueError("Speech exceeds scheduled duration: "+line["actor"])
        line["audio"] = "res://audio/"+target.name
        line["amplitudes"] = amplitudes(target, doc["fps"], line["end"]-line["begin"])
        line["visemes"] = visemes_for_text(line["text"], line["end"]-line["begin"])
    doc["language"] = language
    doc["dialogue_mode"] = dialogue_mode
    output.write_text(json.dumps(doc, ensure_ascii=False, indent=2), encoding="utf-8")

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("source", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("--language", required=True)
    p.add_argument("--provider", choices=PROVIDERS, required=True)
    p.add_argument("--voices", type=Path, required=True)
    p.add_argument("--language-registry", type=Path,
                   default=Path(__file__).resolve().parent.parent / "config" / "speech_languages.json")
    p.add_argument("--allow-unverified-language", action="store_true")
    p.add_argument("--dialogue-mode", choices=sorted(DIALOGUE_MODES), default="both")
    p.add_argument("--no-normalize", action="store_true")
    a = p.parse_args()
    prepare(a.source, a.output, a.language, a.provider,
            json.loads(a.voices.read_text(encoding="utf-8")),
            registry=load_language_registry(a.language_registry),
            allow_unverified_language=a.allow_unverified_language,
            dialogue_mode=a.dialogue_mode, normalize_audio=not a.no_normalize)

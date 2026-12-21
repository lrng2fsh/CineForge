"""Prepare localized MovieIR speech assets. Python 3.10+, optional Piper or OpenAI."""
import argparse
import hashlib
import json
import os
from pathlib import Path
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

PROVIDERS = {"piper": Piper, "openai": OpenAI}
VOICE_STYLES = {"neutral", "clear", "deep", "whisper"}
VOICE_CONFIG_SCHEMA = "cineforge.voice-map.v1"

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

def amplitudes(path, fps, ticks):
    with wave.open(str(path)) as wav:
        if wav.getsampwidth() != 2:
            return []
        rate = wav.getframerate()
        channels = wav.getnchannels()
        data = wav.readframes(wav.getnframes())
    samples = [x[0] for x in struct.iter_unpack("<h", data)]
    result = []
    for tick in range(ticks):
        chunk = samples[int(tick*rate/fps)*channels:int((tick+1)*rate/fps)*channels]
        rms = math.sqrt(sum(x*x for x in chunk)/len(chunk))/32768 if chunk else 0
        result.append(round(min(1.0, rms*5), 4))
    return result

def prepare(source, output, language, provider, voices):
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
                temp.replace(target)
            finally:
                temp.unlink(missing_ok=True)
        with wave.open(str(target)) as wav:
            duration = wav.getnframes()/wav.getframerate()
        if duration > (line["end"]-line["begin"])/doc["fps"]:
            raise ValueError("Speech exceeds scheduled duration: "+line["actor"])
        line["audio"] = "res://audio/"+target.name
        line["amplitudes"] = amplitudes(target, doc["fps"], line["end"]-line["begin"])
    doc["language"] = language
    doc["dialogue_mode"] = "both"
    output.write_text(json.dumps(doc, ensure_ascii=False, indent=2), encoding="utf-8")

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("source", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("--language", required=True)
    p.add_argument("--provider", choices=PROVIDERS, required=True)
    p.add_argument("--voices", type=Path, required=True)
    a = p.parse_args()
    prepare(a.source, a.output, a.language, a.provider, json.loads(a.voices.read_text(encoding="utf-8")))

import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
import wave


SCRIPT = Path(__file__).resolve().parents[1] / "scripts" / "synthesize-dialogue.py"
SPEC = importlib.util.spec_from_file_location("synthesize_dialogue", SCRIPT)
speech = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(speech)


class FakeProvider:
    def __init__(self):
        self.voices = []

    def synthesize(self, text, voice, output):
        self.voices.append(voice)
        with wave.open(str(output), "wb") as wav:
            wav.setnchannels(1)
            wav.setsampwidth(2)
            wav.setframerate(16000)
            wav.writeframes(b"\x10\x00" * 1600)


class SpeechVoiceRoutingTests(unittest.TestCase):
    def setUp(self):
        self.fake = FakeProvider()
        self.original_providers = speech.PROVIDERS
        speech.PROVIDERS = {"piper": lambda: self.fake}
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.source = self.root / "source.json"
        self.output = self.root / "godot" / "movie.json"
        self.output.parent.mkdir()
        self.source.write_text(json.dumps({
            "fps": 30,
            "ticks": 30,
            "language": "en",
            "appearances": {"kael": {"voice": "deep"}},
            "dialogue": [{"actor": "kael", "begin": 0, "end": 15, "text": "Hello."}],
        }), encoding="utf-8")

    def tearDown(self):
        speech.PROVIDERS = self.original_providers
        self.temp.cleanup()

    def test_character_style_routes_to_provider_voice_and_is_handed_off(self):
        voices = {
            "schema": "cineforge.voice-map.v1",
            "actors": {"kael": {"en": {"piper": "actor-specific.onnx"}}},
            "styles": {"deep": {"en": {"piper": "deep-style.onnx"}}},
        }
        speech.prepare(self.source, self.output, "en", "piper", voices)

        result = json.loads(self.output.read_text(encoding="utf-8"))
        line = result["dialogue"][0]
        self.assertEqual(self.fake.voices, ["deep-style.onnx"])
        self.assertEqual(line["voice"], "deep")
        self.assertTrue(line["audio"].startswith("res://audio/"))
        self.assertEqual(len(line["amplitudes"]), 15)

    def test_legacy_actor_voice_map_remains_a_fallback(self):
        voices = {"kael": {"en": {"piper": "legacy-kael.onnx"}}}
        speech.prepare(self.source, self.output, "en", "piper", voices)

        result = json.loads(self.output.read_text(encoding="utf-8"))
        self.assertEqual(self.fake.voices, ["legacy-kael.onnx"])
        self.assertEqual(result["dialogue"][0]["voice"], "deep")

    def test_legacy_actor_named_styles_does_not_collide_with_new_schema(self):
        source = json.loads(self.source.read_text(encoding="utf-8"))
        source["appearances"] = {"styles": {"voice": "deep"}}
        source["dialogue"][0]["actor"] = "styles"
        self.source.write_text(json.dumps(source), encoding="utf-8")
        speech.prepare(self.source, self.output, "en", "piper", {
            "styles": {"en": {"piper": "legacy-styles.onnx"}}
        })

        result = json.loads(self.output.read_text(encoding="utf-8"))
        self.assertEqual(self.fake.voices, ["legacy-styles.onnx"])
        self.assertEqual(result["dialogue"][0]["actor"], "styles")

    def test_dialogue_line_style_overrides_character_default(self):
        source = json.loads(self.source.read_text(encoding="utf-8"))
        source["dialogue"][0]["voice"] = "clear"
        self.source.write_text(json.dumps(source), encoding="utf-8")
        voices = {"schema": "cineforge.voice-map.v1", "styles": {
            "clear": {"en": {"piper": "clear-style.onnx"}},
            "deep": {"en": {"piper": "deep-style.onnx"}},
        }}

        speech.prepare(self.source, self.output, "en", "piper", voices)

        result = json.loads(self.output.read_text(encoding="utf-8"))
        self.assertEqual(self.fake.voices, ["clear-style.onnx"])
        self.assertEqual(result["dialogue"][0]["voice"], "clear")

    def test_missing_style_and_actor_route_fails_before_synthesis(self):
        with self.assertRaisesRegex(ValueError, "Missing speech voice.*deep"):
            speech.prepare(self.source, self.output, "en", "piper", {
                "schema": "cineforge.voice-map.v1", "styles": {}, "actors": {}
            })
        self.assertEqual(self.fake.voices, [])

    def test_invalid_dialogue_style_fails_before_synthesis(self):
        source = json.loads(self.source.read_text(encoding="utf-8"))
        source["dialogue"][0]["voice"] = "robot"
        self.source.write_text(json.dumps(source), encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "Unsupported character voice style"):
            speech.prepare(self.source, self.output, "en", "piper", {
                "schema": "cineforge.voice-map.v1", "styles": {}
            })
        self.assertEqual(self.fake.voices, [])

    def test_unknown_voice_schema_fields_are_rejected(self):
        with self.assertRaisesRegex(ValueError, "Unknown voice configuration field: extra"):
            speech.prepare(self.source, self.output, "en", "piper", {
                "schema": "cineforge.voice-map.v1", "styles": {}, "extra": True
            })
        self.assertEqual(self.fake.voices, [])


if __name__ == "__main__":
    unittest.main()

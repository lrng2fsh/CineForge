import importlib.util
import json
import math
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import wave

ROOT = Path(__file__).resolve().parents[1]

def load_module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module

mixer = load_module("mix_dialogue_audio", ROOT / "scripts" / "mix-dialogue-audio.py")
generator = load_module("generate_audio_assets", ROOT / "scripts" / "generate-audio-assets.py")
normalizer = load_module("normalize_audio", ROOT / "scripts" / "normalize-audio.py")

def write_tone(path, seconds=0.2, rate=16000, amplitude=3000):
    path.parent.mkdir(parents=True, exist_ok=True)
    count = int(seconds * rate)
    with wave.open(str(path), "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(rate)
        wav.writeframes(b"".join(struct.pack("<h", amplitude) for _ in range(count)))

class AudioMixTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.project = self.root / "demo"
        write_tone(self.project / "audio" / "voice.wav")

    def tearDown(self):
        self.temp.cleanup()

    def scene(self, **updates):
        doc = {
            "fps": 30, "ticks": 24, "dialogue": [
                {"actor": "a", "begin": 6, "end": 18, "text": "Hi", "audio": "res://audio/voice.wav"}
            ]
        }
        doc.update(updates)
        return doc

    def test_music_loops_and_sfx_events_mix(self):
        write_tone(self.project / "audio" / "music.wav", seconds=0.1, rate=16000, amplitude=2000)
        write_tone(self.project / "audio" / "hit.wav", seconds=0.05, rate=16000, amplitude=4000)
        scene = self.scene(dialogue=[], music="res://audio/music.wav",
                           sfx=[{"tick": 12, "audio": "res://audio/hit.wav"}])
        out = self.root / "music.wav"
        result = mixer.mix_scene(scene, self.project, out)
        self.assertTrue(result["mixed"])
        with wave.open(str(out), "rb") as wav:
            samples = list(struct.iter_unpack("<hh", wav.readframes(wav.getnframes())))
        self.assertGreater(max(abs(x) for pair in samples[:2400] for x in pair), 1000)
        before = samples[0:int(round(11 * 48000 / 30))]
        self.assertGreater(max(abs(x) for pair in before for x in pair), 0)
        self.assertGreater(max(abs(x) for pair in samples[:4800] for x in pair), 1000)

    def test_music_and_sfx_paths_and_bounds_reject(self):
        with self.assertRaisesRegex(ValueError, "Unsafe dialogue audio path"):
            mixer.mix_scene(self.scene(dialogue=[], music="res://audio/../secret.wav"), self.project, self.root / "bad.wav")
        with self.assertRaisesRegex(ValueError, "Invalid sfx event"):
            mixer.mix_scene(self.scene(dialogue=[], sfx=[{"tick": 99, "audio": "res://audio/voice.wav"}]), self.project, self.root / "bad.wav")
        with self.assertRaisesRegex(ValueError, "Invalid sfx event"):
            mixer.mix_scene(self.scene(dialogue=[], sfx=[{"tick": 1, "audio": "res://audio/voice.wav", "extra": 1}]), self.project, self.root / "bad.wav")

    def test_mix_resamples_places_and_normalizes_dialogue(self):
        out = self.root / "mixed.wav"
        result = mixer.mix_scene(self.scene(), self.project, out)
        self.assertTrue(result["mixed"])
        with wave.open(str(out), "rb") as wav:
            self.assertEqual(wav.getframerate(), 48000)
            self.assertEqual(wav.getnchannels(), 2)
            self.assertEqual(wav.getsampwidth(), 2)
            count = wav.getnframes()
            self.assertEqual(count, int(round(25 * 48000 / 30)))
            samples = list(struct.iter_unpack("<hh", wav.readframes(count)))
        self.assertEqual(samples[:4800], [(0, 0)] * 4800)
        window = samples[9600:20000]
        self.assertGreater(max(abs(x) for pair in window for x in pair), 0.9 * 32767)
        self.assertEqual(samples[-1000:], [(0, 0)] * 1000)
        first = out.read_bytes()
        mixer.mix_scene(self.scene(), self.project, out)
        self.assertEqual(first, out.read_bytes())

    def test_silent_scene_produces_zero_track(self):
        out = self.root / "silent.wav"
        result = mixer.mix_scene(self.scene(dialogue=[]), self.project, out)
        self.assertFalse(result["mixed"])
        with wave.open(str(out), "rb") as wav:
            data = wav.readframes(wav.getnframes())
        self.assertEqual(set(data), {0})

    def test_unsafe_or_missing_audio_rejects(self):
        with self.assertRaisesRegex(ValueError, "Unsafe dialogue audio path"):
            mixer.mix_scene(self.scene(dialogue=[{"actor": "a", "begin": 0, "end": 10, "audio": "res://audio/../voice.wav"}]), self.project, self.root / "bad.wav")
        with self.assertRaisesRegex(ValueError, "not found"):
            mixer.mix_scene(self.scene(dialogue=[{"actor": "a", "begin": 0, "end": 10, "audio": "res://audio/missing.wav"}]), self.project, self.root / "bad.wav")
        with self.assertRaisesRegex(ValueError, "Invalid dialogue cue bounds"):
            mixer.mix_scene(self.scene(dialogue=[{"actor": "a", "begin": 0, "end": 30, "audio": "res://audio/voice.wav"}]), self.project, self.root / "bad.wav")

    def test_cli_mixes_scene(self):
        scene_path = self.root / "scene.json"
        out = self.root / "cli.wav"
        scene_path.write_text(json.dumps(self.scene()), encoding="utf-8")
        result = subprocess.run([sys.executable, str(ROOT / "scripts" / "mix-dialogue-audio.py"), str(scene_path),
                                 "--project", str(self.project), "--output", str(out)],
                                capture_output=True, text=True, check=False)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(out.is_file())
        self.assertIn("Mixed dialogue audio", result.stdout)

class AudioAssetProvenanceTests(unittest.TestCase):
    def test_generation_is_deterministic_and_verified(self):
        with tempfile.TemporaryDirectory() as temp:
            first = Path(temp) / "first"
            second = Path(temp) / "second"
            manifest_a = generator.generate_assets(first, seed=42)
            manifest_b = generator.generate_assets(second, seed=42)
            self.assertEqual(manifest_a, manifest_b)
            for asset in manifest_a["assets"]:
                self.assertEqual((first / asset["path"]).read_bytes(), (second / asset["path"]).read_bytes())
            generator.verify_assets(first)
            (first / "chime.wav").write_bytes(b"tampered")
            with self.assertRaisesRegex(ValueError, "hash mismatch"):
                generator.verify_assets(first)

    def test_checked_in_assets_and_seed_variation(self):
        manifest = generator.verify_assets(ROOT / "integrations" / "godot" / "demo" / "audio" / "generated")
        self.assertEqual(manifest["license"], "CC0-1.0")
        self.assertEqual(len(manifest["assets"]), 3)
        with tempfile.TemporaryDirectory() as temp:
            other = generator.generate_assets(Path(temp), seed=43)
            self.assertEqual(manifest["assets"][0]["sha256"], other["assets"][0]["sha256"])
            self.assertNotEqual(manifest["assets"][1]["sha256"], other["assets"][1]["sha256"])

class AudioNormalizationTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which("ffmpeg"), "ffmpeg is required")
    def test_two_pass_normalization_hits_loudness_and_peak_targets(self):
        with tempfile.TemporaryDirectory() as temp:
            source = Path(temp) / "tone.wav"
            output = Path(temp) / "normalized.wav"
            rate = 16000
            with wave.open(str(source), "wb") as wav:
                wav.setnchannels(1)
                wav.setsampwidth(2)
                wav.setframerate(rate)
                wav.writeframes(b"".join(struct.pack("<h", int(5000 * math.sin(2 * math.pi * 220 * i / rate)))
                                         for i in range(int(1.5 * rate))))
            measured = normalizer.normalize(source, output)
            self.assertIsNotNone(measured)
            with wave.open(str(output), "rb") as wav:
                self.assertEqual(wav.getframerate(), 48000)
                self.assertEqual(wav.getnchannels(), 2)
            result = normalizer.measure(output)
            self.assertLess(abs(float(result["input_i"]) + 16.0), 1.5)
            self.assertLessEqual(float(result["input_tp"]), -1.0)

    @unittest.skipUnless(shutil.which("ffmpeg"), "ffmpeg is required")
    def test_silent_track_normalizes_to_silence(self):
        with tempfile.TemporaryDirectory() as temp:
            source = Path(temp) / "silent.wav"
            output = Path(temp) / "normalized.wav"
            with wave.open(str(source), "wb") as wav:
                wav.setnchannels(1)
                wav.setsampwidth(2)
                wav.setframerate(16000)
                wav.writeframes(b"\x00\x00" * 16000)
            self.assertIsNone(normalizer.normalize(source, output))
            with wave.open(str(output), "rb") as wav:
                self.assertEqual(wav.getframerate(), 48000)
                self.assertEqual(wav.getnchannels(), 2)
                self.assertEqual(set(wav.readframes(wav.getnframes())), {0})

if __name__ == "__main__":
    unittest.main()

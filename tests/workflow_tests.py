import json
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
LIB = ROOT / "library"
CHALLENGE = ROOT / "benchmarks" / "challenge-20.json"


def load(path):
    return json.loads(path.read_text(encoding="utf-8"))


class LibraryTests(unittest.TestCase):
    def test_character_library(self):
        data = load(LIB / "characters.json")
        self.assertEqual(data["schema"], "cineforge.library.characters.v1")
        chars = data["characters"]
        self.assertGreaterEqual(len(chars), 7)
        roles = {"hero", "zombie", "villager", "guardian", "messenger", "warrior", "explorer"}
        for name, recipe in chars.items():
            self.assertRegex(name, r"^[a-z0-9_]+$")
            self.assertIn(recipe["role"], roles)
            for color_key in ("skin", "shirt", "pants", "hair"):
                color = recipe[color_key]
                self.assertEqual(len(color), 3)
                self.assertTrue(all(isinstance(v, (int, float)) and 0 <= v <= 1 for v in color))
            self.assertGreaterEqual(recipe["height"], 0.5)
            self.assertLessEqual(recipe["height"], 2.6)
            for accessory in recipe.get("accessories", []):
                self.assertIn(accessory, {"hat", "scarf", "backpack", "shoulder_pads"})

    def test_world_library(self):
        data = load(LIB / "worlds.json")
        self.assertEqual(data["schema"], "cineforge.library.worlds.v1")
        worlds = data["worlds"]
        self.assertGreaterEqual(len(worlds), 8)
        for name, preset in worlds.items():
            self.assertIn(preset["biome"], {"forest", "village", "mountain", "river", "desert", "interior"})
            self.assertIn(preset["time"], {"day", "dawn", "dusk", "night"})
            self.assertIn(preset["weather"], {"clear", "rain", "snow"})
            self.assertIsInstance(preset["fog"], bool)
            self.assertGreaterEqual(preset["seed"], 0)
            self.assertTrue(preset["label"])

    def test_style_library(self):
        data = load(LIB / "styles.json")
        self.assertEqual(data["schema"], "cineforge.library.styles.v1")
        styles = data["styles"]
        self.assertEqual(set(styles), {"voxel", "lowpoly", "cartoon", "anime"})
        self.assertTrue(styles["voxel"]["default"])
        for key in ("lowpoly", "cartoon", "anime"):
            self.assertFalse(styles[key]["default"])
        for style in styles.values():
            self.assertTrue((ROOT / style["provider"]).is_file())
            self.assertTrue(style["label"] and style["description"])
        self.assertTrue((ROOT / "integrations" / "godot" / "demo" / "anime_toon.gdshader").is_file())

    def test_audio_library(self):
        data = load(LIB / "audio.json")
        self.assertEqual(data["schema"], "cineforge.library.audio.v1")
        presets = data["presets"]
        self.assertEqual(set(presets), {"adventure", "ambient", "silent"})
        project = ROOT / "integrations" / "godot" / "demo"
        for preset in presets.values():
            for key in ("music", "scene_start", "step"):
                value = preset.get(key)
                if value:
                    self.assertTrue(value.startswith("res://audio/"))
                    self.assertTrue((project / value[len("res://"):]).is_file())
            self.assertTrue(preset["label"])


class ChallengeTests(unittest.TestCase):
    def test_twenty_one_minute_challenge_cases(self):
        data = load(CHALLENGE)
        self.assertEqual(data["schema"], "cineforge.challenge.v1")
        self.assertEqual(data["duration_seconds"], 60)
        self.assertEqual(data["fps"], 30)
        cases = data["cases"]
        self.assertEqual(len(cases), 20)
        ids = [case["id"] for case in cases]
        self.assertEqual(len(ids), len(set(ids)))
        for case in cases:
            self.assertTrue(case["title"] and case["category"])
            self.assertTrue(case["prompt"])
            self.assertLessEqual(len(case["prompt"]), 16000)
            self.assertEqual(case["duration_seconds"], 60)
            expected = case["expected"]
            self.assertEqual(expected["total_frames"], 1800)
            self.assertGreaterEqual(expected["min_scenes"], 1)
            self.assertGreaterEqual(expected["min_actors"], 1)
            self.assertIsInstance(expected["dialogue"], bool)
            self.assertIsInstance(expected["objects"], bool)
            styles = case.get("styles", ["voxel"])
            self.assertTrue(styles)
            self.assertTrue(set(styles) <= {"voxel", "lowpoly", "cartoon"})

    def test_two_style_variant_case(self):
        data = load(CHALLENGE)
        multi = [case for case in data["cases"] if len(case.get("styles", ["voxel"])) > 1]
        self.assertEqual(len(multi), 1)
        self.assertEqual(set(multi[0]["styles"]), {"voxel", "cartoon"})

    def test_environment_showcase(self):
        data = load(ROOT / "examples" / "environment-showcase.json")
        self.assertEqual(data["schema"], "cineforge.story.v1")
        styles = [scene.get("visual_style") for scene in data["scenes"]]
        self.assertEqual(styles, ["voxel", "lowpoly", "cartoon"])
        self.assertTrue((ROOT / "integrations" / "godot" / "demo" / "environment_fx.gd").is_file())


if __name__ == "__main__":
    unittest.main()

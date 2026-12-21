#pragma once
#include "assets.hpp"
#include "capabilities.hpp"
#include "objects.hpp"
#include "stage.hpp"
#include "story.hpp"
#include "director.hpp"
#include <map>
#include <string_view>

namespace cineforge {
struct TextScene {
 MovieIR movie;
 std::string location="forest";
 WorldRecipe world;
 std::vector<ActionIR> actions;
 std::vector<ObjectIR> objects;
 std::vector<ObjectEvent> object_events;
 struct Line { DialogueCue cue; std::string text; };
 std::vector<Line> dialogue;
};
struct TextStory {
 std::vector<TextScene> scenes;
 std::map<std::string,CharacterRecipe> appearances;
};
TextStory plan_text(std::string_view prompt, unsigned duration_seconds);
std::string story_json(const TextStory& story);
std::string normalize_action_script(std::string_view input);
}

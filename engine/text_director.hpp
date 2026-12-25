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
 struct Creature { std::string id; Vec3 position; Color color; };
 std::vector<Creature> creatures;
 struct CreatureAction { std::string asset,kind; unsigned begin=0,end=0; bool has_destination=false; Vec3 destination{0,0,0}; std::string target; };
 std::vector<CreatureAction> creature_actions;
};
struct TextStory {
 std::vector<TextScene> scenes;
 std::map<std::string,CharacterRecipe> appearances;
};
TextStory plan_text(std::string_view prompt, unsigned duration_seconds);
std::string story_json(const TextStory& story);
std::string normalize_action_script(std::string_view input);
}

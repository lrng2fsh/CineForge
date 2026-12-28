"""Carry actor/equipment/creature/object state from a rendered chapter to the next."""
import argparse
import json
from pathlib import Path


def end_state(resolved):
    scenes = resolved.get("scenes", [])
    if not scenes:
        raise ValueError("Previous story has no scenes")
    last = scenes[-1]
    location = last.get("location", "")
    actors = {}
    for actor in last.get("actors", []):
        actor_id = actor.get("id")
        if not actor_id:
            continue
        actors[actor_id] = {
            "position": actor.get("start", [0, 0, 0]),
            "sword": bool(actor.get("sword", False)),
            "downed": bool(actor.get("downed", False)),
        }
    for action in last.get("actions", []):
        actor_id = action.get("actor")
        if actor_id not in actors:
            continue
        kind = action.get("kind")
        if kind in ("move", "run"):
            actors[actor_id]["position"] = action.get("destination", actors[actor_id]["position"])
        elif kind == "fall":
            actors[actor_id]["downed"] = True
        elif kind == "recover":
            actors[actor_id]["downed"] = False
        elif kind == "draw_sword":
            actors[actor_id]["sword"] = True
    dragons = {}
    for asset in last.get("set_assets", []):
        if asset.get("kind") == "dragon" and asset.get("id"):
            dragons[asset["id"]] = {"position": asset.get("position", [0, 0, 0])}
    for action in last.get("creature_actions", []):
        asset_id = action.get("asset")
        if asset_id in dragons and action.get("kind") == "move" and action.get("destination"):
            dragons[asset_id]["position"] = action["destination"]
    objects = {}
    for obj in last.get("objects", []):
        objects[obj["id"]] = {
            "position": obj.get("position", [0, 0, 0]),
            "owner": obj.get("owner", ""),
        }
    for event in last.get("object_events", []):
        object_id = event.get("object")
        if object_id not in objects:
            continue
        kind = event.get("kind")
        if kind in ("pickup", "exchange"):
            objects[object_id]["owner"] = event.get("actor", objects[object_id]["owner"])
        elif kind == "drop":
            objects[object_id]["owner"] = ""
    return {"location": location, "actors": actors, "dragons": dragons, "objects": objects}


def apply_state(chapter, state):
    scenes = chapter.get("scenes", [])
    if not scenes:
        raise ValueError("Chapter has no scenes")
    first = scenes[0]
    same_location = first.get("location", "") == state["location"]
    for actor in first.get("actors", []):
        carried = state["actors"].get(actor.get("id"))
        if not carried:
            continue
        if same_location:
            actor["start"] = carried["position"]
        if carried["sword"]:
            actor["sword"] = True
        if carried["downed"]:
            actor["downed"] = True
    if same_location:
        for asset in first.get("set_assets", []):
            carried = state["dragons"].get(asset.get("id"))
            if carried:
                asset["position"] = carried["position"]
        for obj in first.get("objects", []):
            carried = state["objects"].get(obj.get("id"))
            if not carried:
                continue
            obj["position"] = carried["position"]
            if carried["owner"]:
                obj["owner"] = carried["owner"]
            else:
                obj.pop("owner", None)
    downed_ids = [actor.get("id") for actor in first.get("actors", [])
                  if actor.get("downed") and actor.get("id") in state["actors"]]
    if downed_ids:
        ticks = int(first.get("ticks", 0))
        shift = max(1, min(24, ticks))
        for key in ("actions", "dialogue", "creature_actions", "fades"):
            for item in first.get(key, []):
                if "begin" in item:
                    item["begin"] = int(item["begin"]) + shift
                if "end" in item:
                    item["end"] = int(item["end"]) + shift
        for item in first.get("object_events", []):
            if "tick" in item:
                item["tick"] = int(item["tick"]) + shift
        for item in first.get("sfx", []):
            if "tick" in item:
                item["tick"] = int(item["tick"]) + shift
        new_actions = []
        for actor_id in downed_ids:
            new_actions.append({"kind": "recover", "actor": actor_id, "begin": 0, "end": shift, "destination": [0, 0, 0]})
        first.setdefault("actions", [])[:] = new_actions + first["actions"]
        first["ticks"] = ticks + shift
    return chapter


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--previous", type=Path, required=True)
    parser.add_argument("--chapter", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    previous = json.loads(args.previous.read_text(encoding="utf-8"))
    chapter = json.loads(args.chapter.read_text(encoding="utf-8"))
    state = end_state(previous)
    result = apply_state(chapter, state)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print("Carried chapter state from " + str(args.previous) + " -> " + str(args.output))


if __name__ == "__main__":
    main()

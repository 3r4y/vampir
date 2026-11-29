#ifndef VAMPIR_FEATURE_WORLD_H_
#define VAMPIR_FEATURE_WORLD_H_

#include <memory>
#include <string>
#include <vector>

#include "sdk/unreal.h"

namespace feature {

struct Bone {
  sdk::Vector world;
  int parent = -1;
};

enum class ActorKind { kPlayer, kNpc, kPet, kMount };

struct ActorView {
  sdk::Vector location;
  sdk::Vector box_origin;
  sdk::Vector box_extent;
  bool bounds_valid = false;
  std::vector<Bone> bones;
  std::string name;
  ActorKind kind = ActorKind::kNpc;
  bool in_combat = false;
};

struct Snapshot {
  sdk::Vector eye;
  sdk::Rotator look;
  float fov = 0.0f;
  bool valid = false;
  std::vector<ActorView> actors;
  int actor_count = 0;
};

// One snapshot of the level: camera, pawns, boxes, skeletons. Runs on the
// overlay thread; ProcessEvent dispatches on whichever thread calls it.
void Capture();

std::shared_ptr<const Snapshot> Latest();

// Set after a skin swap so CaptureActors skips bones for one frame while the
// engine rebuilds the mesh component's pose.
void SkipBonesOneFrame();

}  // namespace feature

#endif  // VAMPIR_FEATURE_WORLD_H_

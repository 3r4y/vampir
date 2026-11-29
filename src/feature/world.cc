#include "feature/world.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <mutex>
#include <unordered_map>

#include "SDK/NnFramework_classes.hpp"
#include "core/config.h"
#include "core/log.h"
#include "sdk/offsets.h"

namespace feature {
namespace {

using Clock = std::chrono::steady_clock;

std::mutex g_mutex;
std::shared_ptr<const Snapshot> g_latest;
bool g_skip_bones = false;

// SDK/Engine_parameters.hpp Actor_GetActorBounds. The two bools are padded to
// eight bytes each because the vectors between them are doubles.
struct GetActorBoundsParams {
  bool only_colliding = false;
  uint8_t pad0[7] = {};
  sdk::Vector origin;
  sdk::Vector extent;
  bool include_children = true;
  uint8_t pad1[7] = {};
};

// Classes and functions resolved once; every one costs a GObjects walk.
struct Functions {
  sdk::Object actor_bounds = nullptr;
  sdk::Object pawn_class = nullptr;
  sdk::Object player_class = nullptr;
  sdk::Object pet_class = nullptr;
  sdk::Object mount_class = nullptr;
  sdk::Object character_class = nullptr;
  bool ready = false;
};

const Functions& Api() {
  static Functions api;
  if (!api.ready) {
    api.actor_bounds = sdk::FindFunction("Actor", "GetActorBounds");
    api.pawn_class = sdk::FindClass("Pawn");
    api.player_class = sdk::FindClass("NnCharacterPC");
    api.pet_class = sdk::FindClass("NnPet");
    api.mount_class = sdk::FindClass("NnVehicle");
    api.character_class = sdk::FindClass("CHARACTER");
    api.ready = api.pawn_class != nullptr;
    core::Log("world: api ready=%d bounds=%p pawn=%p", static_cast<int>(api.ready),
              api.actor_bounds, api.pawn_class);
  }
  return api;
}

// Bone names and parent indices per mesh asset. Two engine calls per bone to
// build, so it is done once and the frame cost drops to one transform each.
struct Topology {
  std::vector<SDK::FName> names;
  std::vector<int> parents;
  std::unordered_map<uint64_t, int> name_to_index;
  int count = 0;
  bool complete = false;
  bool rejected = false;
};

std::unordered_map<sdk::Object, Topology>& Topologies() {
  static std::unordered_map<sdk::Object, Topology> cache;
  return cache;
}

uint64_t NameKey(const SDK::FName& name) {
  return (static_cast<uint64_t>(name.Number) << 32) |
         static_cast<uint32_t>(name.ComparisonIndex);
}

// Resumes where the last frame stopped and returns nullptr while incomplete,
// so a 200 bone skeleton never blocks a frame to build its table.
const Topology* BuildTopology(SDK::USkeletalMeshComponent* component,
                              Clock::time_point deadline) {
  auto* asset = component->GetSkeletalMeshAsset();
  if (!sdk::Live(asset)) return nullptr;

  auto [entry, inserted] = Topologies().try_emplace(static_cast<sdk::Object>(asset));
  Topology& topo = entry->second;
  if (topo.rejected) return nullptr;
  if (topo.complete) return &topo;

  if (inserted) {
    topo.count = component->GetNumBones();
    if (topo.count <= 0 || topo.count > 1024) {
      topo.rejected = true;
      return nullptr;
    }
    topo.names.reserve(topo.count);
  }

  while (static_cast<int>(topo.names.size()) < topo.count) {
    if (Clock::now() >= deadline) return nullptr;
    const int index = static_cast<int>(topo.names.size());
    const auto name = component->GetBoneName(index);
    topo.names.push_back(name);
    topo.name_to_index.emplace(NameKey(name), index);
  }

  if (topo.parents.empty()) {
    topo.parents.reserve(topo.count);
    for (int i = 0; i < topo.count; ++i) {
      if (Clock::now() >= deadline) return nullptr;
      const auto parent = component->GetParentBone(topo.names[i]);
      const auto found = topo.name_to_index.find(NameKey(parent));
      const int parent_index =
          !parent.IsNone() && found != topo.name_to_index.end() ? found->second : -1;
      // A parent at or after its child means the table is not the one this
      // skeleton uses, and drawing it would loop.
      if (parent_index >= i) {
        topo.rejected = true;
        return nullptr;
      }
      topo.parents.push_back(parent_index);
    }
  }

  topo.complete = true;
  topo.name_to_index.clear();
  core::Log("world: topology %p, %d bones", asset, topo.count);
  return &topo;
}

ActorKind Classify(sdk::Object pawn) {
  const Functions& api = Api();
  if (sdk::IsA(pawn, api.pet_class)) return ActorKind::kPet;
  if (sdk::IsA(pawn, api.mount_class)) return ActorKind::kMount;
  if (sdk::IsA(pawn, api.player_class)) return ActorKind::kPlayer;
  return ActorKind::kNpc;
}

bool Finite(const sdk::Vector& v) {
  return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

// Rejects points behind the camera and inside a narrow cone around it, where
// projection divides by a near-zero depth and throws the result off screen.
bool InFront(const sdk::Vector& eye, const sdk::Rotator& look, const sdk::Vector& point) {
  constexpr double kDeg2Rad = 3.14159265358979323846 / 180.0;
  const double pitch = look.pitch * kDeg2Rad;
  const double yaw = look.yaw * kDeg2Rad;
  const double dx = point.x - eye.x;
  const double dy = point.y - eye.y;
  const double dz = point.z - eye.z;
  const double forward = dx * std::cos(pitch) * std::cos(yaw) +
                         dy * std::cos(pitch) * std::sin(yaw) + dz * std::sin(pitch);
  return forward > 0 && forward * forward > 0.03 * (dx * dx + dy * dy + dz * dz);
}

double DistSq(const sdk::Vector& a, const sdk::Vector& b) {
  const double dx = a.x - b.x;
  const double dy = a.y - b.y;
  const double dz = a.z - b.z;
  return dx * dx + dy * dy + dz * dz;
}

// SDK/Engine_classes.hpp ACharacter::Mesh
sdk::Object MeshOf(sdk::Object actor) {
  if (!sdk::IsA(actor, Api().character_class)) return nullptr;
  sdk::Object mesh = sdk::Read<sdk::Object>(actor, sdk::offsets::kCharacterMesh);
  return sdk::Live(mesh) ? mesh : nullptr;
}

// Total bones drawn per frame, and the slice of the frame the skeleton work
// may take. Past either limit the remaining actors keep their boxes.
constexpr int kBoneBudget = 4096;
constexpr auto kBoneDeadline = std::chrono::milliseconds(3);

}  // namespace

void Capture() {
  sdk::Object world = sdk::World();
  sdk::Object controller = sdk::LocalController(world);
  if (!sdk::Live(world) || !sdk::Live(controller)) return;

  const Functions& api = Api();
  if (!api.ready) return;

  auto snapshot = std::make_shared<Snapshot>();
  snapshot->valid =
      sdk::CameraPov(controller, &snapshot->eye, &snapshot->look, &snapshot->fov);
  if (!snapshot->valid) return;

  const sdk::Object local = sdk::LocalPawn(controller);
  const core::Config& cfg = core::Settings();
  const double max_dist = cfg.draw_distance_m * 100.0;
  const double skel_dist = cfg.bone_distance_m * 100.0;
  const auto deadline = Clock::now() + kBoneDeadline;
  int bone_count = 0;
  const bool skip_bones = g_skip_bones;
  g_skip_bones = false;

  sdk::ForEachActor(world, [&](sdk::Object actor) {
    if (actor == local || !sdk::IsA(actor, api.pawn_class)) return;
    ++snapshot->actor_count;

    ActorView view;
    view.kind = Classify(actor);

    if (api.actor_bounds != nullptr) {
      GetActorBoundsParams bounds;
      bounds.include_children = true;
      sdk::Invoke(actor, api.actor_bounds, &bounds);
      if (Finite(bounds.origin) && Finite(bounds.extent) && bounds.extent.x > 0 &&
          bounds.extent.y > 0 && bounds.extent.z > 0) {
        view.box_origin = bounds.origin;
        view.box_extent = bounds.extent;
        view.bounds_valid = true;
        view.location = bounds.origin;
      }
    }
    if (!view.bounds_valid) view.location = sdk::ActorLocation(actor);

    const double dist_sq = DistSq(view.location, snapshot->eye);
    if (dist_sq > max_dist * max_dist) return;

    view.name = sdk::Name(actor);

    // SDK/NnFramework_classes.hpp ANnCharacter::CombatState
    if (sdk::IsA(actor, api.character_class)) {
      view.in_combat = sdk::Read<uint8_t>(actor, sdk::offsets::kCombatState) != 0;
    }

    const bool want_bones = !skip_bones && cfg.bones && dist_sq <= skel_dist * skel_dist &&
                            InFront(snapshot->eye, snapshot->look, view.location) &&
                            bone_count < kBoneBudget && Clock::now() < deadline;
    if (want_bones) {
      auto* mesh = static_cast<SDK::USkeletalMeshComponent*>(MeshOf(actor));
      const Topology* topo = mesh != nullptr ? BuildTopology(mesh, deadline) : nullptr;
      if (topo != nullptr && bone_count + topo->count <= kBoneBudget) {
        view.bones.resize(topo->count);
        bool valid = true;
        for (int i = 0; i < topo->count; ++i) {
          // Checking the clock per bone costs more than the transform does.
          if ((i & 15) == 0 && Clock::now() >= deadline) {
            valid = false;
            break;
          }
          const auto transform = mesh->GetBoneTransform(
              topo->names[i], SDK::ERelativeTransformSpace::RTS_World);
          const sdk::Vector pos{transform.Translation.X, transform.Translation.Y,
                                transform.Translation.Z};
          if (!Finite(pos)) {
            valid = false;
            break;
          }
          view.bones[i] = {pos, topo->parents[i]};
        }
        bone_count += topo->count;
        if (!valid) view.bones.clear();
      }
    }

    snapshot->actors.push_back(std::move(view));
  });

  std::lock_guard<std::mutex> lock(g_mutex);
  g_latest = std::move(snapshot);
}

std::shared_ptr<const Snapshot> Latest() {
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_latest;
}

void SkipBonesOneFrame() { g_skip_bones = true; }

}  // namespace feature

#include "feature/skin.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string_view>
#include <unordered_map>

#include "core/log.h"
#include "feature/world.h"
#include "sdk/offsets.h"
#include "sdk/unreal.h"

namespace feature {
namespace {

std::vector<Costume> g_catalog;
std::string g_status = "not scanned";

// Slot component pointer -> mesh it had before the first swap.
std::unordered_map<void*, void*> g_original;

// SDK/Engine_parameters.hpp SkeletalMeshComponent_SetSkeletalMeshAsset
struct SetMeshParams {
  void* new_mesh = nullptr;
};

// SDK/Engine_parameters.hpp PrimitiveComponent_SetMaterial
struct SetMaterialParams {
  int32_t element = 0;
  uint8_t pad[4] = {};
  void* material = nullptr;
};

// SDK/Engine_parameters.hpp SkeletalMeshComponent_SetAnimInstanceClass
struct SetAnimClassParams {
  void* new_class = nullptr;
};

// SDK/Engine_structs.hpp FSkeletalMaterial, 0x28 with the interface first.
constexpr int kSkeletalMaterialStride = 0x28;

sdk::Object MeshSetter() {
  static sdk::Object setter =
      sdk::FindFunction("SkeletalMeshComponent", "SetSkeletalMeshAsset");
  return setter;
}

// A mesh draws with the component's material list, not its own, so a swap
// without the copy renders the new body in whatever the old one wore.
void SwapMesh(sdk::Object component, sdk::Object mesh, bool copy_materials) {
  if (!sdk::Live(component) || !sdk::Live(mesh)) return;

  SetMeshParams params{mesh};
  sdk::Invoke(component, MeshSetter(), &params);
  SkipBonesOneFrame();
  if (!copy_materials) return;

  static sdk::Object set_material = sdk::FindFunction("PrimitiveComponent", "SetMaterial");
  if (set_material == nullptr) return;

  const auto materials =
      sdk::Read<sdk::Array<uint8_t>>(mesh, sdk::offsets::kSkeletalMeshMaterials);
  if (!materials.Valid(64)) return;

  for (int32_t i = 0; i < materials.count; ++i) {
    void* material = *reinterpret_cast<void* const*>(
        materials.data + static_cast<size_t>(i) * kSkeletalMaterialStride);
    if (!sdk::Live(material)) continue;
    SetMaterialParams slot;
    slot.element = i;
    slot.material = material;
    sdk::Invoke(component, set_material, &slot);
  }
}

void* SkeletonOf(sdk::Object mesh) {
  if (!sdk::Live(mesh)) return nullptr;
  return sdk::Read<void*>(mesh, sdk::offsets::kSkeletalMeshSkeleton);
}

// Costumes

// Mesh assets follow SKM_CostumeArmor_<Set>_<Part>_<Id>. Splitting on the part
// token groups a full outfit without touching the costume data table.
bool SplitAsset(const std::string& asset, std::string* set, std::string* part) {
  static constexpr std::string_view kParts[] = {"_Armor_", "_Hair_", "_Wing_", "_Head_"};
  if (asset.rfind("SKM_Costume", 0) != 0) return false;

  for (std::string_view token : kParts) {
    const size_t at = asset.rfind(token);
    if (at == std::string::npos) continue;
    const std::string prefix = asset.substr(0, at);
    *part = std::string(token.substr(1, token.size() - 2));
    *set = prefix.substr(prefix.rfind('_') + 1) + "_" + asset.substr(at + token.size());
    return true;
  }
  return false;
}

// EPartsType from SDK/NnNetwork_structs.hpp: Hair 0, Head 1, Body 2, Wing 3.
int SlotForPart(const std::string& part) {
  if (part == "Hair") return 0;
  if (part == "Head") return 1;
  if (part == "Armor") return 2;
  if (part == "Wing") return 3;
  return -1;
}

// Mounts

std::vector<MountSkin> g_mount_catalog;
sdk::Object g_mount_component = nullptr;
void* g_mount_original = nullptr;

// SKM_Wolf_01 pairs with ABP_Wolf_C. The animal token is everything between
// the prefix and the first digit or separator.
std::string AnimalOf(const std::string& mesh_name) {
  if (mesh_name.rfind("SKM_", 0) != 0) return {};
  size_t end = 4;
  while (end < mesh_name.size() && !std::isdigit(static_cast<unsigned char>(mesh_name[end])) &&
         mesh_name[end] != '_') {
    ++end;
  }
  return mesh_name.substr(4, end - 4);
}

// BasedMovement.MovementBase on the rider resolves to the landscape proxy,
// so there is no link to follow. Nearest NnVehicle within 5 m it is.
sdk::Object MountedVehicle(sdk::Object world, sdk::Object pawn) {
  const sdk::Vector pawn_loc = sdk::ActorLocation(pawn);
  double best = 500.0 * 500.0;
  sdk::Object mount = nullptr;

  sdk::ForEachActor(world, [&](sdk::Object actor) {
    if (actor == pawn) return;
    if (sdk::ClassName(actor).find("Vehicle") == std::string::npos) return;

    const sdk::Vector loc = sdk::ActorLocation(actor);
    const double dx = loc.x - pawn_loc.x;
    const double dy = loc.y - pawn_loc.y;
    const double dz = loc.z - pawn_loc.z;
    const double dist = dx * dx + dy * dy + dz * dz;
    if (dist < best) {
      best = dist;
      mount = actor;
    }
  });
  return mount;
}

}  // namespace

void ScanCostumes() {
  g_catalog.clear();
  if (!sdk::Ready()) {
    g_status = "sdk not ready";
    return;
  }

  sdk::Object mesh_class = sdk::FindClass("SkeletalMesh");
  const int32_t total = sdk::ObjectCount();
  for (int32_t i = 0; i < total; ++i) {
    sdk::Object object = sdk::ObjectAt(i);
    if (!sdk::Live(object)) continue;
    if (!sdk::IsA(object, mesh_class)) continue;

    Costume item;
    item.asset = sdk::Name(object);
    if (!SplitAsset(item.asset, &item.set, &item.part)) continue;
    item.mesh = object;
    g_catalog.push_back(std::move(item));
  }

  std::sort(g_catalog.begin(), g_catalog.end(),
            [](const Costume& a, const Costume& b) { return a.asset < b.asset; });
  g_status = "found " + std::to_string(g_catalog.size()) + " costume parts";
}

const std::vector<Costume>& Catalog() { return g_catalog; }

const std::string& Status() { return g_status; }

void ApplySet(const std::string& set) {
  sdk::Object world = sdk::World();
  sdk::Object controller = sdk::LocalController(world);
  sdk::Object pawn = sdk::LocalPawn(controller);
  if (pawn == nullptr) {
    g_status = "no local pawn";
    return;
  }
  if (MeshSetter() == nullptr) {
    g_status = "SetSkeletalMeshAsset not found";
    return;
  }

  // Parts can sit on the pawn or on an actor it owns, such as a mount or pet.
  std::vector<sdk::Object> owned{pawn};
  sdk::ForEachActor(world, [&](sdk::Object actor) {
    if (actor != pawn && sdk::OwnedByLocal(actor, pawn, controller)) owned.push_back(actor);
  });

  // Restore slots the previous set filled that this one does not, otherwise a
  // set without a wing leaves the last one attached.
  RestoreAll();

  int applied = 0;
  for (const Costume& item : g_catalog) {
    if (item.set != set) continue;
    const int slot = SlotForPart(item.part);
    if (slot < 0 || !sdk::Live(item.mesh)) continue;

    sdk::Object component = nullptr;
    for (sdk::Object actor : owned) {
      component = sdk::ModularPartsSlot(actor, slot);
      if (component != nullptr) break;
    }
    if (component == nullptr) continue;

    // A costume part rigged to another skeleton renders as a folded heap, so
    // only same-skeleton swaps go through.
    void* current = sdk::Read<void*>(component, sdk::offsets::kSkinnedMeshAsset);
    if (sdk::Live(current) && SkeletonOf(current) != SkeletonOf(item.mesh)) continue;

    g_original.try_emplace(component, current);
    SwapMesh(component, item.mesh, /*copy_materials=*/true);
    ++applied;
  }

  g_status = "applied " + std::to_string(applied) + " parts of " + set;
  core::Log("skin: %s", g_status.c_str());
}

void RestoreAll() {
  if (MeshSetter() == nullptr) {
    g_status = "SetSkeletalMeshAsset not found";
    return;
  }
  for (const auto& [component, mesh] : g_original) {
    SwapMesh(component, mesh, /*copy_materials=*/true);
  }
  g_original.clear();
}

void ScanMounts() {
  g_mount_catalog.clear();
  if (!sdk::Ready()) {
    g_status = "sdk not ready";
    return;
  }

  sdk::Object mesh_class = sdk::FindClass("SkeletalMesh");
  sdk::Object abp_class = sdk::FindClass("AnimBlueprintGeneratedClass");

  // One pass. Resolving each mesh's blueprint with its own search would cost
  // a full GObjects walk per mount, and every live object costs a name call.
  std::unordered_map<std::string, void*> blueprints;
  const int32_t total = sdk::ObjectCount();
  for (int32_t i = 0; i < total; ++i) {
    sdk::Object object = sdk::ObjectAt(i);
    if (!sdk::Live(object)) continue;

    if (sdk::IsA(object, abp_class)) {
      blueprints.try_emplace(sdk::Name(object), object);
      continue;
    }
    if (!sdk::IsA(object, mesh_class)) continue;
    if (sdk::FullName(object).find("Vehicle") == std::string::npos) continue;
    g_mount_catalog.push_back({sdk::Name(object), object, nullptr});
  }

  for (MountSkin& mount : g_mount_catalog) {
    const std::string animal = AnimalOf(mount.name);
    if (animal.empty()) continue;
    const auto found = blueprints.find("ABP_" + animal + "_C");
    if (found != blueprints.end()) mount.anim_class = found->second;
  }

  std::sort(g_mount_catalog.begin(), g_mount_catalog.end(),
            [](const MountSkin& a, const MountSkin& b) { return a.name < b.name; });
  g_status = "found " + std::to_string(g_mount_catalog.size()) + " mount meshes";
}

const std::vector<MountSkin>& MountCatalog() { return g_mount_catalog; }

void ApplyMount(const std::string& name) {
  const auto target = std::find_if(g_mount_catalog.begin(), g_mount_catalog.end(),
                                   [&](const MountSkin& m) { return m.name == name; });
  if (target == g_mount_catalog.end() || !sdk::Live(target->mesh)) {
    g_status = "mount mesh not found or stale";
    return;
  }

  sdk::Object world = sdk::World();
  sdk::Object controller = sdk::LocalController(world);
  sdk::Object pawn = sdk::LocalPawn(controller);
  if (pawn == nullptr) {
    g_status = "no local pawn";
    return;
  }

  sdk::Object mount = MountedVehicle(world, pawn);
  if (mount == nullptr) {
    g_status = "not mounted";
    return;
  }

  // ANnVehicle keeps its mesh in ACharacter::Mesh, not a parts component.
  // SDK/Engine_classes.hpp ACharacter::Mesh
  sdk::Object component = sdk::Read<sdk::Object>(mount, sdk::offsets::kCharacterMesh);
  if (!sdk::Live(component)) {
    g_status = "mount has no mesh component";
    return;
  }
  if (MeshSetter() == nullptr) {
    g_status = "SetSkeletalMeshAsset not found";
    return;
  }

  // Remounting gives a new actor, so the saved original belongs to a vehicle
  // that is gone. Keep the first mesh seen on this component only.
  void* current = sdk::Read<void*>(component, sdk::offsets::kSkinnedMeshAsset);
  if (g_mount_component != component) {
    g_mount_component = component;
    g_mount_original = current;
  }
  const std::string previous = sdk::Live(current) ? sdk::Name(current) : "unknown";

  // Materials come from the asset only when the skeletons agree; across
  // species the slot counts differ and the extra calls paint the wrong body.
  const bool same_skeleton = SkeletonOf(current) == SkeletonOf(target->mesh);
  SwapMesh(component, target->mesh, same_skeleton);

  // The old blueprint drives bones the new skeleton does not have, which
  // leaves the mount in its bind pose until the matching one is attached.
  static sdk::Object set_anim =
      sdk::FindFunction("SkeletalMeshComponent", "SetAnimInstanceClass");
  if (set_anim != nullptr && target->anim_class != nullptr) {
    SetAnimClassParams params{target->anim_class};
    sdk::Invoke(component, set_anim, &params);
  }

  g_status = "mount: " + previous + " -> " + name;
  core::Log("skin: %s (abp %p, materials %d)", g_status.c_str(), target->anim_class,
            static_cast<int>(same_skeleton));
}

void RestoreMount() {
  if (g_mount_component == nullptr || g_mount_original == nullptr) {
    g_status = "nothing to restore";
    return;
  }
  SwapMesh(g_mount_component, g_mount_original, /*copy_materials=*/true);
  g_mount_component = nullptr;
  g_mount_original = nullptr;
  g_status = "mount restored";
}

}  // namespace feature

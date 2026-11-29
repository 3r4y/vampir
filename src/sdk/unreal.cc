#include "sdk/unreal.h"

#include <windows.h>

#include <cmath>
#include <iterator>
#include <unordered_map>
#include <vector>

#include "core/log.h"
#include "sdk/offsets.h"

namespace sdk {
namespace {

uintptr_t g_base = 0;

// FString is a TArray<wchar_t>; AppendString writes into it and updates the
// count. A stack buffer keeps the call allocation free.
struct ScratchString {
  wchar_t* data;
  int32_t count;
  int32_t capacity;
};

using AppendStringFn = void(__fastcall*)(const void*, ScratchString*);

std::string ResolveName(const void* name) {
  static AppendStringFn append = nullptr;
  if (append == nullptr) {
    append = reinterpret_cast<AppendStringFn>(g_base + offsets::kAppendString);
  }

  wchar_t buffer[512];
  ScratchString out{buffer, 0, static_cast<int32_t>(std::size(buffer))};
  append(name, &out);

  if (out.count <= 0 || out.count > static_cast<int32_t>(std::size(buffer))) return {};

  // AppendString returns the full path, "/Script/Engine.Pawn". Everything
  // after the last '/' is the short name the rest of the code matches on.
  int start = 0;
  for (int32_t i = 0; i < out.count && buffer[i] != L'\0'; ++i) {
    if (buffer[i] == L'/') start = i + 1;
  }

  std::string result;
  for (int32_t i = start; i < out.count && buffer[i] != L'\0'; ++i) {
    result.push_back(static_cast<char>(buffer[i]));
  }
  return result;
}

}  // namespace

bool Initialize() {
  g_base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
  return g_base != 0;
}

bool Ready() { return g_base != 0; }

bool Readable(const void* address, size_t size) {
  if (address == nullptr) return false;
  MEMORY_BASIC_INFORMATION info = {};
  if (VirtualQuery(address, &info, sizeof(info)) == 0) return false;
  if (info.State != MEM_COMMIT) return false;
  if ((info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) return false;

  const auto start = reinterpret_cast<uintptr_t>(info.BaseAddress);
  const auto end = start + info.RegionSize;
  return reinterpret_cast<uintptr_t>(address) + size <= end;
}

bool Live(Object object) {
  if (object == nullptr || !Ready()) return false;

  // A stale pointer usually fails here: the slot it claims either holds a
  // different object or is outside the array entirely.
  const int32_t index = Read<int32_t>(object, offsets::kObjectIndex);
  if (index < 0 || ObjectAt(index) != object) return false;
  if (Read<Object>(object, offsets::kObjectClass) == nullptr) return false;

  return (Read<uint32_t>(object, offsets::kObjectFlags) & offsets::kDeadObjectFlags) == 0;
}

Object World() {
  if (!Ready()) return nullptr;
  return *reinterpret_cast<Object*>(g_base + offsets::kGWorld);
}

Object LocalController(Object world) {
  if (!Live(world)) return nullptr;
  // UWorld::OwningGameInstance -> UGameInstance::LocalPlayers[0] -> UPlayer::PlayerController
  Object instance = Read<Object>(world, offsets::kWorldOwningGameInstance);
  if (instance == nullptr) return nullptr;

  const auto players = Read<Array<Object>>(instance, offsets::kGameInstanceLocalPlayers);
  if (!players.Valid(8) || players.count == 0) return nullptr;

  Object player = players[0];
  if (player == nullptr) return nullptr;
  return Read<Object>(player, offsets::kPlayerController);
}

Object LocalPawn(Object controller) {
  if (!Live(controller)) return nullptr;
  return Read<Object>(controller, offsets::kControllerAcknowledgedPawn);
}

int32_t ObjectCount() {
  if (!Ready()) return 0;
  // FChunkedFixedUObjectArray::NumElements
  return *reinterpret_cast<int32_t*>(g_base + offsets::kGObjects + 0x14);
}

Object ObjectAt(int32_t index) {
  if (index < 0 || index >= ObjectCount()) return nullptr;
  constexpr int32_t kPerChunk = 64 * 1024;
  constexpr int32_t kItemSize = 0x18;

  auto** chunks = *reinterpret_cast<uint8_t***>(g_base + offsets::kGObjects);
  if (chunks == nullptr) return nullptr;
  uint8_t* chunk = chunks[index / kPerChunk];
  if (chunk == nullptr) return nullptr;

  // FUObjectItem::Object sits at the start of the entry.
  return *reinterpret_cast<Object*>(chunk + static_cast<size_t>(index % kPerChunk) * kItemSize);
}

std::string Name(Object object) {
  if (object == nullptr) return {};
  // AppendString takes the FName by address, so hand it the field itself.
  return ResolveName(reinterpret_cast<const uint8_t*>(object) + offsets::kObjectName);
}

std::string ClassName(Object object) {
  if (object == nullptr) return {};
  Object klass = Read<Object>(object, offsets::kObjectClass);
  return Name(klass);
}

std::unordered_map<std::string, Object>& ClassIndex() {
  static std::unordered_map<std::string, Object> index;
  return index;
}

void BuildClassIndex() {
  auto& index = ClassIndex();
  if (!index.empty()) return;

  // The class of the "Class" object is itself. That identifies it without
  // relying on a name properties and functions also use.
  Object meta = nullptr;
  const int32_t total = ObjectCount();
  for (int32_t i = 0; i < total && meta == nullptr; ++i) {
    Object object = ObjectAt(i);
    if (object == nullptr) continue;
    if (Read<Object>(object, offsets::kObjectClass) != object) continue;
    meta = object;
  }
  if (meta == nullptr) {
    core::Log("class index: no self-referential UClass found");
    return;
  }

  for (int32_t i = 0; i < total; ++i) {
    Object object = ObjectAt(i);
    if (object == nullptr) continue;
    if (Read<Object>(object, offsets::kObjectClass) != meta) continue;
    std::string name = Name(object);
    if (!name.empty()) index.emplace(std::move(name), object);
  }
  core::Log("class index: meta %p, %d classes, Pawn=%p SkeletalMesh=%p",
            meta, static_cast<int>(index.size()), FindClass("Pawn"),
            FindClass("SkeletalMesh"));
}

Object FindClass(const char* name) {
  auto& index = ClassIndex();
  auto found = index.find(name);
  return found == index.end() ? nullptr : found->second;
}

bool IsA(Object object, Object klass) {
  if (object == nullptr || klass == nullptr) return false;
  Object current = Read<Object>(object, offsets::kObjectClass);
  for (int depth = 0; current != nullptr && depth < 32; ++depth) {
    if (current == klass) return true;
    // SDK/CoreUObject_classes.hpp UStruct::SuperStruct
    current = Read<Object>(current, 0x40);
  }
  return false;
}

bool IsA(Object object, const char* class_name) { return IsA(object, FindClass(class_name)); }

std::string FullName(Object object) {
  if (object == nullptr) return {};

  std::string path = Name(object);
  Object outer = Read<Object>(object, offsets::kObjectOuter);
  for (int depth = 0; outer != nullptr && depth < 16; ++depth) {
    path = Name(outer) + "." + path;
    outer = Read<Object>(outer, offsets::kObjectOuter);
  }
  return path;
}

bool CameraPov(Object controller, Vector* location, Rotator* rotation, float* fov) {
  if (!Live(controller)) return false;
  Object manager = Read<Object>(controller, offsets::kControllerCameraManager);
  if (!Live(manager)) return false;

  // SDK/Engine_structs.hpp FCameraCacheEntry::POV is an FMinimalViewInfo.
  const auto pov = reinterpret_cast<uintptr_t>(manager) + offsets::kCameraCachePrivate +
                   offsets::kCameraPovOffset;
  *location = *reinterpret_cast<Vector*>(pov);
  *rotation = *reinterpret_cast<Rotator*>(pov + 0x18);
  *fov = *reinterpret_cast<float*>(pov + 0x30);
  return *fov > 1.0f && *fov < 179.0f;
}

Vector Transform::Apply(const Vector& point) const {
  const Vector scaled{point.x * scale.x, point.y * scale.y, point.z * scale.z};

  // v + 2w(q x v) + 2(q x (q x v)), the standard quaternion rotation.
  const Vector q{rotation.x, rotation.y, rotation.z};
  const Vector t{2.0 * (q.y * scaled.z - q.z * scaled.y),
                 2.0 * (q.z * scaled.x - q.x * scaled.z),
                 2.0 * (q.x * scaled.y - q.y * scaled.x)};

  return Vector{translation.x + scaled.x + rotation.w * t.x + (q.y * t.z - q.z * t.y),
                translation.y + scaled.y + rotation.w * t.y + (q.z * t.x - q.x * t.z),
                translation.z + scaled.z + rotation.w * t.z + (q.x * t.y - q.y * t.x)};
}

int ComponentToWorldOffset() {
  // Negative means not found yet, -2 means the scan ran and failed. Without
  // the second state every call rescans, once per actor per frame.
  static int offset = -1;
  if (offset != -1) return offset == -2 ? -1 : offset;

  Object pawn = LocalPawn(LocalController(World()));
  Object root = pawn == nullptr ? nullptr : Read<Object>(pawn, offsets::kActorRootComponent);
  if (!Live(root)) return -1;

  // A root component's ComponentToWorld.Translation equals its
  // RelativeLocation. Unit quaternion and unit scale rule out a stray match.
  const Vector expected = Read<Vector>(root, offsets::kComponentRelativeLocation);
  const auto* base = reinterpret_cast<const uint8_t*>(root);

  for (int probe = 0x100; probe + static_cast<int>(sizeof(Transform)) <= 0x300; probe += 16) {
    if (!Readable(base + probe, sizeof(Transform))) break;
    const auto* candidate = reinterpret_cast<const Transform*>(base + probe);

    const double length = std::sqrt(
        candidate->rotation.x * candidate->rotation.x +
        candidate->rotation.y * candidate->rotation.y +
        candidate->rotation.z * candidate->rotation.z +
        candidate->rotation.w * candidate->rotation.w);
    if (std::abs(length - 1.0) > 0.01) continue;
    if (std::abs(candidate->scale.x - 1.0) > 0.01) continue;
    if (std::abs(candidate->translation.x - expected.x) > 1.0) continue;
    if (std::abs(candidate->translation.y - expected.y) > 1.0) continue;
    if (std::abs(candidate->translation.z - expected.z) > 1.0) continue;

    offset = probe;
    return offset;
  }

  offset = -2;
  return -1;
}

bool ComponentWorldTransform(Object component, Transform* out) {
  const int offset = ComponentToWorldOffset();
  if (offset < 0 || !Live(component)) return false;
  *out = Read<Transform>(component, offset);
  return true;
}

Vector ActorLocation(Object actor) {
  if (!Live(actor)) return {};
  Object root = Read<Object>(actor, offsets::kActorRootComponent);
  if (!Live(root)) return {};

  Transform world;
  if (ComponentWorldTransform(root, &world)) return world.translation;
  return Read<Vector>(root, offsets::kComponentRelativeLocation);
}


Object FindFunction(const char* class_name, const char* function_name) {
  static std::unordered_map<std::string, Object> cache;
  const std::string key = std::string(class_name) + "." + function_name;
  auto found = cache.find(key);
  if (found != cache.end()) return found->second;

  Object owner = FindClass(class_name);
  Object result = nullptr;
  if (owner != nullptr) {
    const int32_t total = ObjectCount();
    for (int32_t i = 0; i < total && result == nullptr; ++i) {
      Object object = ObjectAt(i);
      if (!Live(object)) continue;
      if (Read<Object>(object, offsets::kObjectOuter) != owner) continue;
      if (Name(object) == function_name) result = object;
    }
  }
  cache.emplace(key, result);
  return result;
}

void Invoke(Object target, Object function, void* params) {
  if (!Live(target) || function == nullptr) return;

  // ProcessEvent only reaches the native handler with FUNC_Native set.
  // Without it the UFunction runs as bytecode, which a native
  // BlueprintCallable has none of, and params come back untouched.
  auto* flags = reinterpret_cast<uint32_t*>(static_cast<char*>(function) +
                                            offsets::kFunctionFlags);
  const uint32_t saved = *flags;
  *flags = saved | offsets::kFunctionNative;

  using ProcessEventFn = void(__fastcall*)(void*, void*, void*);
  auto** vtable = *reinterpret_cast<void***>(target);
  auto call = reinterpret_cast<ProcessEventFn>(vtable[offsets::kProcessEventIndex]);
  call(target, function, params);

  *flags = saved;
}

bool OwnedByLocal(Object actor, Object local_pawn, Object controller) {
  if (!Live(local_pawn) || !Live(controller) || !Live(actor)) return false;
  Object walk = actor;
  for (int depth = 0; walk != nullptr && depth < 32; ++depth) {
    if (walk == local_pawn || walk == controller) return true;
    if (!Live(walk)) return false;
    walk = Read<Object>(walk, offsets::kActorOwner);
  }
  return false;
}

Object ModularPartsSlot(Object actor, int parts_type) {
  if (actor == nullptr) return nullptr;

  // AActor::OwnedComponents is a TSet with no UPROPERTY. AttachChildren
  // reaches the same components and is reflected.
  Object root = Read<Object>(actor, offsets::kActorRootComponent);
  if (root == nullptr) return nullptr;

  Object pending[64];
  int count = 0;
  pending[count++] = root;

  static Object parts_class = FindClass("NnModularPartsComponent");
  for (int head = 0; head < count; ++head) {
    Object node = pending[head];
    if (node != nullptr && IsA(node, parts_class) &&
        Read<uint8_t>(node, offsets::kModularPartsType) == parts_type) {
      return node;
    }

    const auto children = Read<Array<Object>>(node, offsets::kComponentAttachChildren);
    if (!children.Valid(64)) continue;
    for (int32_t i = 0; i < children.count && count < 64; ++i) {
      if (children[i] != nullptr) pending[count++] = children[i];
    }
  }
  return nullptr;
}

}  // namespace sdk

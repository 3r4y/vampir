#ifndef VAMPIR_SDK_UNREAL_H_
#define VAMPIR_SDK_UNREAL_H_

#include <cstdint>
#include <string>
#include <vector>

#include "sdk/offsets.h"

namespace sdk {

struct Vector {
  double x = 0.0;
  double y = 0.0;
  double z = 0.0;
};

struct Rotator {
  double pitch = 0.0;
  double yaw = 0.0;
  double roll = 0.0;
};

struct Quat {
  double x = 0.0, y = 0.0, z = 0.0, w = 1.0;
};

// SDK/Engine_structs.hpp FTransform, 0x60. Both vectors pad to 32 bytes.
struct Transform {
  Quat rotation;              // 0x00
  Vector translation;         // 0x20
  double translation_pad = 0; // 0x38
  Vector scale{1.0, 1.0, 1.0};// 0x40
  double scale_pad = 0;       // 0x58

  Vector Apply(const Vector& point) const;
};
static_assert(sizeof(Transform) == 0x60, "FTransform must stay 0x60");

// Confirms a range is mapped before a heuristic scan reads it.
bool Readable(const void* address, size_t size);

// SDK/Basic.hpp TArray<T>
template <typename T>
struct Array {
  T* data = nullptr;
  int32_t count = 0;
  int32_t capacity = 0;

  bool Valid(int32_t limit) const {
    return count >= 0 && count <= limit && capacity >= count && (count == 0 || data != nullptr);
  }
  T operator[](int32_t index) const { return data[index]; }
};

// Opaque handle. Every accessor below reads through a cached base address, so a
// stale pointer costs a read, never a call into game code.
using Object = void*;

bool Ready();
bool Initialize();

// Index round-trips through GObjects, has a class, carries no teardown flag.
bool Live(Object object);

// Raw field read at a known offset. Callers check Live() first.
template <typename T>
T Read(Object object, int offset) {
  return *reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(object) + offset);
}

// SDK/Engine_functions.cpp UWorld::GetWorld
Object World();
Object LocalController(Object world);
Object LocalPawn(Object controller);

// FChunkedFixedUObjectArray walk. Chunks are 64k entries of 0x18 bytes each,
// matching the FUObjectItemSize the dumper reported.
int32_t ObjectCount();
Object ObjectAt(int32_t index);
std::string Name(Object object);
std::string ClassName(Object object);

// Indexes every UClass in one pass. Resolving classes lazily meant walking
// 176k objects per lookup, and each live object costs an AppendString call.
void BuildClassIndex();

// Map lookup once BuildClassIndex has run.
Object FindClass(const char* name);
bool IsA(Object object, Object klass);
bool IsA(Object object, const char* class_name);

// Walks the Outer chain and joins it, matching the Package.Class.Name shape
// Dumper-7 writes in its object dump.
std::string FullName(Object object);

// SDK/Engine_classes.hpp APlayerCameraManager::CameraCachePrivate.POV
bool CameraPov(Object controller, Vector* location, Rotator* rotation, float* fov);

// ComponentToWorld has no UPROPERTY, so it is located once by scanning for
// an FTransform matching a world position already known.
int ComponentToWorldOffset();
bool ComponentWorldTransform(Object component, Transform* out);

// Render-space location. RelativeLocation only moves on the game tick, so a
// box built from it trails the character it is drawn around.
Vector ActorLocation(Object actor);

// Mutating render state needs the engine to rebuild its proxies, which only
// happens if the call goes through UFunction dispatch.
Object FindFunction(const char* class_name, const char* function_name);
void Invoke(Object target, Object function, void* params);
// Walks the Owner chain to check whether `actor` belongs to the local player.
bool OwnedByLocal(Object actor, Object local_pawn, Object controller);

// Component on `actor` whose EPartsType matches. Never cached, a respawn
// gives new components.
Object ModularPartsSlot(Object actor, int parts_type);

// Every live actor in the persistent level and each streaming level.
template <typename Visitor>
void ForEachActor(Object world, Visitor&& visit) {
  if (!Live(world)) return;
  const Object persistent = Read<Object>(world, offsets::kWorldPersistentLevel);
  const auto levels = Read<Array<Object>>(world, offsets::kWorldLevels);
  const int32_t level_count = levels.Valid(4096) ? levels.count : 0;

  for (int32_t li = -1; li < level_count; ++li) {
    const Object level = li < 0 ? persistent : levels[li];
    if (!Live(level) || (li >= 0 && level == persistent)) continue;

    const auto actors = Read<Array<Object>>(level, offsets::kLevelActors);
    if (!actors.Valid(1 << 20)) continue;
    for (int32_t i = 0; i < actors.count; ++i) {
      const Object actor = actors[i];
      if (Live(actor)) visit(actor);
    }
  }
}

}  // namespace sdk

#endif  // VAMPIR_SDK_UNREAL_H_

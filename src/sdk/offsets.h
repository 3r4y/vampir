#ifndef VAMPIR_SDK_OFFSETS_H_
#define VAMPIR_SDK_OFFSETS_H_

#include <cstdint>

// Recovered by Dumper-7 from ProjectRED 5.5.4-0+UE5. Each constant cites the
// generated header it came from.
namespace sdk::offsets {

// SDK/Basic.hpp:72 Offsets::GWorld
inline constexpr uintptr_t kGWorld = 0x0B6CFDB8;
// SDK/Basic.hpp:74 Offsets::ProcessEventIdx. Calling through the vtable keeps
// the call correct if the function itself is relocated.
inline constexpr int kProcessEventIndex = 0x4F;
// SDK/CoreUObject_classes.hpp UFunction::FunctionFlags and
// SDK/Basic.hpp EFunctionFlags::Native. Without the flag ProcessEvent runs
// the function as bytecode and leaves the parameter block untouched.
inline constexpr int kFunctionFlags = 0xB0;
inline constexpr uint32_t kFunctionNative = 0x400;
// dumper.log: FChunkedFixedUObjectArray GObjects
inline constexpr uintptr_t kGObjects = 0x0B552530;
// dumper.log: FName::AppendString. The name pool itself is never read, its
// layout moves between engine revisions.
inline constexpr uintptr_t kAppendString = 0x015B98A0;

// SDK/Basic.hpp EObjectFlags. An object carrying any of these is a template
// or is being torn down, and must not be read as a live instance.
inline constexpr uint32_t kDeadObjectFlags = 0x00000010 |  // ClassDefaultObject
                                             0x00000020 |  // ArchetypeObject
                                             0x00000200 |  // NeedInitialization
                                             0x00000400 |  // NeedLoad
                                             0x00001000 |  // NeedPostLoad
                                             0x00008000 |  // BeginDestroyed
                                             0x00010000 |  // FinishDestroyed
                                             0x40000000;   // MirroredGarbage

// SDK/CoreUObject_classes.hpp UObject
inline constexpr int kObjectFlags = 0x08;
inline constexpr int kObjectIndex = 0x0C;
inline constexpr int kObjectClass = 0x10;
inline constexpr int kObjectName = 0x18;
inline constexpr int kObjectOuter = 0x20;

// SDK/Engine_classes.hpp UWorld
inline constexpr int kWorldPersistentLevel = 0x030;
inline constexpr int kWorldLevels = 0x178;
inline constexpr int kWorldOwningGameInstance = 0x1D8;

// SDK/Engine_classes.hpp UGameInstance::LocalPlayers, UPlayer::PlayerController
inline constexpr int kGameInstanceLocalPlayers = 0x038;
inline constexpr int kPlayerController = 0x030;

// SDK/Engine_classes.hpp ULevel
inline constexpr int kLevelActors = 0x0A0;

// SDK/Engine_classes.hpp AActor
inline constexpr int kActorOwner = 0x158;
inline constexpr int kActorRootComponent = 0x1B8;

// SDK/Engine_classes.hpp APlayerController
inline constexpr int kControllerAcknowledgedPawn = 0x350;
inline constexpr int kControllerCameraManager = 0x360;

// SDK/Engine_classes.hpp APlayerCameraManager, FCameraCacheEntry::POV at +0x10
inline constexpr int kCameraCachePrivate = 0x1410;
inline constexpr int kCameraPovOffset = 0x010;

// SDK/Engine_classes.hpp USceneComponent
inline constexpr int kComponentRelativeLocation = 0x128;
inline constexpr int kComponentAttachChildren = 0x0C8;

// SDK/Engine_classes.hpp ACharacter. ANnVehicle inherits this, so a mount's
// mesh is here rather than on a parts component.
inline constexpr int kCharacterMesh = 0x328;

// SDK/Engine_classes.hpp USkinnedMeshComponent::SkeletalMesh
inline constexpr int kSkinnedMeshAsset = 0x520;

// SDK/Engine_classes.hpp USkeletalMesh
inline constexpr int kSkeletalMeshSkeleton = 0x0F0;
inline constexpr int kSkeletalMeshMaterials = 0x198;

// SDK/NnFramework_classes.hpp ANnCharacter::CombatState
inline constexpr int kCombatState = 0x0EA9;

// SDK/NnFramework_classes.hpp UNnModularPartsComponent
inline constexpr int kModularPartsType = 0x0F69;

}  // namespace sdk::offsets

#endif  // VAMPIR_SDK_OFFSETS_H_

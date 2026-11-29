<h1 align="center">vampir</h1>

<p align="center"><i>Unreal Engine 5.5 internals: esp, skeleton esp, skin changer</i></p>

Built against VAMPIR (Netmarble, internal name ProjectRED, UE 5.5.4). Boxes,
names and skeletons over actors, plus costume and mount mesh swapping. Reads
go through an offset table recovered with Dumper-7, writes go through the
engine's own reflected setters.

Write-up with the reversing behind it:
[Reverse Engineering "VAMPIR MMORPG"](https://3r4y.github.io/posts/vampirreverseengineering/)

## Demos

Screenshots link to the raw clips. They also play inline in the
[write-up](https://3r4y.github.io/posts/vampirreverseengineering/).

Boxes from `AActor::GetActorBounds`, names, distance, and skeletons from
`GetBoneTransform` per bone.

[![esp](media/esp.webp)](media/esp.mp4)

A full costume set written into the matching `UNnModularPartsComponent`
slots, materials carried across, restorable.

[![skin menu](media/skin-menu.webp)](media/costume.mp4)
[![costume applied](media/costume.webp)](media/costume.mp4)

`ACHARACTER::Mesh` replaced on the vehicle actor, with the matching
`AnimBlueprintGeneratedClass` attached so it animates instead of holding its
bind pose.

[![mount](media/mount.webp)](media/mount.mp4)

## Build

```
git clone --recursive https://github.com/3r4y/vampir
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DVAMPIR_SDK_DIR=<Dumper-7 CppSDK>
cmake --build build
```

## Layout

```
src/core      config, logging
src/sdk       offsets and the readers built on them
src/feature   camera basis, esp, bones, skin changer, SEH guard
src/render    overlay window, ImGui setup, theme, widgets, menu
src/tool      object and name dumps
```

## Offsets

ProjectRED `5.5.4-0+UE5`, module relative. A different build needs a fresh
dump, and `src/sdk/offsets.h` is the only file that changes.

| Symbol | Value |
|---|---|
| `GObjects` | `0x0B552530` |
| `GWorld` | `0x0B6CFDB8` |
| `FName::AppendString` | `0x015B98A0` |
| `UObject::ProcessEvent` | `0x017E4E00`, vtable `0x4F` |
| `UFunction::FunctionFlags` | `0xB0` |
| `ULevel::Actors` | `0xA0` |
| `ACHARACTER::Mesh` | `0x328` |
| `USkinnedMeshComponent::SkeletalMesh` | `0x520` |
| `USkeletalMesh::Skeleton` / `Materials` | `0xF0` / `0x198` |
| `UNnModularPartsComponent::PartsType` | `0xF69` |
| `APlayerCameraManager::CameraCachePrivate` | `0x1410` |

Recovered with the pinned [Dumper-7](https://github.com/Encryqed/Dumper-7)
submodule; every constant in `src/sdk/offsets.h` cites the generated header
it came from.

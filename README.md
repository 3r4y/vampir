<h1 align="center">vampir</h1>

<p align="center"><i>Unreal Engine 5.5 internals: esp, skeleton esp, skin changer</i></p>

Built against VAMPIR (Netmarble, internal name ProjectRED, UE 5.5.4). Boxes,
names and skeletons over actors, plus costume and mount mesh swapping. Reads
go through an offset table recovered with Dumper-7, writes go through the
engine's own reflected setters.

Write-up with the reversing behind it:
[Reverse Engineering "VAMPIR MMORPG"](https://3r4y.github.io/posts/vampirreverseengineering/)

## Demos

Boxes from `AActor::GetActorBounds`, names, distance, and skeletons from
`GetBoneTransform` per bone.

<video src="https://github.com/3r4y/vampir/raw/main/media/esp.mp4" controls muted loop></video>

![esp](media/esp.webp)

A full costume set written into the matching `UNnModularPartsComponent`
slots, materials carried across, restorable.

<video src="https://github.com/3r4y/vampir/raw/main/media/costume.mp4" controls muted loop></video>

![skin menu](media/skin-menu.webp)
![costume applied](media/costume.webp)

`ACHARACTER::Mesh` replaced on the vehicle actor, with the matching
`AnimBlueprintGeneratedClass` attached so it animates instead of holding its
bind pose.

<video src="https://github.com/3r4y/vampir/raw/main/media/mount.mp4" controls muted loop></video>

![mount](media/mount.webp)

## Build

```
git clone --recursive https://github.com/3r4y/vampir
set VAMPIR_SDK_DIR=<your Dumper-7 CppSDK directory>
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Produces `build/vampir.dll`. MSVC x64, C++20, ImGui and a generated SDK are
the only dependencies. `VAMPIR_SDK_DIR` has to point at a Dumper-7 `CppSDK`
directory; the generated sources give direct member calls whose wrappers set
`FUNC_Native` around `ProcessEvent`, which a hand-written param struct does
not.

## Layout

```
src/core      config, logging
src/sdk       offsets and the readers built on them
src/feature   camera basis, esp, bones, skin changer, SEH guard
src/render    overlay window, ImGui setup, theme, widgets, menu
src/tool      object and name dumps
```

The overlay is a layered click-through window with its own D3D11 device
rather than a swapchain hook. The client renders with D3D12, where a correct
`Present` hook has to wait on the frame fence before an allocator can be
reset.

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

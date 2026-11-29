#ifndef VAMPIR_FEATURE_SKIN_H_
#define VAMPIR_FEATURE_SKIN_H_

#include <string>
#include <vector>

namespace feature {

struct Costume {
  std::string set;    // "DarkMageF_103"
  std::string part;   // "Armor", "Hair", "Wing"
  std::string asset;  // short mesh name
  void* mesh = nullptr;
};

// Rebuilds the catalog from loaded USkeletalMesh objects. Nothing is streamed
// in; a costume the client never loaded will not appear.
void ScanCostumes();

const std::vector<Costume>& Catalog();
const std::string& Status();

// Applies every part of `set` to the matching modular slot on the local pawn.
void ApplySet(const std::string& set);
void RestoreAll();

// Mount/vehicle mesh swap. Scans loaded SKM_* under Vehicle/ paths and swaps
// the main SkeletalMeshComponent on the mounted actor.
struct MountSkin {
  std::string name;
  void* mesh = nullptr;
  void* anim_class = nullptr;  // AnimBlueprintGeneratedClass for this vehicle type
};

void ScanMounts();
const std::vector<MountSkin>& MountCatalog();
void ApplyMount(const std::string& name);
void RestoreMount();

}  // namespace feature

#endif  // VAMPIR_FEATURE_SKIN_H_

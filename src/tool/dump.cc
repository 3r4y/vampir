#include "tool/dump.h"

#include <cstdio>
#include <set>

#include "sdk/unreal.h"

namespace tool {
namespace {

// Mirrors the header Dumper-7 writes so the two dumps diff cleanly.
void WriteHeader(std::FILE* file, const char* kind, int32_t count) {
  std::fprintf(file, "%s dump by vampir\n\n", kind);
  std::fprintf(file, "ProjectRED 5.5.4-0+UE5\n\n");
  std::fprintf(file, "Count: %d\n\n\n", count);
}

}  // namespace

std::string DumpObjects(const char* path) {
  if (!sdk::Ready()) return "sdk not ready";

  std::FILE* file = nullptr;
  if (fopen_s(&file, path, "w") != 0 || file == nullptr) return "cannot open output";

  const int32_t total = sdk::ObjectCount();
  WriteHeader(file, "Object", total);

  int32_t written = 0;
  for (int32_t i = 0; i < total; ++i) {
    sdk::Object object = sdk::ObjectAt(i);
    if (object == nullptr) continue;

    std::fprintf(file, "[%08d] {0x%llx} %s %s\n", i,
                 static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(object)),
                 sdk::ClassName(object).c_str(), sdk::FullName(object).c_str());
    ++written;
  }

  std::fclose(file);
  return "wrote " + std::to_string(written) + " objects";
}

std::string DumpNames(const char* path) {
  if (!sdk::Ready()) return "sdk not ready";

  std::FILE* file = nullptr;
  if (fopen_s(&file, path, "w") != 0 || file == nullptr) return "cannot open output";

  // The pool has no public count, so the object walk decides which entries are
  // reachable. Duplicates collapse through the set.
  std::set<std::string> names;
  const int32_t total = sdk::ObjectCount();
  for (int32_t i = 0; i < total; ++i) {
    sdk::Object object = sdk::ObjectAt(i);
    if (object == nullptr) continue;
    std::string name = sdk::Name(object);
    if (!name.empty()) names.insert(std::move(name));
  }

  WriteHeader(file, "Name", static_cast<int32_t>(names.size()));
  int32_t index = 0;
  for (const std::string& name : names) {
    std::fprintf(file, "[%08d] %s\n", index++, name.c_str());
  }

  std::fclose(file);
  return "wrote " + std::to_string(names.size()) + " names";
}

}  // namespace tool

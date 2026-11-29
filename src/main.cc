#include <windows.h>

#include "core/log.h"
#include "render/window.h"
#include "sdk/unreal.h"

namespace {

HMODULE g_self = nullptr;

DWORD WINAPI Start(LPVOID) {
  if (!sdk::Initialize()) {
    core::Log("sdk init failed");
    FreeLibraryAndExitThread(g_self, 1);
  }
  core::Log("sdk base resolved, %d objects", sdk::ObjectCount());
  const DWORD started = GetTickCount();
  sdk::BuildClassIndex();
  core::Log("class index built in %lu ms", GetTickCount() - started);
  render::RunOverlay();
  FreeLibraryAndExitThread(g_self, 0);
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
  if (reason != DLL_PROCESS_ATTACH) return TRUE;

  g_self = module;
  DisableThreadLibraryCalls(module);
  CloseHandle(CreateThread(nullptr, 0, &Start, nullptr, 0, nullptr));
  return TRUE;
}

// Entry point for loaders that call an export after LoadLibrary. DllMain has
// already started the overlay, so this only reports that the DLL is live.
extern "C" __declspec(dllexport) int __cdecl PayloadRun(const wchar_t*, const wchar_t*) {
  return 0;
}

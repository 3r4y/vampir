#include "render/window.h"

#include <d3d11.h>
#include <dwmapi.h>
#include <dxgi.h>
#include <windows.h>

#include "core/log.h"
#include "feature/guard.h"
#include "feature/world.h"
#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"
#include "render/menu.h"
#include "render/theme.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace render {
namespace {

constexpr wchar_t kClassName[] = L"VampirOverlay";

ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_context = nullptr;
IDXGISwapChain* g_chain = nullptr;
ID3D11RenderTargetView* g_target = nullptr;

HWND g_overlay = nullptr;
HWND g_game = nullptr;
bool g_menu = false;
bool g_quit = false;
int g_toggle_key = VK_DELETE;
UINT g_width = 0;
UINT g_height = 0;

BOOL CALLBACK FindGameWindow(HWND window, LPARAM result) {
  DWORD process = 0;
  GetWindowThreadProcessId(window, &process);
  if (process != GetCurrentProcessId() || !IsWindowVisible(window)) return TRUE;

  wchar_t name[64] = {};
  GetClassNameW(window, name, 64);
  if (wcscmp(name, L"UnrealWindow") != 0) return TRUE;

  *reinterpret_cast<HWND*>(result) = window;
  return FALSE;
}

LRESULT CALLBACK Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
  if (ImGui::GetCurrentContext() != nullptr && g_menu &&
      ImGui_ImplWin32_WndProcHandler(window, message, wparam, lparam)) {
    return 1;
  }
  if (message == WM_SIZE && wparam != SIZE_MINIMIZED) {
    g_width = LOWORD(lparam);
    g_height = HIWORD(lparam);
    return 0;
  }
  if (message == WM_CLOSE || message == WM_DESTROY) {
    g_quit = true;
    return 0;
  }
  return DefWindowProcW(window, message, wparam, lparam);
}

bool CreateTarget() {
  ID3D11Texture2D* buffer = nullptr;
  if (FAILED(g_chain->GetBuffer(0, IID_PPV_ARGS(&buffer)))) return false;
  const HRESULT result = g_device->CreateRenderTargetView(buffer, nullptr, &g_target);
  buffer->Release();
  return SUCCEEDED(result);
}

bool CreateDevice() {
  DXGI_SWAP_CHAIN_DESC desc = {};
  desc.BufferCount = 2;
  desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  desc.OutputWindow = g_overlay;
  desc.SampleDesc.Count = 1;
  desc.Windowed = TRUE;
  desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

  const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
  const HRESULT result = D3D11CreateDeviceAndSwapChain(
      nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, ARRAYSIZE(levels),
      D3D11_SDK_VERSION, &desc, &g_chain, &g_device, nullptr, &g_context);
  return SUCCEEDED(result) && CreateTarget();
}

// Click-through until the menu opens, so the game keeps every input it would
// have received.
void SetClickThrough(bool enabled) {
  LONG_PTR style = GetWindowLongPtrW(g_overlay, GWL_EXSTYLE);
  if (enabled) {
    style |= WS_EX_TRANSPARENT | WS_EX_NOACTIVATE;
  } else {
    style &= ~(WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
  }
  SetWindowLongPtrW(g_overlay, GWL_EXSTYLE, style);
}

void TrackGameWindow() {
  RECT client = {};
  GetClientRect(g_game, &client);
  POINT origin = {0, 0};
  ClientToScreen(g_game, &origin);
  OffsetRect(&client, origin.x, origin.y);

  static RECT previous = {};
  if (EqualRect(&client, &previous) && GetWindow(g_overlay, GW_HWNDPREV) != nullptr) {
    // Another window took the top slot; reassert without moving or resizing.
    SetWindowPos(g_overlay, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    return;
  }
  if (EqualRect(&client, &previous)) return;

  SetWindowPos(g_overlay, HWND_TOPMOST, client.left, client.top, client.right - client.left,
               client.bottom - client.top, SWP_NOACTIVATE);
  previous = client;
}

void PollToggle() {
  static bool down = false;
  const bool pressed = (GetAsyncKeyState(g_toggle_key) & 0x8000) != 0;
  if (pressed && !down) {
    g_menu = !g_menu;
    SetClickThrough(!g_menu);
    if (g_menu) SetForegroundWindow(g_overlay);
  }
  down = pressed;
}

}  // namespace

void RunOverlay() {
  while (g_game == nullptr) {
    EnumWindows(FindGameWindow, reinterpret_cast<LPARAM>(&g_game));
    if (g_game == nullptr) Sleep(250);
  }

  const HINSTANCE instance = GetModuleHandleW(nullptr);
  WNDCLASSEXW cls = {sizeof(cls)};
  cls.lpfnWndProc = Proc;
  cls.hInstance = instance;
  cls.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
  cls.lpszClassName = kClassName;
  RegisterClassExW(&cls);

  g_overlay = CreateWindowExW(
      WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
      kClassName, L"", WS_POPUP, 0, 0, 100, 100, nullptr, nullptr, instance, nullptr);
  if (g_overlay == nullptr) {
    core::Log("overlay window failed: %lu", GetLastError());
    return;
  }

  // Black is the key colour, so anything the overlay does not draw shows the
  // game underneath without compositing the whole surface.
  SetLayeredWindowAttributes(g_overlay, RGB(0, 0, 0), 255, LWA_COLORKEY);
  MARGINS margins = {-1};
  DwmExtendFrameIntoClientArea(g_overlay, &margins);
  ShowWindow(g_overlay, SW_SHOWNOACTIVATE);

  if (!CreateDevice()) {
    core::Log("d3d11 device failed");
    DestroyWindow(g_overlay);
    return;
  }

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::GetIO().IniFilename = nullptr;
  ApplyTheme();
  ImGui_ImplWin32_Init(g_overlay);
  ImGui_ImplDX11_Init(g_device, g_context);
  core::Log("overlay running");

  UINT buffered_width = 0;
  UINT buffered_height = 0;
  while (!g_quit && IsWindow(g_game)) {
    MSG message;
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
      TranslateMessage(&message);
      DispatchMessageW(&message);
    }

    const HWND foreground = GetForegroundWindow();
    if (IsIconic(g_game) || (foreground != g_game && foreground != g_overlay)) {
      ShowWindow(g_overlay, SW_HIDE);
      Sleep(100);
      continue;
    }
    ShowWindow(g_overlay, SW_SHOWNOACTIVATE);
    TrackGameWindow();
    PollToggle();

    if (g_width == 0 || g_height == 0) {
      Sleep(16);
      continue;
    }
    if (g_width != buffered_width || g_height != buffered_height) {
      if (g_target != nullptr) {
        g_target->Release();
        g_target = nullptr;
      }
      g_chain->ResizeBuffers(0, g_width, g_height, DXGI_FORMAT_UNKNOWN, 0);
      if (!CreateTarget()) break;
      buffered_width = g_width;
      buffered_height = g_height;
    }

    // The game frees actors underneath this walk, so a fault drops one frame
    // instead of the process.
    if (!feature::Guard(&feature::Capture)) core::Log("capture faulted");

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    DrawWorld();
    if (g_menu) DrawMenu(&g_toggle_key);

    ImGui::Render();
    const float clear[4] = {0, 0, 0, 0};
    g_context->OMSetRenderTargets(1, &g_target, nullptr);
    g_context->ClearRenderTargetView(g_target, clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    g_chain->Present(1, 0);
  }

  ImGui_ImplDX11_Shutdown();
  ImGui_ImplWin32_Shutdown();
  ImGui::DestroyContext();
  if (g_target != nullptr) g_target->Release();
  if (g_chain != nullptr) g_chain->Release();
  if (g_context != nullptr) g_context->Release();
  if (g_device != nullptr) g_device->Release();
  DestroyWindow(g_overlay);
  UnregisterClassW(kClassName, instance);
}

bool MenuVisible() { return g_menu; }

}  // namespace render

cmake_minimum_required(VERSION 3.21)
project(vampir LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(imgui_dir "${CMAKE_SOURCE_DIR}/third_party/imgui")
if(NOT EXISTS "${imgui_dir}/imgui.cpp")
  message(FATAL_ERROR "imgui submodule missing. Run: git submodule update --init")
endif()

add_library(imgui STATIC
  "${imgui_dir}/imgui.cpp"
  "${imgui_dir}/imgui_draw.cpp"
  "${imgui_dir}/imgui_tables.cpp"
  "${imgui_dir}/imgui_widgets.cpp"
  "${imgui_dir}/backends/imgui_impl_dx11.cpp"
  "${imgui_dir}/backends/imgui_impl_win32.cpp"
)
target_include_directories(imgui PUBLIC "${imgui_dir}" "${imgui_dir}/backends")
target_compile_definitions(imgui PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX)

# Generated SDK from Dumper-7. The function files give direct member calls
# (GetBoneTransform, GetActorBounds, SetSkeletalMeshAsset) whose wrappers set
# FUNC_Native around ProcessEvent, which a hand-written param struct does not.
set(VAMPIR_SDK_DIR "$ENV{VAMPIR_SDK_DIR}" CACHE PATH "Path to Dumper-7 CppSDK")
if(NOT EXISTS "${VAMPIR_SDK_DIR}/SDK/Basic.cpp")
  message(FATAL_ERROR
    "VAMPIR_SDK_DIR must point at a Dumper-7 CppSDK directory containing "
    "SDK/Basic.cpp. Set it in the environment or pass -DVAMPIR_SDK_DIR=...")
endif()

add_library(vampir SHARED
  src/main.cc
  src/core/config.cc
  src/core/log.cc
  src/render/window.cc
  src/render/menu.cc
  src/render/theme.cc
  src/render/widgets.cc
  src/feature/camera.cc
  src/feature/esp.cc
  src/feature/guard.cc
  src/feature/world.cc
  src/feature/skin.cc
  src/sdk/unreal.cc
  "${VAMPIR_SDK_DIR}/SDK/Basic.cpp"
  "${VAMPIR_SDK_DIR}/SDK/CoreUObject_functions.cpp"
  "${VAMPIR_SDK_DIR}/SDK/Engine_functions.cpp"
  "${VAMPIR_SDK_DIR}/SDK/NnFramework_functions.cpp"
  src/tool/dump.cc
)
target_include_directories(vampir PRIVATE src "${VAMPIR_SDK_DIR}")
target_link_libraries(vampir PRIVATE imgui d3d11 dxgi dwmapi)

if(MSVC)
  target_compile_options(vampir PRIVATE /W3 /utf-8 /bigobj)
endif()

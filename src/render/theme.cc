#include "render/theme.h"

#include "imgui.h"

namespace render {

void ApplyTheme() {
  ImGuiStyle& style = ImGui::GetStyle();
  style.WindowRounding = 10;
  style.ChildRounding = 8;
  style.FrameRounding = 6;
  style.GrabRounding = 10;
  style.ScrollbarRounding = 6;
  style.WindowPadding = ImVec2(0, 0);
  style.FramePadding = ImVec2(8, 5);
  style.ItemSpacing = ImVec2(8, 7);
  style.ScrollbarSize = 10;
  style.WindowBorderSize = 0;
  style.ChildBorderSize = 0;
  style.GrabMinSize = 14;

  ImVec4* color = style.Colors;
  color[ImGuiCol_WindowBg] = ImVec4(0.08f, 0.09f, 0.11f, 0.97f);
  color[ImGuiCol_ChildBg] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
  color[ImGuiCol_Border] = ImVec4(0.18f, 0.20f, 0.25f, 0.40f);
  color[ImGuiCol_FrameBg] = ImVec4(0.13f, 0.14f, 0.18f, 1.00f);
  color[ImGuiCol_FrameBgHovered] = ImVec4(0.18f, 0.19f, 0.24f, 1.00f);
  color[ImGuiCol_FrameBgActive] = ImVec4(0.22f, 0.24f, 0.30f, 1.00f);
  color[ImGuiCol_Header] = ImVec4(0.15f, 0.16f, 0.21f, 1.00f);
  color[ImGuiCol_HeaderHovered] = ImVec4(0.22f, 0.38f, 0.76f, 0.75f);
  color[ImGuiCol_HeaderActive] = ImVec4(0.22f, 0.38f, 0.76f, 1.00f);
  color[ImGuiCol_Button] = ImVec4(0.15f, 0.16f, 0.21f, 1.00f);
  color[ImGuiCol_ButtonHovered] = ImVec4(0.22f, 0.38f, 0.76f, 0.75f);
  color[ImGuiCol_ButtonActive] = ImVec4(0.20f, 0.34f, 0.68f, 1.00f);
  color[ImGuiCol_SliderGrab] = ImVec4(0.80f, 0.83f, 0.90f, 1.00f);
  color[ImGuiCol_SliderGrabActive] = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
  color[ImGuiCol_Text] = ImVec4(0.82f, 0.85f, 0.90f, 1.00f);
  color[ImGuiCol_TextDisabled] = ImVec4(0.42f, 0.45f, 0.52f, 1.00f);
  color[ImGuiCol_ScrollbarBg] = ImVec4(0.06f, 0.07f, 0.09f, 0.50f);
  color[ImGuiCol_ScrollbarGrab] = ImVec4(0.20f, 0.22f, 0.28f, 1.00f);
  color[ImGuiCol_Separator] = ImVec4(0.18f, 0.20f, 0.25f, 0.40f);
}

}  // namespace render

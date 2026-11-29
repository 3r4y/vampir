#include "render/widgets.h"

#include <cstdio>

#include "imgui.h"
#include "imgui_internal.h"

namespace render {
namespace {

constexpr ImU32 kTrackOn = IM_COL32(76, 140, 255, 255);
constexpr ImU32 kTrackOff = IM_COL32(60, 63, 72, 255);
constexpr ImU32 kKnob = IM_COL32(255, 255, 255, 255);

// One eased value per widget id, so a toggle animates without owning state.
float Ease(ImGuiID id, float target) {
  static ImGuiStorage store;
  float value = store.GetFloat(id, target);
  value += (target - value) * ImGui::GetIO().DeltaTime * 12.0f;
  if (ImFabs(target - value) < 0.01f) value = target;
  store.SetFloat(id, value);
  return value;
}

void TrackStyle() {
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 1));
  ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, 16);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4);
  ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding, 8);
}

}  // namespace

bool Toggle(const char* label, bool* value) {
  ImGui::PushID(label);
  const float height = ImGui::GetFrameHeight() * 0.70f;
  const float width = height * 1.75f;
  const float radius = height * 0.5f;

  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(label);
  ImGui::SameLine(ImGui::GetContentRegionAvail().x - width);

  ImGuiWindow* window = ImGui::GetCurrentWindow();
  const ImGuiID id = window->GetID("##switch");
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  const ImRect box(origin, ImVec2(origin.x + width, origin.y + height));

  ImGui::ItemSize(box, 0);
  if (!ImGui::ItemAdd(box, id)) {
    ImGui::PopID();
    return false;
  }

  bool hovered = false;
  bool held = false;
  const bool pressed = ImGui::ButtonBehavior(box, id, &hovered, &held);
  if (pressed) *value = !*value;

  const float t = Ease(id, *value ? 1.0f : 0.0f);
  const ImU32 track = ImGui::GetColorU32(ImLerp(ImGui::ColorConvertU32ToFloat4(kTrackOff),
                                                ImGui::ColorConvertU32ToFloat4(kTrackOn), t));
  window->DrawList->AddRectFilled(box.Min, box.Max, track, radius);
  window->DrawList->AddCircleFilled(ImVec2(box.Min.x + radius + t * (width - height),
                                           box.Min.y + radius),
                                    radius - 1.5f, kKnob);
  ImGui::PopID();
  return pressed;
}

bool Slider(const char* label, float* value, float min, float max, const char* format) {
  ImGui::PushID(label);
  const float width = ImGui::GetContentRegionAvail().x;

  char text[32];
  std::snprintf(text, sizeof(text), format, *value);
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(label);
  ImGui::SameLine(width - ImGui::CalcTextSize(text).x);
  ImGui::TextDisabled("%s", text);

  TrackStyle();
  ImGui::SetNextItemWidth(width);
  const bool changed = ImGui::SliderFloat("##track", value, min, max, "");
  ImGui::PopStyleVar(4);
  ImGui::PopID();
  return changed;
}

void Section(const char* caption) {
  ImGui::Spacing();
  ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.58f, 0.65f, 1.0f));
  ImGui::TextUnformatted(caption);
  ImGui::PopStyleColor();
  ImGui::Separator();
  ImGui::Spacing();
}

}  // namespace render

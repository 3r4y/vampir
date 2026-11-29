#include "render/menu.h"

#include <windows.h>

#include <map>
#include <string>

#include "core/config.h"
#include "core/log.h"
#include "feature/esp.h"
#include "feature/skin.h"
#include "feature/world.h"
#include "imgui.h"
#include "render/widgets.h"
#include "tool/dump.h"

namespace render {
namespace {

constexpr float kSidebarWidth = 68.0f;
constexpr float kNavHeight = 80.0f;

struct Tab {
  const char* glyph;
  const char* label;
};

constexpr Tab kTabs[] = {{"V", "VISUALS"}, {"S", "SKIN"}, {"C", "CONFIG"}};
constexpr int kTabCount = static_cast<int>(sizeof(kTabs) / sizeof(kTabs[0]));

int g_page = 0;
char g_filter[128] = {};
std::string g_selected;

void Sidebar(const ImVec2& size) {
  ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.06f, 0.07f, 0.09f, 0.85f));
  ImGui::SetCursorPos(ImVec2(0, 0));
  ImGui::BeginChild("##nav", ImVec2(kSidebarWidth, size.y));

  ImDrawList* list = ImGui::GetWindowDrawList();
  const ImVec2 base = ImGui::GetWindowPos();

  for (int i = 0; i < kTabCount; ++i) {
    const float top = 12.0f + i * (kNavHeight + 10.0f);
    const bool active = g_page == i;

    ImGui::SetCursorScreenPos(ImVec2(base.x, base.y + top));
    ImGui::PushID(i);
    if (ImGui::InvisibleButton("##tab", ImVec2(kSidebarWidth, kNavHeight))) g_page = i;
    ImGui::PopID();

    if (active) {
      list->AddRectFilled(ImVec2(base.x, base.y + top + 14),
                          ImVec2(base.x + 3, base.y + top + kNavHeight - 14),
                          IM_COL32(76, 140, 255, 255));
      list->AddRectFilled(ImVec2(base.x + 4, base.y + top + 4),
                          ImVec2(base.x + kSidebarWidth - 4, base.y + top + kNavHeight - 4),
                          IM_COL32(76, 140, 255, 25), 6.0f);
    }

    const ImVec2 centre(base.x + kSidebarWidth * 0.5f, base.y + top + 28.0f);
    list->AddCircleFilled(centre, 16.0f,
                          active ? IM_COL32(76, 140, 255, 50) : IM_COL32(50, 53, 62, 180));

    const ImVec2 glyph = ImGui::CalcTextSize(kTabs[i].glyph);
    list->AddText(ImVec2(centre.x - glyph.x * 0.5f, centre.y - glyph.y * 0.5f),
                  active ? IM_COL32(76, 140, 255, 255) : IM_COL32(140, 145, 160, 255),
                  kTabs[i].glyph);

    const ImVec2 caption = ImGui::CalcTextSize(kTabs[i].label);
    list->AddText(ImVec2(base.x + (kSidebarWidth - caption.x) * 0.5f, base.y + top + 50.0f),
                  active ? IM_COL32(200, 210, 230, 255) : IM_COL32(100, 105, 120, 255),
                  kTabs[i].label);
  }

  ImGui::EndChild();
  ImGui::PopStyleColor();
}

void VisualsPage() {
  core::Config& cfg = core::Settings();

  Section("GENERAL");
  Toggle("Boxes", &cfg.boxes);
  Toggle("Bones", &cfg.bones);
  Toggle("Names", &cfg.labels);
  ImGui::Spacing();
  Slider("Draw distance", &cfg.draw_distance_m, 10.0f, 500.0f);
  Slider("Bone distance", &cfg.bone_distance_m, 10.0f, 150.0f);

  Section("TARGETS");
  Toggle("Players", &cfg.players);
  Toggle("NPCs", &cfg.npcs);
}

void SkinPage() {
  Section("COSTUMES");

  ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 90.0f);
  ImGui::InputTextWithHint("##filter", "filter", g_filter, sizeof(g_filter));
  ImGui::SameLine();
  if (ImGui::Button("Scan", ImVec2(80, 0))) feature::ScanCostumes();

  ImGui::Spacing();

  // Group parts by set so one row equals one wearable outfit.
  std::map<std::string, int> sets;
  for (const feature::Costume& item : feature::Catalog()) {
    if (g_filter[0] != '\0' && item.set.find(g_filter) == std::string::npos) continue;
    ++sets[item.set];
  }

  ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.10f, 0.11f, 0.14f, 0.70f));
  ImGui::BeginChild("##sets", ImVec2(0, -70));
  for (const auto& [name, parts] : sets) {
    if (ImGui::Selectable(name.c_str(), g_selected == name, 0, ImVec2(0, 28))) g_selected = name;
    ImGui::SameLine(ImGui::GetContentRegionAvail().x - 30.0f);
    ImGui::TextDisabled("%d", parts);
  }
  ImGui::EndChild();
  ImGui::PopStyleColor();

  ImGui::Spacing();
  if (ImGui::Button("Restore", ImVec2(120, 30))) feature::RestoreAll();
  ImGui::SameLine(ImGui::GetContentRegionAvail().x - 120.0f);
  ImGui::BeginDisabled(g_selected.empty());
  if (ImGui::Button("Apply", ImVec2(120, 30))) feature::ApplySet(g_selected);
  ImGui::EndDisabled();

  ImGui::TextDisabled("%s", feature::Status().c_str());

  Section("MOUNT SKIN");
  if (ImGui::Button("Scan Mounts", ImVec2(120, 0))) feature::ScanMounts();
  ImGui::SameLine();
  ImGui::TextDisabled("%d mounts", static_cast<int>(feature::MountCatalog().size()));

  static std::string selected_mount;
  ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.10f, 0.11f, 0.14f, 0.70f));
  ImGui::BeginChild("##mounts", ImVec2(0, 120));
  for (const feature::MountSkin& m : feature::MountCatalog()) {
    if (ImGui::Selectable(m.name.c_str(), selected_mount == m.name, 0, ImVec2(0, 22)))
      selected_mount = m.name;
  }
  ImGui::EndChild();
  ImGui::PopStyleColor();

  if (ImGui::Button("Apply Mount", ImVec2(120, 28))) feature::ApplyMount(selected_mount);
  ImGui::SameLine();
  if (ImGui::Button("Restore Mount", ImVec2(120, 28))) feature::RestoreMount();
}

void ConfigPage(int* toggle_key) {
  Section("OVERLAY");

  static bool rebinding = false;
  char name[64] = {};
  GetKeyNameTextA(static_cast<LONG>(MapVirtualKeyW(*toggle_key, MAPVK_VK_TO_VSC) << 16), name,
                  sizeof(name));

  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted("Toggle key");
  ImGui::SameLine(ImGui::GetContentRegionAvail().x - 100.0f);
  if (ImGui::Button(rebinding ? "press..." : name, ImVec2(96, 0))) rebinding = true;

  if (rebinding) {
    for (int key = VK_BACK; key < 256; ++key) {
      if (GetAsyncKeyState(key) & 1) {
        *toggle_key = key;
        rebinding = false;
        break;
      }
    }
  }

  Section("STATUS");
  const auto snapshot = feature::Latest();
  int skeletons = 0;
  if (snapshot != nullptr) {
    for (const feature::ActorView& actor : snapshot->actors) {
      if (!actor.bones.empty()) ++skeletons;
    }
  }
  ImGui::TextDisabled("pawns in level   %d", snapshot ? snapshot->actor_count : 0);
  ImGui::TextDisabled("in range         %d",
                      snapshot ? static_cast<int>(snapshot->actors.size()) : 0);
  ImGui::TextDisabled("with skeleton    %d", skeletons);

  Section("DUMP");

  static std::string result;
  ImGui::TextDisabled("Writes next to the game executable.");
  ImGui::Spacing();
  if (ImGui::Button("Objects", ImVec2(120, 28))) result = tool::DumpObjects("vampir-objects.txt");
  ImGui::SameLine();
  if (ImGui::Button("Names", ImVec2(120, 28))) result = tool::DumpNames("vampir-names.txt");
  if (!result.empty()) ImGui::TextDisabled("%s", result.c_str());
}

}  // namespace

void DrawWorld() { feature::DrawEsp(); }

void DrawMenu(int* toggle_key) {
  ImGui::SetNextWindowSize(ImVec2(620, 440), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowPos(ImVec2(80, 80), ImGuiCond_FirstUseEver);
  ImGui::Begin("##vampir", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar);

  const ImVec2 size = ImGui::GetWindowSize();
  Sidebar(size);

  ImGui::SetCursorPos(ImVec2(kSidebarWidth + 1.0f, 0));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 16));
  ImGui::BeginChild("##page", ImVec2(size.x - kSidebarWidth - 1.0f, size.y));

  switch (g_page) {
    case 0: VisualsPage(); break;
    case 1: SkinPage(); break;
    default: ConfigPage(toggle_key); break;
  }

  ImGui::EndChild();
  ImGui::PopStyleVar();
  ImGui::End();
}

}  // namespace render

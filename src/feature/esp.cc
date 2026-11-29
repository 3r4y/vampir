#include "feature/esp.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/config.h"
#include "feature/camera.h"
#include "feature/world.h"
#include "imgui.h"

namespace feature {
namespace {

// Corner index = x bit 0 | y bit 1 | z bit 2; twelve real box edges.
constexpr int kEdges[][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3},
                             {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};

bool Enabled(ActorKind kind, const core::Config& cfg) {
  return kind == ActorKind::kPlayer ? cfg.players : cfg.npcs;
}

ImU32 Color(const ActorView& actor) {
  if (actor.kind == ActorKind::kPlayer) return IM_COL32(255, 0, 0, 255);
  if (actor.in_combat) return IM_COL32(255, 165, 0, 255);
  return IM_COL32(0, 255, 0, 255);
}

// Liang-Barsky, after dropping segments that cross behind the camera. A bone
// whose far end projects to infinity would otherwise cross the whole screen.
bool ClipLine(const Camera& camera, const sdk::Vector& a, const sdk::Vector& b, Point* pa,
              Point* pb) {
  // Try both endpoints first; if both project, we are done.
  bool a_ok = camera.Project(a, pa);
  bool b_ok = camera.Project(b, pb);
  if (a_ok && b_ok) return true;
  if (!a_ok && !b_ok) return false;

  // One is behind the near plane. Lerp to the threshold.
  const double da = camera.Depth(a);
  const double db = camera.Depth(b);
  if (da < 1.0 && db < 1.0) return false;

  if (da < 1.0) {
    const double t = (1.0 - da) / (db - da);
    const sdk::Vector mid{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t,
                          a.z + (b.z - a.z) * t};
    a_ok = camera.Project(mid, pa);
  } else {
    const double t = (1.0 - db) / (da - db);
    const sdk::Vector mid{b.x + (a.x - b.x) * t, b.y + (a.y - b.y) * t,
                          b.z + (a.z - b.z) * t};
    b_ok = camera.Project(mid, pb);
  }
  return a_ok && b_ok;
}

void DrawOne(ImDrawList* draw, const Camera& camera, const ActorView& actor,
             const core::Config& cfg) {
  if (!Enabled(actor.kind, cfg)) return;

  const double metres = camera.DistanceTo(actor.location);
  if (metres > cfg.draw_distance_m) return;

  const ImU32 color = Color(actor);
  Point anchor{};
  bool has_anchor = false;

  // Box edges and bones share the outline: black underlay, colour on top.
  auto line = [&](const sdk::Vector& a, const sdk::Vector& b, float thickness) {
    Point p, q;
    if (!ClipLine(camera, a, b, &p, &q)) return;
    draw->AddLine({p.x, p.y}, {q.x, q.y}, IM_COL32(0, 0, 0, 190), thickness + 2);
    draw->AddLine({p.x, p.y}, {q.x, q.y}, color, thickness);
  };

  // 3D box from GetActorBounds.
  if (cfg.boxes && actor.bounds_valid) {
    sdk::Vector corners[8];
    for (int c = 0; c < 8; ++c) {
      corners[c] = {actor.box_origin.x + ((c & 1) ? actor.box_extent.x : -actor.box_extent.x),
                    actor.box_origin.y + ((c & 2) ? actor.box_extent.y : -actor.box_extent.y),
                    actor.box_origin.z + ((c & 4) ? actor.box_extent.z : -actor.box_extent.z)};
    }
    for (const auto& edge : kEdges) line(corners[edge[0]], corners[edge[1]], 1.25f);

    // Anchor = topmost projected corner.
    for (int c = 0; c < 8; ++c) {
      Point p;
      if (camera.Project(corners[c], &p) && (!has_anchor || p.y < anchor.y)) {
        anchor = p;
        has_anchor = true;
      }
    }
  }

  if (!has_anchor) has_anchor = camera.Project(actor.location, &anchor);

  // Skeleton.
  if (cfg.bones && metres <= cfg.bone_distance_m) {
    for (const Bone& bone : actor.bones) {
      if (bone.parent < 0 || static_cast<size_t>(bone.parent) >= actor.bones.size()) continue;
      line(bone.world, actor.bones[bone.parent].world, 1.5f);
    }
  }

  // Name and distance over a dark rect, anchored to the top of the box.
  if (cfg.labels && has_anchor) {
    char text[256];
    std::snprintf(text, sizeof(text), "%.190s  %.0fm", actor.name.c_str(), metres);
    const ImVec2 size = ImGui::CalcTextSize(text);
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float x =
        std::clamp(anchor.x - size.x * 0.5f, 2.0f, std::max(2.0f, screen.x - size.x - 2));
    const float y = std::max(2.0f, anchor.y - size.y - 5);
    draw->AddRectFilled({x - 3, y - 2}, {x + size.x + 3, y + size.y + 2},
                        IM_COL32(8, 12, 18, 205), 3);
    draw->AddText({x, y}, color, text);
  }
}

}  // namespace

void DrawEsp() {
  std::shared_ptr<const Snapshot> snapshot = Latest();
  if (snapshot == nullptr || !snapshot->valid) return;

  const ImGuiIO& io = ImGui::GetIO();
  const Camera camera(snapshot->eye, snapshot->look, snapshot->fov, io.DisplaySize.x,
                      io.DisplaySize.y);
  const core::Config& cfg = core::Settings();
  ImDrawList* draw = ImGui::GetBackgroundDrawList();

  for (const ActorView& actor : snapshot->actors) DrawOne(draw, camera, actor, cfg);
}

}  // namespace feature
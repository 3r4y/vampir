#ifndef VAMPIR_RENDER_MENU_H_
#define VAMPIR_RENDER_MENU_H_

namespace render {

// Background pass: boxes, bones and labels on the ImGui background draw list.
void DrawWorld();

// Foreground pass: the sidebar window. `toggle_key` is rebindable in place.
void DrawMenu(int* toggle_key);

}  // namespace render

#endif  // VAMPIR_RENDER_MENU_H_

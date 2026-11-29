#ifndef VAMPIR_RENDER_WINDOW_H_
#define VAMPIR_RENDER_WINDOW_H_

namespace render {

// Owns a layered, click-through window pinned over the game client area and
// runs the frame loop until the game exits. Blocks; call it on its own thread.
void RunOverlay();

bool MenuVisible();

}  // namespace render

#endif  // VAMPIR_RENDER_WINDOW_H_

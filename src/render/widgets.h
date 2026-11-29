#ifndef VAMPIR_RENDER_WIDGETS_H_
#define VAMPIR_RENDER_WIDGETS_H_

namespace render {

// Label on the left, pill switch on the right. Returns true on the frame the
// value flips.
bool Toggle(const char* label, bool* value);

// Label and value on one line, full-width track underneath.
bool Slider(const char* label, float* value, float min, float max, const char* format = "%.0f");

// Uppercase caption with a rule underneath.
void Section(const char* caption);

}  // namespace render

#endif  // VAMPIR_RENDER_WIDGETS_H_

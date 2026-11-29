#ifndef VAMPIR_CORE_LOG_H_
#define VAMPIR_CORE_LOG_H_

namespace core {

// Appends a line to vampir.log next to the game executable. Used to trace the
// hook path, where a debugger cannot attach.
void Log(const char* format, ...);

}  // namespace core

#endif  // VAMPIR_CORE_LOG_H_

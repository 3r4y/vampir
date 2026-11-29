#include "core/log.h"

#include <cstdarg>
#include <cstdio>

namespace core {

void Log(const char* format, ...) {
  std::FILE* file = nullptr;
  if (fopen_s(&file, "vampir.log", "a") != 0 || file == nullptr) return;

  va_list args;
  va_start(args, format);
  std::vfprintf(file, format, args);
  va_end(args);

  std::fputc('\n', file);
  std::fclose(file);
}

}  // namespace core

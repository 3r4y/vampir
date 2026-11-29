#include "core/config.h"

namespace core {

Config& Settings() {
  static Config instance;
  return instance;
}

}  // namespace core

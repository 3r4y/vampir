#ifndef VAMPIR_CORE_CONFIG_H_
#define VAMPIR_CORE_CONFIG_H_

namespace core {

struct Config {
  bool boxes = true;
  bool bones = true;
  bool labels = true;
  bool players = true;
  bool npcs = true;

  float draw_distance_m = 200.0f;
  float bone_distance_m = 50.0f;
};

Config& Settings();

}  // namespace core

#endif  // VAMPIR_CORE_CONFIG_H_

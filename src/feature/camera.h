#ifndef VAMPIR_FEATURE_CAMERA_H_
#define VAMPIR_FEATURE_CAMERA_H_

#include "sdk/unreal.h"

namespace feature {

struct Point {
  float x = 0.0f;
  float y = 0.0f;
};

// Builds the view basis once per frame, then projects without rebuilding it.
class Camera {
 public:
  Camera(const sdk::Vector& location, const sdk::Rotator& rotation, float fov, float width,
         float height);

  // Returns false when the point is behind the near plane or off screen.
  bool Project(const sdk::Vector& world, Point* screen) const;

  double DistanceTo(const sdk::Vector& world) const;

  // Signed distance along the view axis; the clipper needs it to find where
  // a segment crosses the near plane.
  double Depth(const sdk::Vector& world) const;

 private:
  sdk::Vector location_;
  sdk::Vector forward_;
  sdk::Vector right_;
  sdk::Vector up_;
  float half_width_ = 0.0f;
  float half_height_ = 0.0f;
  float plane_distance_ = 0.0f;
};

}  // namespace feature

#endif  // VAMPIR_FEATURE_CAMERA_H_

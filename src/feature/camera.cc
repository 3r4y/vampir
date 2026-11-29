#include "feature/camera.h"

#include <cmath>

namespace feature {
namespace {

constexpr double kDegToRad = 3.14159265358979323846 / 180.0;

double Dot(const sdk::Vector& a, const sdk::Vector& b) {
  return a.x * b.x + a.y * b.y + a.z * b.z;
}

sdk::Vector Sub(const sdk::Vector& a, const sdk::Vector& b) {
  return sdk::Vector{a.x - b.x, a.y - b.y, a.z - b.z};
}

}  // namespace

Camera::Camera(const sdk::Vector& location, const sdk::Rotator& rotation, float fov, float width,
               float height)
    : location_(location), half_width_(width * 0.5f), half_height_(height * 0.5f) {
  const double pitch = rotation.pitch * kDegToRad;
  const double yaw = rotation.yaw * kDegToRad;
  const double roll = rotation.roll * kDegToRad;

  const double sp = std::sin(pitch);
  const double cp = std::cos(pitch);
  const double sy = std::sin(yaw);
  const double cy = std::cos(yaw);
  const double sr = std::sin(roll);
  const double cr = std::cos(roll);

  forward_ = {cp * cy, cp * sy, sp};
  right_ = {sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp};
  up_ = {-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp};

  plane_distance_ = half_width_ / std::tan(fov * 0.5f * static_cast<float>(kDegToRad));
}

bool Camera::Project(const sdk::Vector& world, Point* screen) const {
  const sdk::Vector delta = Sub(world, location_);
  const double depth = Dot(delta, forward_);
  if (depth < 1.0) return false;

  const double scale = plane_distance_ / depth;
  screen->x = half_width_ + static_cast<float>(Dot(delta, right_) * scale);
  screen->y = half_height_ - static_cast<float>(Dot(delta, up_) * scale);
  return screen->x > -half_width_ && screen->x < half_width_ * 3.0f && screen->y > -half_height_ &&
         screen->y < half_height_ * 3.0f;
}

double Camera::Depth(const sdk::Vector& world) const {
  return Dot(Sub(world, location_), forward_);
}

double Camera::DistanceTo(const sdk::Vector& world) const {
  const sdk::Vector delta = Sub(world, location_);
  return std::sqrt(Dot(delta, delta)) * 0.01;  // centimetres to metres
}

}  // namespace feature

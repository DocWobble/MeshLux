#pragma once
#include "editing.hpp"
namespace meshmixer::recovered {
enum class SculptBrush { Inflate, Smooth, Drag };
struct SculptOptions {
  SculptBrush brush = SculptBrush::Inflate;
  std::uint32_t seed_face = 0;
  std::array<float,3> center{};
  std::array<float,3> drag{};
  float radius = 1, strength = .25f;
  bool invert = false, hold_boundary = true;
  FaceSelection selection; // Empty permits the whole connected surface.
};
struct SculptResult {
  std::unique_ptr<Mesh> mesh;
  FaceSelection selection;
  unsigned moved_vertices = 0;
};
SculptResult sculpt_stamp(const Mesh&, const SculptOptions&);
}

#include "original_image.hpp"
#include "solid_queries.hpp"
#include <cmath>
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
struct Geometry {
  void **table;
  std::vector<SolidDoubleTriangle> triangles;
};
void __attribute__((ms_abi)) get_triangle(Geometry *self, unsigned id,
                                          double *out, unsigned) {
  std::memcpy(out, self->triangles.at(id).data(), 72);
}
struct SetNode {
  SetNode *left, *parent, *right;
  unsigned char color, isnil;
  unsigned short pad;
  unsigned id;
};
struct Octant {
  void *parent;
  std::array<float, 6> bounds;
  void *children[8];
  SetNode *set;
};
static_assert(offsetof(Octant, set) == 0x60 && offsetof(SetNode, id) == 0x1c);
template <class T> struct RawVector {
  T *begin, *end, *capacity;
};
float __attribute__((ms_abi)) sqrt_float(float x) { return std::sqrt(x); }
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("sqrtf", &sqrt_float);
    using Ray = void(__attribute__((ms_abi)) *)(
        void *, Octant *, const float *, unsigned, RawVector<SolidRayHit> *);
    using Nearest = bool(__attribute__((ms_abi)) *)(
        void *, Octant *, const float *, float *, float *, unsigned *);
    auto ray = image.function<Ray>(0x670a40);
    auto nearest = image.function<Nearest>(0x6726f0);
    void *table[9] = {};
    table[8] = reinterpret_cast<void *>(&get_triangle);
    Geometry geometry{table, {}};
    alignas(8) std::array<std::byte, 0xa0> tree{};
    void *geometryPointer = &geometry;
    std::memcpy(tree.data() + 0x48, &geometryPointer, 8);
    std::mt19937 random(0x6726f0);
    std::uniform_real_distribution<float> coordinate(-10, 10);
    unsigned hits = 0;
    for (unsigned trial = 0; trial < 10000; ++trial) {
      unsigned count = 1 + random() % 8;
      geometry.triangles.resize(count);
      std::vector<SetNode> nodes(count);
      SetNode sentinel{};
      sentinel.isnil = 1;
      for (unsigned i = 0; i < count; ++i) {
        nodes[i] = {&sentinel,
                    i ? &nodes[i - 1] : &sentinel,
                    i + 1 < count ? &nodes[i + 1] : &sentinel,
                    0,
                    0,
                    0,
                    i};
        for (auto &p : geometry.triangles[i])
          for (auto &v : p)
            v = coordinate(random);
      }
      sentinel.left = &nodes[0];
      sentinel.parent = &nodes[0];
      sentinel.right = &nodes.back();
      Octant leaf{nullptr, {-100, -100, -100, 100, 100, 100}, {}, &sentinel};
      SolidPoint point{coordinate(random), coordinate(random),
                       coordinate(random)};
      unsigned axis = random() % 3;
      if (trial % 17 == 0)
        for (unsigned a = 0; a < 3; ++a)
          point[a] = float(geometry.triangles[0][trial % 3][a]);
      std::vector<SolidRayHit> buffer(100);
      RawVector<SolidRayHit> output{buffer.data(), buffer.data(),
                                    buffer.data() + buffer.size()};
      ray(tree.data(), &leaf, point.data(), axis, &output);
      std::vector<SolidRayHit> native;
      for (unsigned i = 0; i < count; ++i)
        if (auto hit =
                solid_axis_triangle(point, axis, geometry.triangles[i], i))
          native.push_back(*hit);
      hits += native.size();
      if (size_t(output.end - output.begin) != native.size() ||
          (!native.empty() && std::memcmp(output.begin, native.data(),
                                          native.size() * sizeof(SolidRayHit))))
        throw std::runtime_error("Original/native leaf rays differ at trial " +
                                 std::to_string(trial));
      SolidNearestTriangle reference, nativeNearest;
      bool found =
          nearest(tree.data(), &leaf, point.data(), reference.point.data(),
                  &reference.distance, &reference.triangle);
      for (unsigned i = 0; i < count; ++i)
        solid_update_nearest(point, geometry.triangles[i], i, nativeNearest);
      if (!found || reference.triangle != nativeNearest.triangle ||
          std::memcmp(&reference.distance, &nativeNearest.distance, 4) ||
          std::memcmp(reference.point.data(), nativeNearest.point.data(), 12))
        throw std::runtime_error(
            "Original/native leaf nearest differs at trial " +
            std::to_string(trial));
    }
    std::cout << "10000 original/native spatial leaves match nearest float "
                 "results and "
              << hits << " axis-ray hit records\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

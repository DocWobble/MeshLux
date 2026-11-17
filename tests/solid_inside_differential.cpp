#include "original_image.hpp"
#include "solid_queries.hpp"
#include <cmath>
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
std::mt19937 generator;
unsigned draws;
unsigned next_random() {
  ++draws;
  return generator() % 32768;
}
int __attribute__((ms_abi)) random_original() { return next_random(); }
double __attribute__((ms_abi)) square_root(double x) { return std::sqrt(x); }
double __attribute__((ms_abi)) cosine(double x) { return std::cos(x); }
double __attribute__((ms_abi)) sine(double x) { return std::sin(x); }
double __attribute__((ms_abi)) arctangent(double x) { return std::atan(x); }
int __attribute__((ms_abi)) finite_double(double x) { return std::isfinite(x); }
template <class T> struct RawVector {
  T *begin, *end, *capacity;
};
struct Geometry {
  void **table;
  std::vector<SolidDoubleTriangle> triangles;
};
Geometry *geometry;
std::vector<unsigned> triangleQueries;
SolidDoubleTriangle get_triangle(unsigned id) {
  triangleQueries.push_back(id);
  return geometry->triangles.at(id);
}
void __attribute__((ms_abi)) triangle_original(void *, unsigned id, double *out,
                                               unsigned) {
  auto t = get_triangle(id);
  std::memcpy(out, t.data(), 72);
}
struct RayQuery {
  SolidPoint point, direction;
  unsigned kind;
  bool operator==(const RayQuery &other) const {
    return point == other.point && direction == other.direction &&
           kind == other.kind;
  }
};
std::vector<RayQuery> queries;
unsigned sequence;
std::vector<SolidRayHit> hit_list(const SolidPoint &p, const SolidPoint &d,
                                  unsigned kind) {
  queries.push_back({p, d, kind});
  unsigned id = sequence++;
  std::vector<SolidRayHit> hits;
  for (unsigned i = 0, n = id % 7; i < n; ++i)
    hits.push_back({p, (id + i) % unsigned(geometry->triangles.size())});
  return hits;
}
std::vector<SolidRayHit> axis_ray(const SolidPoint &p, unsigned axis) {
  SolidPoint d{};
  d[axis] = 1;
  return hit_list(p, d, axis);
}
std::vector<SolidRayHit> ray(const SolidPoint &p, const SolidPoint &d) {
  return hit_list(p, d, 3);
}
std::optional<SolidRayHit> first(const SolidPoint &p, const SolidPoint &d) {
  auto hits = hit_list(p, d, 4);
  if (hits.empty())
    return {};
  return hits.front();
}
void fill(RawVector<SolidRayHit> *out, const std::vector<SolidRayHit> &hits) {
  size_t capacity = out->begin ? out->capacity - out->begin : 0;
  if (capacity < hits.size()) {
    if (out->begin)
      original_test::release(out->begin);
    out->begin =
        static_cast<SolidRayHit *>(original_test::allocate(hits.size() * 16));
    out->capacity = out->begin + hits.size();
  }
  if (!hits.empty())
    std::memcpy(out->begin, hits.data(), hits.size() * 16);
  out->end = out->begin ? out->begin + hits.size() : nullptr;
}
void __attribute__((ms_abi)) axis_original(void *, const float *p,
                                           unsigned axis,
                                           RawVector<SolidRayHit> *out, bool) {
  fill(out, axis_ray({p[0], p[1], p[2]}, axis));
}
void __attribute__((ms_abi)) ray_original(void *, const float *p,
                                          const float *d,
                                          RawVector<SolidRayHit> *out, bool) {
  fill(out, ray({p[0], p[1], p[2]}, {d[0], d[1], d[2]}));
}
bool __attribute__((ms_abi)) first_original(void *, const float *p,
                                            const float *d, void *out,
                                            unsigned *id) {
  auto hit = first({p[0], p[1], p[2]}, {d[0], d[1], d[2]});
  if (!hit)
    return false;
  *id = hit->triangle;
  std::memset(out, 0, 24);
  return true;
}
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("rand", &random_original);
    image.bind_import("sqrt", &square_root);
    image.bind_import("cos", &cosine);
    image.bind_import("sin", &sine);
    image.bind_import("atan", &arctangent);
    image.bind_import("_finite", &finite_double);
    using Initialize = void(__attribute__((ms_abi)) *)();
    image.function<Initialize>(0x111b0)();
    image.function<Initialize>(0x11240)();
    using Generate = void(__attribute__((ms_abi)) *)(int, double *);
    auto generate = image.function<Generate>(0xa3f2c0);
    for (unsigned i = 0; i < 10000; ++i) {
      generator.seed(i);
      draws = 0;
      SolidDoublePoint original;
      generate(3, original.data());
      unsigned referenceDraws = draws;
      generator.seed(i);
      draws = 0;
      auto native = solid_random_direction(next_random);
      if (std::memcmp(original.data(), native.data(), 24) ||
          draws != referenceDraws)
        throw std::runtime_error("Original/native random directions differ");
    }
    void *geometryTable[9] = {};
    geometryTable[8] = reinterpret_cast<void *>(&triangle_original);
    Geometry g{geometryTable, {}};
    geometry = &g;
    std::mt19937 random(0x6766d0);
    std::uniform_real_distribution<double> coordinate(-5, 5);
    g.triangles.resize(20);
    for (auto &t : g.triangles)
      for (auto &p : t)
        for (double &v : p)
          v = coordinate(random);
    g.triangles.back() = {};
    void *table[20] = {};
    table[3] = reinterpret_cast<void *>(&first_original);
    table[18] = reinterpret_cast<void *>(&ray_original);
    table[19] = reinterpret_cast<void *>(&axis_original);
    void **vt = table;
    alignas(8) std::array<std::byte, 0x50> tree{};
    std::memcpy(tree.data(), &vt, 8);
    void *geometryPointer = &g;
    std::memcpy(tree.data() + 0x48, &geometryPointer, 8);
    using Inside = bool(__attribute__((ms_abi)) *)(void *, const float *,
                                                   unsigned, unsigned);
    auto inside = image.function<Inside>(0x6766d0);
    unsigned results = 0;
    for (unsigned trial = 0; trial < 10000; ++trial) {
      SolidPoint p{float(coordinate(random)), float(coordinate(random)),
                   float(coordinate(random))};
      unsigned count = random() % 8, mode = trial % 4, seed = random(),
               start = random() % 7;
      generator.seed(seed);
      draws = 0;
      sequence = start;
      queries.clear();
      triangleQueries.clear();
      bool original = inside(tree.data(), p.data(), count, mode);
      auto referenceQueries = queries;
      auto referenceTriangles = triangleQueries;
      unsigned referenceDraws = draws;
      generator.seed(seed);
      draws = 0;
      sequence = start;
      queries.clear();
      triangleQueries.clear();
      bool native = solid_classify_inside(p, count, mode, axis_ray, ray, first,
                                          get_triangle, next_random);
      if (original != native || queries != referenceQueries ||
          triangleQueries != referenceTriangles || draws != referenceDraws)
        throw std::runtime_error(
            "Original/native inside voting differs at trial " +
            std::to_string(trial) + " mode " + std::to_string(mode));
      results += native;
    }
    std::cout << "10000 original/native random directions and 10000 inside "
                 "classifications match all modes, query traces and random "
                 "consumption; "
              << results << " inside votes\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

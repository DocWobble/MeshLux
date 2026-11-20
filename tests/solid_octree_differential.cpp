#include "mesh_fixtures.hpp"
#include "original_image.hpp"
#include "solid_octree.hpp"
#include <cmath>
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
void __attribute__((ms_abi)) critical(void *) {}
int __attribute__((ms_abi)) finite_double(double v) { return std::isfinite(v); }
unsigned random_state, random_calls;
int __attribute__((ms_abi)) crt_random() {
  ++random_calls;
  random_state = random_state * 214013u + 2531011u;
  return (random_state >> 16) & 32767;
}
double __attribute__((ms_abi)) sqrt_double(double x) { return std::sqrt(x); }
double __attribute__((ms_abi)) cos_double(double x) { return std::cos(x); }
double __attribute__((ms_abi)) sin_double(double x) { return std::sin(x); }
double __attribute__((ms_abi)) atan_double(double x) { return std::atan(x); }
struct Geometry {
  void **table;
  std::vector<std::array<SolidPoint, 3>> triangles;
};
void __attribute__((ms_abi)) get_float(Geometry *self, unsigned id, float *out,
                                       unsigned) {
  std::memcpy(out, self->triangles.at(id).data(), 36);
}
void __attribute__((ms_abi)) get_double(Geometry *self, unsigned id,
                                        double *out, unsigned) {
  const auto &t = self->triangles.at(id);
  for (unsigned v = 0; v < 3; ++v)
    for (unsigned a = 0; a < 3; ++a)
      out[v * 3 + a] = t[v][a];
}
float __attribute__((ms_abi)) sqrt_float(float v) { return std::sqrt(v); }
template <class T> struct RawVector {
  T *begin, *end, *capacity;
};
struct SetNode {
  SetNode *left, *parent, *right;
  unsigned char color, isnil;
  unsigned short pad;
  unsigned id;
};
struct OriginalNode {
  short depth, coordinates[3];
  std::array<float, 6> bounds;
  OriginalNode *children[8];
  SetNode *set;
  size_t count;
};
void compare(const OriginalNode *original, const SolidOctreeNode &native) {
  if (original->depth != native.depth ||
      std::memcmp(original->bounds.data(), native.bounds.data(), 24))
    throw std::runtime_error("Original/native octree bounds or depth differ");
  for (unsigned a = 0; a < 3; ++a)
    if (original->coordinates[a] != native.coordinates[a])
      throw std::runtime_error("Original/native octree indices differ");
  std::vector<unsigned> ids;
  auto *sentinel = original->set, *it = sentinel->left;
  while (it != sentinel) {
    ids.push_back(it->id);
    if (!it->right->isnil) {
      it = it->right;
      while (!it->left->isnil)
        it = it->left;
    } else {
      auto *parent = it->parent;
      while (!parent->isnil && it == parent->right) {
        it = parent;
        parent = parent->parent;
      }
      it = parent;
    }
  }
  if (ids != native.triangles)
    throw std::runtime_error("Original/native octree membership differs");
  for (unsigned c = 0; c < 8; ++c) {
    if (bool(original->children[c]) != bool(native.children[c]))
      throw std::runtime_error("Original/native octree children differ");
    if (original->children[c])
      compare(original->children[c], *native.children[c]);
  }
}
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("InitializeCriticalSection", &critical);
    image.bind_import("EnterCriticalSection", &critical);
    image.bind_import("LeaveCriticalSection", &critical);
    image.bind_import("_finite", &finite_double);
    image.bind_import("sqrtf", &sqrt_float);
    image.bind_import("rand", &crt_random);
    image.bind_import("sqrt", &sqrt_double);
    image.bind_import("cos", &cos_double);
    image.bind_import("sin", &sin_double);
    image.bind_import("atan", &atan_double);
    using Initialize = void(__attribute__((ms_abi)) *)();
    image.function<Initialize>(0x111b0)();
    image.function<Initialize>(0x11240)();
    using Classify = bool(__attribute__((ms_abi)) *)(void *, const float *,
                                                     unsigned, unsigned);
    auto classify = image.function<Classify>(0x6766d0);
    using Construct = void(__attribute__((ms_abi)) *)(void *);
    using Allocate = OriginalNode *(__attribute__((ms_abi)) *)(void *);
    using Reserve = void(__attribute__((ms_abi)) *)(void *, unsigned long long);
    using Insert = void(__attribute__((ms_abi)) *)(void *, unsigned, bool);
    auto construct = image.function<Construct>(0x66d320);
    auto allocate = image.function<Allocate>(0x674030);
    auto reserve = image.function<Reserve>(0x679e40);
    auto insert = image.function<Insert>(0x674dd0);
    using Ray =
        void(__attribute__((ms_abi)) *)(void *, OriginalNode *, const float *,
                                        unsigned, RawVector<SolidRayHit> *);
    using SortedRay = void(__attribute__((ms_abi)) *)(
        void *, const float *, unsigned, RawVector<SolidRayHit> *, bool);
    using Directed = void(__attribute__((ms_abi)) *)(
        void *, const float *, const float *, RawVector<SolidRayHit> *, bool);
    auto directed = image.function<Directed>(0x671600);
    using Nearest = bool(__attribute__((ms_abi)) *)(
        void *, OriginalNode *, const float *, float *, float *, unsigned *);
    auto ray = image.function<Ray>(0x670a40);
    auto sortedRay = image.function<SortedRay>(0x670dc0);
    auto nearest = image.function<Nearest>(0x6726f0);
    void *table[10] = {};
    table[8] = reinterpret_cast<void *>(&get_double);
    table[9] = reinterpret_cast<void *>(&get_float);
    Geometry geometry{table, {}};
    std::mt19937 random(0x674dd0);
    std::uniform_real_distribution<float> coordinate(-10, 10), offset(-1, 1);
    for (unsigned trial = 0; trial < 100; ++trial) {
      geometry.triangles.resize(1 + random() % 100);
      for (auto &t : geometry.triangles) {
        SolidPoint center{coordinate(random), coordinate(random),
                          coordinate(random)};
        float size = std::pow(10.f, -float(random() % 5));
        for (auto &p : t)
          for (unsigned a = 0; a < 3; ++a)
            p[a] = center[a] + size * offset(random);
      }
      if (trial % 4 == 0) {
        auto cube = fixtures::cube();
        geometry.triangles.clear();
        for (unsigned id = 0; id < cube->triangle_pool().extent(); ++id) {
          std::array<SolidPoint, 3> t;
          auto f = cube->triangle_pool().record(id).vertices;
          for (unsigned v = 0; v < 3; ++v)
            t[v] = cube->vertex_pool().record(f[v]).position;
          geometry.triangles.push_back(t);
        }
      }
      SolidQueryTree native(geometry.triangles);
      alignas(8) char tree[0x150] = {};
      construct(tree);
      void *pointer = &geometry;
      std::memcpy(tree + 0x48, &pointer, 8);
      reserve(tree + 0x100, geometry.triangles.size());
      float factor;
      int depth;
      std::memcpy(&factor, tree + 0x68, 4);
      std::memcpy(&depth, tree + 0x6c, 4);
      if (factor != 4.f || depth != 12)
        throw std::runtime_error(
            "Unexpected original default octree configuration");
      std::array<float, 6> bounds;
      for (unsigned a = 0; a < 3; ++a) {
        bounds[a] = bounds[a + 3] = geometry.triangles[0][0][a];
        for (const auto &t : geometry.triangles)
          for (const auto &p : t) {
            bounds[a] = std::min(bounds[a], p[a]);
            bounds[a + 3] = std::max(bounds[a + 3], p[a]);
          }
      }
      using Center = void(__attribute__((ms_abi)) *)(float *, const float *);
      using Extent = float(__attribute__((ms_abi)) *)(const float *);
      SolidPoint center;
      image.function<Center>(0x57f680)(center.data(), bounds.data());
      float longest = image.function<Extent>(0x581a70)(bounds.data());
      // Explicit root setup uses original center/extent helpers and the
      // recovered default constructor values. Insertion runs unchanged.
      auto root = allocate(tree);
      std::memcpy(tree + 0xf0, &root, 8);
      std::memset(root, 0, 8);
      float radius = factor * longest, width = (factor * 2.f) * longest;
      for (unsigned a = 0; a < 3; ++a) {
        root->bounds[a] = center[a] - radius;
        root->bounds[a + 3] = radius + center[a];
      }
      if (std::memcmp(root->bounds.data(), native.root().bounds.data(), 24))
        throw std::runtime_error("Original/native root layout differs");
      std::memcpy(tree + 0x88, &width, 4);
      std::memcpy(tree + 0x70, root->bounds.data(), 24);
      for (unsigned id = 0; id < geometry.triangles.size(); ++id)
        insert(tree, id, false);
      compare(root, native.root());
      for (unsigned query = 0; query < 100; ++query) {
        SolidPoint point{coordinate(random), coordinate(random),
                         coordinate(random)};
        unsigned axis = query % 3;
        if (query % 2 == 0) {
          const auto &t = geometry.triangles[query % geometry.triangles.size()];
          for (unsigned a = 0; a < 3; ++a)
            point[a] = ((t[0][a] + t[1][a]) + t[2][a]) * (1.f / 3.f);
          point[axis] -= 20.f;
        }
        if (trial % 4 == 0 && query % 4 == 1)
          point = {0, 0, 0};
        SolidNearestTriangle reference;
        bool found = nearest(tree, root, point.data(), reference.point.data(),
                             &reference.distance, &reference.triangle);
        auto actual = native.nearest(point);
        if (!found || actual.triangle != reference.triangle ||
            std::memcmp(&actual.distance, &reference.distance, 4) ||
            std::memcmp(actual.point.data(), reference.point.data(), 12))
          throw std::runtime_error(
              "Original/native octree nearest differs at trial " +
              std::to_string(trial) + " query " + std::to_string(query));
        std::vector<SolidRayHit> buffer(geometry.triangles.size() + 1);
        RawVector<SolidRayHit> output{buffer.data(), buffer.data(),
                                      buffer.data() + buffer.size()};
        SolidPoint direction{offset(random), offset(random), offset(random)};
        if (query % 2 == 0) {
          const auto &t = geometry.triangles[query % geometry.triangles.size()];
          for (unsigned a = 0; a < 3; ++a)
            direction[a] =
                ((t[0][a] + t[1][a]) + t[2][a]) * (1.f / 3.f) - point[a];
        }
        directed(tree, point.data(), direction.data(), &output, false);
        auto directedHits = native.directed_hits(point, direction);
        if (directedHits.size() != std::size_t(output.end - output.begin) ||
            (!directedHits.empty() &&
             std::memcmp(directedHits.data(), output.begin,
                         directedHits.size() * 16)))
          throw std::runtime_error("Directed octree hits differ trial " +
                                   std::to_string(trial) + " query " +
                                   std::to_string(query));
        for (unsigned mode : {0u, 2u}) {
          unsigned seed = trial * 100 + query + 1;
          random_state = seed;
          random_calls = 0;
          bool expected = classify(tree, point.data(), 4, mode);
          unsigned expected_calls = random_calls;
          random_state = seed;
          random_calls = 0;
          bool actual = solid_classify_inside(
              point, 4, mode, {},
              [&](const SolidPoint &p, const SolidPoint &d) {
                return native.directed_hits(p, d);
              },
              {},
              [&](unsigned id) {
                SolidDoubleTriangle t;
                for (unsigned v = 0; v < 3; ++v)
                  for (unsigned a = 0; a < 3; ++a)
                    t[v][a] = geometry.triangles[id][v][a];
                return t;
              },
              [] { return unsigned(crt_random()); });
          if (actual != expected || random_calls != expected_calls)
            throw std::runtime_error("Geometric inside classification differs");
        }
        for (bool sorted : {false, true}) {
          output.end = output.begin;
          if (sorted)
            sortedRay(tree, point.data(), axis, &output, true);
          else
            ray(tree, root, point.data(), axis, &output);
          auto hits = native.axis_hits(point, axis, sorted);
          if (hits.size() != size_t(output.end - output.begin) ||
              (!hits.empty() &&
               std::memcmp(hits.data(), output.begin, hits.size() * 16)))
            throw std::runtime_error(
                "Original/native octree rays differ at trial " +
                std::to_string(trial));
        }
      }

      for (void *p : original_test::allocations)
        std::free(p);
      original_test::allocations.clear();
    }
    std::cout << "100 original/native octree root/insertion layouts and 10000 "
                 "nearest, raw and sorted axis queries, 10000 directed rays "
                 "and 20000 geometric inside classifications match\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

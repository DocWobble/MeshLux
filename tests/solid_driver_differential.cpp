#include "original_mesh.hpp"
#include "solid_driver.hpp"
#include <cmath>
#include <iostream>
using namespace meshmixer::recovered;
double __attribute__((ms_abi)) square_root(double x) { return std::sqrt(x); }
int __attribute__((ms_abi)) finite_double(double x) { return std::isfinite(x); }
struct RawPoints {
  SolidPoint *begin, *end, *capacity;
};
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("sqrt", &square_root);
    image.bind_import("_finite", &finite_double);
    using Seeds = void(__attribute__((ms_abi)) *)(void *, void *, float);
    auto original = image.function<Seeds>(0x6b9bc0);
    unsigned cases = 0;
    for (unsigned dimension : {3u, 24u, 35u})
      for (float offset : {0.f, .15f, -.3f}) {
        original_test::Mesh source(image);
        Mesh native;
        for (unsigned island = 0; island < 2; ++island) {
          unsigned base = native.vertex_pool().extent();
          for (unsigned y = 0; y < dimension; ++y)
            for (unsigned x = 0; x < dimension; ++x) {
              SolidPoint p{float(x) * .71f + float(island) * 30,
                           float(y) * .79f, std::sin(float(x) * .3f) * .4f};
              if (source.vertex(p.data()) != native.append_vertex(p.data()))
                throw std::runtime_error("Vertex ID differs");
            }
          for (unsigned y = 0; y + 1 < dimension; ++y)
            for (unsigned x = 0; x + 1 < dimension; ++x) {
              unsigned a = base + y * dimension + x, b = a + 1,
                       c = a + dimension, d = c + 1;
              source.triangle(a, b, d);
              native.append_triangle(a, b, d);
              source.triangle(a, d, c);
              native.append_triangle(a, d, c);
            }
        }
        alignas(8) std::array<std::byte, 0x30> implicit{};
        original(implicit.data(), source.data(), offset);
        RawPoints points;
        std::memcpy(&points, implicit.data() + 0x10, 24);
        std::vector<SolidPoint> reference(points.begin, points.end);
        auto actual = solid_surface_seeds(native, offset);
        if (reference.size() == actual.size())
          for (size_t i = 0; i < actual.size(); ++i)
            if (std::memcmp(reference[i].data(), actual[i].data(), 12))
              for (unsigned a = 0; a < 3; ++a)
                std::cerr << "seed " << i << " axis " << a << " reference "
                          << std::hexfloat << reference[i][a] << " actual "
                          << actual[i][a] << '\n';
        if (reference.size() != actual.size() ||
            (!actual.empty() &&
             std::memcmp(reference.data(), actual.data(), actual.size() * 12)))
          throw std::runtime_error(
              "Original/native surface seeds differ at dimension " +
              std::to_string(dimension) + " offset " + std::to_string(offset));
        ++cases;
        for (void *p : original_test::allocations)
          std::free(p);
        original_test::allocations.clear();
      }
    std::cout << cases
              << " original/native component-ordered surface seed sets match "
                 "bit-for-bit\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

#include "original_image.hpp"
#include "solid_raster.hpp"
#include <cmath>
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
template <class T> struct RawVector {
  T *begin, *end, *capacity;
};
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    using Original = void(__attribute__((ms_abi)) *)(
        RawVector<SolidRayHit> *, RawVector<float> *, RawVector<SolidRayHit> *,
        int);
    auto original = image.function<Original>(0x7444f0);
    std::mt19937 random(0x7444f0);
    std::array<float, 9> dots{-1,
                              1,
                              0,
                              -1e-7f,
                              1e-7f,
                              -1e-6f,
                              1e-6f,
                              std::nextafter(-1e-6f, -INFINITY),
                              std::nextafter(1e-6f, INFINITY)};
    unsigned compared = 0, rejected = 0;
    for (unsigned trial = 0; trial < 10000; ++trial) {
      std::vector<SolidRayHit> hits;
      std::vector<float> normals;
      for (unsigned i = 0, n = random() % 23; i < n; ++i) {
        SolidPoint p{float(i), .3f, -.7f};
        if (i && random() % 3 == 0) {
          p = hits.back().point;
          p[0] += float(random() % 3) * 1e-7f;
        }
        hits.push_back({p, i});
        normals.push_back(dots[random() % dots.size()]);
      }
      std::vector<SolidRayHit> buffer(2 * hits.size() + 2);
      RawVector<SolidRayHit> input{hits.data(), hits.data() + hits.size(),
                                   hits.data() + hits.size()};
      RawVector<float> normal{normals.data(), normals.data() + normals.size(),
                              normals.data() + normals.size()};
      RawVector<SolidRayHit> output{buffer.data(), buffer.data(),
                                    buffer.data() + buffer.size()};
      std::vector<SolidRayHit> expected;
      try {
        expected = solid_ray_intervals(hits, normals);
      } catch (const std::domain_error &) {
        // Original 0x140744550/58f/59f/5af loads an uninitialized interval
        // seed; these malformed-orientation paths have no defined numerical
        // contract. Reject them before invoking the original, rather than
        // copying stack data.
        ++rejected;
        continue;
      }
      original(&input, &normal, &output, 0);
      ++compared;
      if (size_t(output.end - output.begin) != expected.size() ||
          (!expected.empty() &&
           std::memcmp(expected.data(), output.begin,
                       expected.size() * sizeof(SolidRayHit))))
        throw std::runtime_error(
            "Original/native ray interval construction differs at trial " +
            std::to_string(trial));
    }
    std::cout << compared
              << " original/native ray interval constructions matched exactly; "
              << rejected << " unseeded paths safely rejected\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

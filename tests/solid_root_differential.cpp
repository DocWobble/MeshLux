#include "original_image.hpp"
#include "solid_polygonizer.hpp"
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
struct Implicit {
  void **table;
  float level;
};
std::vector<SolidPoint> queries;
float bias;
float value(const SolidPoint &p) {
  queries.push_back(p);
  return (p[0] * p[0] * p[0] + .25f * p[0]) + .1f * p[1] + .2f * p[2] + bias;
}
float __attribute__((ms_abi)) evaluate(void *, const float *p) {
  return value({p[0], p[1], p[2]});
}
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    using Root = void(__attribute__((ms_abi)) *)(
        const float *, const float *, float, float, const void *, float *, int);
    auto original = image.function<Root>(0x745360);
    void *table[2] = {nullptr, reinterpret_cast<void *>(&evaluate)};
    std::mt19937 random(0x745360);
    std::uniform_real_distribution<float> magnitude(1, 4), coordinate(-.1, .1),
        offset(-10, 10);
    for (unsigned trial = 0; trial < 10000; ++trial) {
      bias = offset(random);
      Implicit function{table, bias};
      SolidPoint a{-magnitude(random), coordinate(random), coordinate(random)},
          b{magnitude(random), coordinate(random), coordinate(random)};
      if (trial % 2)
        std::swap(a, b);
      float va = value(a) - bias, vb = value(b) - bias;
      int iterations = int(random() % 22) - 1;
      SolidPoint reference;
      queries.clear();
      original(a.data(), b.data(), va, vb, &function, reference.data(),
               iterations);
      auto trace = queries;
      queries.clear();
      auto native = solid_edge_root(a, b, va, vb, bias, iterations, value);
      if (std::memcmp(native.data(), reference.data(), 12) || trace != queries)
        throw std::runtime_error(
            "Original/native edge-root values or query trace differ at trial " +
            std::to_string(trial));
    }
    std::cout << "10000 original/native edge roots and evaluation traces "
                 "matched bit-for-bit\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

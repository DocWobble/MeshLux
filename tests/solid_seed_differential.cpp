#include "original_image.hpp"
#include "solid_polygonizer.hpp"
#include <cmath>
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
std::vector<SolidPoint> queries;
SolidFieldGradient gradient(const SolidPoint &p) {
  queries.push_back(p);
  return {{2.f * p[0], 4.f * p[1], 6.f * p[2]},
          ((p[0] * p[0] + 2.f * p[1] * p[1]) + 3.f * p[2] * p[2]) - 1.f};
}
void __attribute__((ms_abi)) evaluate(void *, const float *p, float *g,
                                      float *v) {
  auto result = gradient({p[0], p[1], p[2]});
  std::memcpy(g, result.gradient.data(), 12);
  *v = result.shifted_value;
}
float __attribute__((ms_abi)) floor_float(float x) { return std::floor(x); }
float __attribute__((ms_abi)) ceil_float(float x) { return std::ceil(x); }
double __attribute__((ms_abi)) square_root(double x) { return std::sqrt(x); }
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("sqrt", &square_root);
    image.bind_import("floorf", &floor_float);
    image.bind_import("ceilf", &ceil_float);
    using Bracket = bool(__attribute__((ms_abi)) *)(
        void *, float, float, float, float *, float *, float *, float *);
    using Cell = void(__attribute__((ms_abi)) *)(void *, const float *, int *);
    void *table[8] = {};
    table[7] = reinterpret_cast<void *>(&evaluate);
    struct {
      void **table;
      float level;
    } implicit{table, 0};
    void *wrapper[3] = {&implicit, nullptr, nullptr};
    alignas(8) char context[0x40] = {};
    // Store the wrapper pointer itself, not the first pointer in the array.
    void *wrapperPointer = wrapper;
    std::memcpy(context, &wrapperPointer, 8);
    std::mt19937 random(0x745a70);
    std::uniform_real_distribution<float> coordinate(-3, 3), size(.001, 2);
    unsigned successes = 0;
    for (unsigned trial = 0; trial < 10000; ++trial) {
      float h = size(random);
      std::memcpy(context + 0xc, &h, 4);
      SolidPoint seed{coordinate(random), coordinate(random),
                      coordinate(random)};
      if (trial % 37 == 0)
        seed = {0, 0, 0};
      SolidSeedBracket reference;
      queries.clear();
      bool success = image.function<Bracket>(0x745a70)(
          context, seed[0], seed[1], seed[2], reference.negative.data(),
          reference.positive.data(), &reference.negative_value,
          &reference.positive_value);
      auto trace = queries;
      queries.clear();
      auto native = solid_seed_bracket(h, seed, gradient);
      if (success != bool(native) || trace != queries ||
          (success && std::memcmp(&reference, &*native, sizeof(reference))))
        throw std::runtime_error("Seed bracket or trace differs at trial " +
                                 std::to_string(trial));
      successes += success;
      SolidPolygonizerLayout layout{
          h,
          {coordinate(random), coordinate(random), coordinate(random)},
          {-10, -10, -10},
          {10, 10, 10}};
      std::memcpy(context + 0x30, layout.center.data(), 12);
      SolidCellIndex original;
      image.function<Cell>(0x745950)(context, seed.data(), original.data());
      if (original != solid_polygonizer_cell(layout, seed))
        throw std::runtime_error("Seed cell differs");
    }
    std::cout << "10000 original/native seed searches and cell mappings match, "
                 "including "
              << successes << " successful brackets and all query traces\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

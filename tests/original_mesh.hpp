#pragma once
#include "original_image.hpp"
#include <array>
namespace original_test {
class Mesh {
  Image &image_;
  alignas(16) std::array<std::byte, 0x208> bytes_{};

public:
  explicit Mesh(Image &image) : image_(image) {
    using Construct = void *(__attribute__((ms_abi)) *)(void *);
    image.function<Construct>(0x5bd8d0)(bytes_.data());
  }
  unsigned vertex(const float *p) {
    using Add = unsigned(__attribute__((ms_abi)) *)(void *, const float *,
                                                    const float *);
    return image_.function<Add>(0x5c0210)(bytes_.data(), p, nullptr);
  }
  unsigned triangle(unsigned a, unsigned b, unsigned c) {
    using Add = unsigned(__attribute__((ms_abi)) *)(void *, unsigned, unsigned,
                                                    unsigned);
    return image_.function<Add>(0x5c0120)(bytes_.data(), a, b, c);
  }
  void *data() { return bytes_.data(); }
};
} // namespace original_test

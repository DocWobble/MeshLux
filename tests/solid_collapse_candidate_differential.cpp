#include "original_mesh.hpp"
#include "solid_remesh.hpp"
#include <array>
#include <asm/prctl.h>
#include <cmath>
#include <iostream>
#include <limits>
#include <random>
#include <sys/syscall.h>
#include <unistd.h>
using namespace meshmixer::recovered;
void __attribute__((ms_abi)) critical(void *) {}
void __attribute__((ms_abi)) notify() {}
double __attribute__((ms_abi)) root(double x) { return std::sqrt(x); }
double __attribute__((ms_abi)) arctangent(double x) { return std::atan(x); }
float __attribute__((ms_abi)) cosine(float x) { return std::cos(x); }
// Isolated single-thread Windows CRT TLS epoch, restored on every exit. No
// application startup, geometry substitution, or precomputed angle injection.
class WindowsTls {
  unsigned long previous = 0;
  std::array<std::byte, 0x60> teb{};
  std::array<std::byte, 0x20> local{};
  void *slot = local.data();

public:
  WindowsTls() {
    int epoch = std::numeric_limits<int>::min();
    std::memcpy(local.data() + 0x10, &epoch, 4);
    void *slots = &slot;
    std::memcpy(teb.data() + 0x58, &slots, 8);
    if (syscall(SYS_arch_prctl, ARCH_GET_GS, &previous) ||
        syscall(SYS_arch_prctl, ARCH_SET_GS, teb.data()))
      throw std::runtime_error("Cannot install isolated Windows TLS");
  }
  ~WindowsTls() { syscall(SYS_arch_prctl, ARCH_SET_GS, previous); }
};
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("sqrt", &root);
    image.bind_import("atan", &arctangent);
    image.bind_import("cosf", &cosine);
    image.bind_import("InitializeCriticalSection", &critical);
    image.bind_import("EnterCriticalSection", &critical);
    image.bind_import("LeaveCriticalSection", &critical);
    image.replace_platform_helper(0xacbbc0, &notify);
    using Init = void(__attribute__((ms_abi)) *)();
    image.function<Init>(0x11180)(); // pi = float(4 * atan(1))
    image.function<Init>(0x10f60)(); // float radians per degree
    WindowsTls tls;
    std::mt19937 random(0x626181);
    std::uniform_real_distribution<float> coordinate(-10, 10);
    unsigned cases = 0, accepted = 0;
    for (unsigned trial = 0; trial < 2000; ++trial) {
      Mesh native;
      original_test::Mesh original(image);
      for (unsigned i = 0; i < 3; ++i) {
        float p[3] = {coordinate(random), coordinate(random),
                      coordinate(random)};
        if (trial % 5 == 0) {
          p[0] = trial % 20 == 0 ? 0.f : float(i);
          p[1] = trial % 10 == 0 ? 0.f : 1e-5f * float(i == 1);
          p[2] = 0;
        }
        native.append_vertex(p);
        original.vertex(p);
      }
      native.append_triangle(0, 1, 2);
      original.triangle(0, 1, 2);
      alignas(8) std::array<std::byte, 0x500> context{};
      using Construct = void(__attribute__((ms_abi)) *)(void *);
      image.function<Construct>(0x6cf720)(context.data());
      void *mesh = original.data();
      std::memcpy(context.data() + 0xc8, &mesh, 8);
      float shortest = std::numeric_limits<float>::max();
      for (unsigned i = 0; i < 3; ++i) {
        const auto &a = native.vertex_pool().record(i).position;
        const auto &b = native.vertex_pool().record((i + 1) % 3).position;
        float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
        shortest = std::min(shortest,
                            float(std::sqrt(double((x * x + y * y) + z * z))));
      }
      for (float minimum :
           {0.f, 1.f, 2.f, 5.f, 15.f, 30.f, shortest,
            std::nextafter(shortest, std::numeric_limits<float>::infinity()),
            shortest > 0 ? std::nextafter(shortest, 0.f) : 0.f}) {
        std::memcpy(context.data() + 0x174, &minimum, 4);
        using Candidate = bool(__attribute__((ms_abi)) *)(
            void *, unsigned, unsigned *, unsigned *);
        unsigned a = ~0u, b = ~0u;
        bool result =
            image.function<Candidate>(0x6d7950)(context.data(), 0, &a, &b);
        auto expected = solid_remesh_collapse_candidate(native, 0, minimum);
        if (result != bool(expected) ||
            (result && (a != (*expected)[0] || b != (*expected)[1])))
          throw std::runtime_error("Collapse candidate mismatch trial " +
                                   std::to_string(trial) + " minimum " +
                                   std::to_string(minimum));
        accepted += result;
        ++cases;
      }
      for (void *p : original_test::allocations)
        std::free(p);
      original_test::allocations.clear();
    }
    if (!accepted || accepted == cases)
      throw std::runtime_error("Candidate test lacks both outcomes");
    std::cout << cases << " collapse proposals match, " << accepted
              << " accepted\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

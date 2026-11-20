#pragma once
#include <array>
#include <asm/prctl.h>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <sys/syscall.h>
#include <unistd.h>
namespace original_test {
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
} // namespace original_test

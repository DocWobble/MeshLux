#include "mesh_fixtures.hpp"
#include "original_solid_scene.hpp"
#include "solid_remesh.hpp"
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
void *__attribute__((ms_abi)) warning_text(void *stream, const char *message) {
  std::cerr << message << '\n';
  return stream;
}
void *__attribute__((ms_abi)) stream_manipulator(void *stream, void *) {
  return stream;
}
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("InitializeCriticalSection", &solid_test::critical);
    image.bind_import("EnterCriticalSection", &solid_test::critical);
    image.bind_import("LeaveCriticalSection", &solid_test::critical);
    image.replace_platform_helper(0x74cbe0, &solid_test::debug);
    image.replace_platform_helper(0x0cde70, &warning_text);
    image.bind_import("??6?$basic_ostream@DU?$char_traits@D@std@@@std@@"
                      "QEAAAEAV01@P6AAEAV01@AEAV01@@Z@Z",
                      &stream_manipulator);
    image.bind_import("sqrt", &solid_test::sqrt_double);
    image.bind_import("_finite", &solid_test::finite_double);
    image.bind_import("OutputDebugStringA", &solid_test::debug);
    image.bind_import("__stdio_common_vsprintf_s", &solid_test::format);
    std::mt19937 random(0x74c1e0);
    std::uniform_real_distribution<float> unit(-1, 1);
    unsigned changes = 0;
    for (unsigned trial = 0; trial < 200; ++trial) {
      auto source = fixtures::cube();
      original_test::Mesh original(image);
      for (unsigned id = 0; id < source->vertex_pool().extent(); ++id) {
        auto &v = source->vertex_pool().record(id);
        for (auto &x : v.position)
          x += unit(random) * .15f;
        original.vertex(v.position.data());
      }
      for (unsigned id = 0; id < source->triangle_pool().extent(); ++id) {
        auto f = source->triangle_pool().record(id).vertices;
        original.triangle(f[0], f[1], f[2]);
      }
      alignas(16) std::array<std::byte, 0x400> context{};
      using Construct = void(__attribute__((ms_abi)) *)(void *);
      using Set = void(__attribute__((ms_abi)) *)(void *, void *);
      using Cull = void(__attribute__((ms_abi)) *)(void *, float, void *);
      image.function<Construct>(0x7496c0)(context.data());
      image.function<Set>(0x74c790)(context.data(), original.data());
      float threshold = .2f + float(trial % 10) * .15f;
      image.function<Cull>(0x74c1e0)(context.data(), threshold, nullptr);
      auto native = solid_cull_short_edges(*source, threshold);
      const auto &view =
          *reinterpret_cast<VertexStorageHeader *>(original.data());
      for (unsigned id = 0; id < source->vertex_pool().extent(); ++id) {
        if (vertex_slot_is_live(view, id) !=
            vertex_slot_is_live(native->view(), id))
          throw std::runtime_error("Cull live vertices differ trial " +
                                   std::to_string(trial));
        if (!vertex_slot_is_live(view, id))
          continue;
        const auto &a =
            view.blocks[id / view.block_size].records[id % view.block_size];
        const auto &b = native->vertex_pool().record(id);
        if (a.position != b.position || a.normal != b.normal)
          throw std::runtime_error("Cull coordinates differ trial " +
                                   std::to_string(trial));
      }
      for (unsigned id = 0; id < source->triangle_pool().extent(); ++id) {
        if (triangle_slot_is_live(view, id) !=
            triangle_slot_is_live(native->view(), id))
          throw std::runtime_error("Cull live faces differ trial " +
                                   std::to_string(trial));
        if (!triangle_slot_is_live(view, id))
          continue;
        unsigned f[3];
        read_triangle(view, id, f);
        auto actual = native->triangle_pool().record(id).vertices;
        if (std::memcmp(f, actual.data(), 12))
          throw std::runtime_error("Cull face order differs");
      }
      changes += native->triangle_pool().state().live_count < 12;
    }
    if (!changes)
      throw std::runtime_error("No culls exercised");
    std::cout << "200 original/native closed culling runs match; " << changes
              << " changed meshes\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

#include "inspection.hpp"
#include "mesh_io.hpp"
#include "original_solid_scene.hpp"
#include "original_windows_tls.hpp"
#include "solid.hpp"
#include "solid_boundary.hpp"
#include "stl.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
using namespace meshmixer::recovered;
double __attribute__((ms_abi)) atan_host(double x) { return std::atan(x); }
float __attribute__((ms_abi)) cos_host(float x) { return std::cos(x); }
void __attribute__((ms_abi)) notify() {}
void *__attribute__((ms_abi)) warning(void *s, const char *m) {
  std::cerr << m << '\n';
  return s;
}
void *__attribute__((ms_abi)) manipulator(void *s, void *) { return s; }
struct Vec {
  unsigned *begin, *end, *capacity;
};
struct Options {
  unsigned enabled = 0, iterations = 10;
  float smoothing = 0, scale = 1;
  unsigned char project = 0;
};
// Local reference capture only; never linked into the production editor.
int main(int argc, char **argv) {
  if (argc < 4 || argc > 6) {
    std::cerr << "usage: capture-solid-reference IMAGE_FIXTURE INPUT OUTPUT "
                 "[--full] [--verify-native]\n";
    return 2;
  }
  bool full = false, verify = false;
  for (int i = 4; i < argc; ++i) {
    if (std::string(argv[i]) == "--full")
      full = true;
    else if (std::string(argv[i]) == "--verify-native")
      verify = true;
    else
      return 2;
  }
  try {
    original_test::Image image(argv[1]);
    image.bind_import("sqrt", &solid_test::sqrt_double);
    image.bind_import("sqrtf", &solid_test::sqrt_float);
    image.bind_import("_finite", &solid_test::finite_double);
    image.bind_import("InitializeCriticalSection", &solid_test::critical);
    image.bind_import("EnterCriticalSection", &solid_test::critical);
    image.bind_import("LeaveCriticalSection", &solid_test::critical);
    image.bind_import("DeleteCriticalSection", &solid_test::critical);
    image.bind_import("atan", &atan_host);
    image.bind_import("cosf", &cos_host);
    static float nan = std::numeric_limits<float>::quiet_NaN();
    image.bind_import("_FNan", &nan);
    image.replace_platform_helper(0xacbbc0, &notify);
    image.replace_platform_helper(0x0cde70, &warning);
    image.bind_import("??6?$basic_ostream@DU?$char_traits@D@std@@@std@@"
                      "QEAAAEAV01@P6AAEAV01@AEAV01@@Z@Z",
                      &manipulator);
    using Init = void(__attribute__((ms_abi)) *)();
    image.function<Init>(0x11180)();
    image.function<Init>(0x10f60)();
    original_test::WindowsTls tls;
    auto imported = read_mesh_file(argv[2]);
    if (imported.size() != 1)
      throw std::runtime_error("Reference capture requires one source object");
    auto source = std::move(imported[0].mesh);
    original_test::Mesh original(image);
    for (unsigned i = 0; i < source->vertex_pool().extent(); ++i) {
      const auto &v = source->vertex_pool().record(i);
      auto id = original.vertex(v.position.data());
      auto &view = *reinterpret_cast<VertexStorageHeader *>(original.data());
      auto &record = const_cast<VertexRecord &>(
          view.blocks[id / view.block_size].records[id % view.block_size]);
      record.normal = v.normal;
    }
    for (unsigned i = 0; i < source->triangle_pool().extent(); ++i) {
      auto f = source->triangle_pool().record(i).vertices;
      original.triangle(f[0], f[1], f[2]);
    }
    alignas(16) std::array<std::byte, 0x80> context{};
    using Construct = void(__attribute__((ms_abi)) *)(void *);
    using Set = void(__attribute__((ms_abi)) *)(void *, void *);
    using Fill = bool(__attribute__((ms_abi)) *)(void *, void *, void *);
    image.function<Construct>(0x73dd40)(context.data());
    image.function<Set>(0x73e1c0)(context.data(), original.data());
    auto loops = source->split_boundary_loops(source->boundary_loops());
    for (auto &loop : loops) {
      auto *data =
          static_cast<unsigned *>(original_test::allocate(loop.size() * 4));
      std::memcpy(data, loop.data(), loop.size() * 4);
      Vec v{data, data + loop.size(), data + loop.size()};
      Options options;
      std::cout << "Original filling " << loop.size() << " rim vertices"
                << std::endl;
      bool ok = image.function<Fill>(0x73dea0)(context.data(), &v, &options);
      std::cout << "returned " << ok << std::endl;
    }
    auto &view = *reinterpret_cast<VertexStorageHeader *>(original.data());
    Mesh output;
    std::map<unsigned, unsigned> ids;
    for (unsigned id = 0; id < vertex_storage_extent(view); ++id)
      if (vertex_slot_is_live(view, id)) {
        float p[3], n[3];
        read_vertex(view, id, p, n);
        ids[id] = output.append_vertex(p, n);
      }
    for (unsigned id = 0; id < triangle_storage_extent(view); ++id)
      if (triangle_slot_is_live(view, id)) {
        unsigned f[3];
        read_triangle(view, id, f);
        output.append_triangle(ids.at(f[0]), ids.at(f[1]), ids.at(f[2]));
      }
    auto bytes = [](const Mesh &mesh) {
      std::ostringstream out(std::ios::binary);
      write_binary_stl(out, {&mesh});
      return out.str();
    };
    if (verify) {
      auto native = solid_prepare_boundaries(*source, 1000000);
      if (bytes(*native) != bytes(output))
        throw std::runtime_error(
            "Original/native complete boundary preparation STL bytes differ");
      std::cout << "Complete boundary preparation STL bytes match\n";
    }
    if (full) {
      auto bounds = inspect_mesh(output);
      std::array<float, 6> box;
      for (unsigned a = 0; a < 3; ++a) {
        box[a] = bounds.minimum[a];
        box[a + 3] = bounds.maximum[a];
      }
      std::vector<std::array<SolidPoint, 3>> triangles;
      for (unsigned id = 0; id < output.triangle_pool().extent(); ++id) {
        auto f = output.triangle_pool().record(id).vertices;
        triangles.push_back({output.vertex_pool().record(f[0]).position,
                             output.vertex_pool().record(f[1]).position,
                             output.vertex_pool().record(f[2]).position});
      }
      solid_test::OriginalSolidScene scene(image, triangles);
      auto field = scene.driver(box, 128, 128, 0, false, -1, 1);
      auto geometry = scene.extract(original, field, 0, 128, false);
      original_test::Mesh result(image);
      for (const auto &p : geometry.vertices)
        result.vertex(p.data());
      for (const auto &f : geometry.triangles)
        result.triangle(f[0], f[1], f[2]);
      alignas(16) std::array<std::byte, 0x400> cull{};
      image.function<Construct>(0x7496c0)(cull.data());
      image.function<Set>(0x74c790)(cull.data(), result.data());
      image.replace_platform_helper(0x74cbe0, &solid_test::debug);
      SolidPoint step;
      for (unsigned a = 0; a < 3; ++a)
        step[a] = ((float(field.layout.dimensions[a]) * field.layout.cell_size +
                    field.layout.origin[a]) -
                   field.layout.origin[a]) /
                  128.f;
      using Cull = void(__attribute__((ms_abi)) *)(void *, float, void *);
      image.function<Cull>(0x74c1e0)(
          cull.data(), .5f * ((step[1] + step[0] + step[2]) / 3.f), nullptr);
      scene.smooth_project(result);
      auto &v = *reinterpret_cast<VertexStorageHeader *>(result.data());
      Mesh full;
      std::map<unsigned, unsigned> mapping;
      for (unsigned id = 0; id < vertex_storage_extent(v); ++id)
        if (vertex_slot_is_live(v, id)) {
          float p[3];
          read_vertex(v, id, p, nullptr);
          mapping[id] = full.append_vertex(p);
        }
      for (unsigned id = 0; id < triangle_storage_extent(v); ++id)
        if (triangle_slot_is_live(v, id)) {
          unsigned f[3];
          read_triangle(v, id, f);
          full.append_triangle(mapping.at(f[0]), mapping.at(f[1]),
                               mapping.at(f[2]));
        }
      if (verify) {
        SolidOptions options;
        options.solid_type = SolidType::Fast;
        options.solid_accuracy = options.mesh_density = 128;
        auto native = make_solid(*source, options);
        if (bytes(*native) != bytes(full))
          throw std::runtime_error(
              "Original/native complete Fast STL bytes differ");
        std::cout << "Complete Fast STL bytes match\n";
      }
      std::ofstream out(argv[3], std::ios::binary);
      write_binary_stl(out, {&full});
      std::cout << "Full original Fast 128: " << full.vertex_pool().extent()
                << " vertices " << full.triangle_pool().extent() << " faces\n";
      return 0;
    }
    std::ofstream out(argv[3], std::ios::binary);
    write_binary_stl(out, {&output});
    std::cout << output.vertex_pool().extent() << " vertices "
              << output.triangle_pool().extent() << " faces\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

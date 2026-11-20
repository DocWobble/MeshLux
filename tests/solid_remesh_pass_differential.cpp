#include "compare_original_adjacency.hpp"
#include "inspection.hpp"
#include "mesh_fixtures.hpp"
#include "original_mesh.hpp"
#include "original_solid_scene.hpp"
#include "solid_remesh.hpp"
#include "stl.hpp"
#include <asm/prctl.h>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <sys/syscall.h>
#include <unistd.h>
using namespace meshmixer::recovered;
double __attribute__((ms_abi)) root(double x) { return std::sqrt(x); }
float __attribute__((ms_abi)) root_float(float x) { return std::sqrt(x); }
void __attribute__((ms_abi)) critical(void *) {}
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
double __attribute__((ms_abi)) arc_cosine(double x) { return std::acos(x); }
double __attribute__((ms_abi)) sine(double x) { return std::sin(x); }
double __attribute__((ms_abi)) cosine_double(double x) { return std::cos(x); }
double __attribute__((ms_abi)) arctangent(double x) { return std::atan(x); }
float __attribute__((ms_abi)) cosine(float x) { return std::cos(x); }
void __attribute__((ms_abi)) notify() {}
void *__attribute__((ms_abi)) warning_text(void *stream, const char *message) {
  std::cerr << message << '\n';
  return stream;
}
void *__attribute__((ms_abi)) stream_manipulator(void *stream, void *) {
  return stream;
}
int __attribute__((ms_abi)) finite_value(double x) { return std::isfinite(x); }
int main(int argc, char **argv) {
  if (argc != 2 && argc != 3 && argc != 4)
    return 2;
  try {
    const bool wrapper = argc == 4 && std::string(argv[3]) == "--wrapper";
    const bool driver =
        wrapper || (argc == 4 && std::string(argv[3]) == "--driver");
    const bool schedule =
        driver || (argc == 4 && std::string(argv[3]) == "--schedule");
    const bool project =
        schedule || (argc == 4 && std::string(argv[3]) == "--project");
    const bool repeated =
        project || (argc == 4 && std::string(argv[3]) == "--repeat");
    if (argc == 4 && !repeated)
      return 2;
    original_test::Image image(argv[1]);
    static float nan = std::numeric_limits<float>::quiet_NaN();
    image.bind_import("_FNan", &nan);
    image.bind_import("sqrt", &root);
    image.bind_import("_finite", &finite_value);
    image.bind_import("sqrtf", &root_float);
    image.bind_import("InitializeCriticalSection", &critical);
    image.bind_import("EnterCriticalSection", &critical);
    image.bind_import("LeaveCriticalSection", &critical);
    image.bind_import("DeleteCriticalSection", &critical);
    image.bind_import("atan", &arctangent);
    image.bind_import("acos", &arc_cosine);
    image.bind_import("sin", &sine);
    image.bind_import("cos", &cosine_double);
    image.bind_import("cosf", &cosine);
    image.replace_platform_helper(0xacbbc0, &notify);
    image.replace_platform_helper(0x0cde70, &warning_text);
    image.bind_import("??6?$basic_ostream@DU?$char_traits@D@std@@@std@@"
                      "QEAAAEAV01@P6AAEAV01@AEAV01@@Z@Z",
                      &stream_manipulator);
    using Init = void(__attribute__((ms_abi)) *)();
    image.function<Init>(0x11180)();
    image.function<Init>(0x10f60)();
    WindowsTls tls;
    // Reuse the original context and sparse pools for ten calls. Splitting is
    // disabled in --repeat/--project. --schedule adds three split-enabled
    // passes; native state tracks deletions, reuse and fresh slot allocation.
    unsigned cases = 0, applied = 0, rejected_flips = 0;
    for (unsigned shape : {0u, 1u})
      for (float maximum : {.4f, .9f})
        for (unsigned variation : {0u, 1u, 2u})
          for (float threshold : {0.f, .75f}) {
            auto mesh = fixtures::cube(.31f, -.27f, .17f, 1.7f);
            if (shape == 1) {
              mesh = std::make_unique<Mesh>();
              float top[3] = {.1f, .2f, 1.2f}, bottom[3] = {-.2f, .05f, -1.1f};
              mesh->append_vertex(top);
              mesh->append_vertex(bottom);
              for (unsigned i = 0; i < 12; ++i) {
                float angle = float(i) * .5235988f;
                float p[3] = {std::cos(angle) * (1 + .015f * i),
                              std::sin(angle), .03f * float(i % 3)};
                mesh->append_vertex(p);
              }
              for (unsigned i = 0; i < 12; ++i) {
                unsigned j = (i + 1) % 12;
                mesh->append_triangle(0, 2 + i, 2 + j);
                mesh->append_triangle(1, 2 + j, 2 + i);
              }
            }
            for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id)
              mesh->vertex_pool().record(id).position[0] +=
                  .03f * float(variation) * float(id % 3);
            // Wrapper chooses its own radius/features. Vary physical scale and
            // aspect ratio instead of the manual driver's now-unused settings.
            if (wrapper)
              for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id) {
                auto &p = mesh->vertex_pool().record(id).position;
                float scale = maximum == .9f ? .001f : 1.f;
                for (auto &x : p)
                  x *= scale;
                if (threshold == .75f)
                  p[2] *= .2f;
              }
            for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id) {
              auto &v = mesh->vertex_pool().record(id);
              float length = std::sqrt((v.position[0] * v.position[0] +
                                        v.position[1] * v.position[1]) +
                                       v.position[2] * v.position[2]);
              for (unsigned a = 0; a < 3; ++a)
                v.normal[a] = v.position[a] / length;
            }
            for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id) {
              auto &v = mesh->vertex_pool().record(id);
              float extra[2] = {float(id) * .13f, float(id) * -.17f};
              std::memcpy(v.unknown32.data(), extra, 8);
              v.auxiliary = {.11f * float(id), .23f, .37f, .59f};
            }
            original_test::Mesh original(image);
            for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id) {
              original.vertex(mesh->vertex_pool().record(id).position.data());
              auto &view =
                  *reinterpret_cast<VertexStorageHeader *>(original.data());
              auto &v = const_cast<VertexRecord &>(
                  view.blocks[id / view.block_size]
                      .records[id % view.block_size]);
              v.normal = mesh->vertex_pool().record(id).normal;
              v.unknown32 = mesh->vertex_pool().record(id).unknown32;
              v.auxiliary = mesh->vertex_pool().record(id).auxiliary;
            }
            for (unsigned id = 0; id < mesh->triangle_pool().extent(); ++id) {
              const auto &f = mesh->triangle_pool().record(id).vertices;
              original.triangle(f[0], f[1], f[2]);
            }
            std::vector<std::array<SolidPoint, 3>> source_triangles;
            for (unsigned id = 0; id < mesh->triangle_pool().extent(); ++id) {
              std::array<SolidPoint, 3> t;
              auto f = mesh->triangle_pool().record(id).vertices;
              for (unsigned v = 0; v < 3; ++v)
                t[v] = mesh->vertex_pool().record(f[v]).position;
              source_triangles.push_back(t);
            }
            std::unique_ptr<solid_test::OriginalSolidScene> original_surface;
            std::unique_ptr<SolidSharpSurface> surface;
            if (project) {
              original_surface =
                  std::make_unique<solid_test::OriginalSolidScene>(
                      image, source_triangles);
              surface = std::make_unique<SolidSharpSurface>(source_triangles);
            }
            alignas(8) std::array<std::byte, 0x500> context{};
            using Construct = void(__attribute__((ms_abi)) *)(void *);
            using Insert = void(__attribute__((ms_abi)) *)(
                void *, void *, unsigned, const unsigned *);
            image.function<Construct>(0x6cf720)(context.data());
            void *source = original.data();
            std::memcpy(context.data() + 0xc8, &source, 8);
            std::memcpy(context.data() + 0x174, &maximum, 4);
            float upper = repeated ? std::numeric_limits<float>::max() : 1.5f,
                  smoothing = .01f;
            std::memcpy(context.data() + 0x178, &upper, 4);
            std::memcpy(context.data() + 0x11c, &smoothing, 4);
            unsigned linear = 0;
            std::memcpy(context.data() + 0x118, &linear, 4);
            auto *faces =
                static_cast<unsigned *>(original_test::allocate(4096 * 4));
            for (unsigned i = 0; i < mesh->triangle_pool().extent(); ++i)
              faces[i] = i;
            unsigned *end = faces + mesh->triangle_pool().extent(),
                     *capacity = faces + 4096;
            std::memcpy(context.data() + 0x238, &faces, 8);
            std::memcpy(context.data() + 0x240, &end, 8);
            std::memcpy(context.data() + 0x248, &capacity, 8);
            for (unsigned i = 0; i < mesh->triangle_pool().extent(); ++i) {
              uintptr_t out[2];
              image.function<Insert>(0x15fd40)(context.data() + 0x1b8, out, 0,
                                               &i);
            }
            for (unsigned i = 0; i < mesh->vertex_pool().extent(); ++i) {
              uintptr_t out[2];
              image.function<Insert>(0x15fd40)(context.data() + 0x1a8, out, 0,
                                               &i);
            }
            auto constraints = solid_remesh_constraints(*mesh, threshold);
            std::array<void *, 2> original_constraints{};
            using Build =
                void *(__attribute__((ms_abi)) *)(void *, void *, float);
            image.function<Build>(0x6d5030)(original_constraints.data(),
                                            original.data(), threshold);
            using Install = void(__attribute__((ms_abi)) *)(void *, void *);
            image.function<Install>(0x6d2e10)(context.data(),
                                              original_constraints.data());
            std::vector<unsigned> vertex_identity(mesh->vertex_pool().extent());
            std::vector<unsigned> face_identity(mesh->triangle_pool().extent());
            for (unsigned i = 0; i < vertex_identity.size(); ++i)
              vertex_identity[i] = i;
            for (unsigned i = 0; i < face_identity.size(); ++i)
              face_identity[i] = i;
            std::optional<SolidRemeshSlotOrder> final_order;
            if (schedule)
              final_order =
                  SolidRemeshSlotOrder{vertex_identity,
                                       face_identity,
                                       {},
                                       {},
                                       unsigned(vertex_identity.size()),
                                       unsigned(face_identity.size())};
            for (unsigned iteration = 0; iteration < (driver     ? 1u
                                                      : schedule ? 13u
                                                      : repeated ? 10u
                                                                 : 1u);
                 ++iteration) {
              auto allocation_order = [](const auto &pool, unsigned extent) {
                std::vector<unsigned> order;
                unsigned id = pool.free_head;
                while (id != 0x7fffffff) {
                  if (order.size() > extent)
                    throw std::runtime_error("Cyclic oracle free list");
                  order.push_back(id);
                  auto bits = unsigned(pool.begin[id / pool.block_size]
                                           .records[id % pool.block_size]
                                           .reference_count);
                  id = (bits & 0x80000000u) ? ~bits : bits;
                }
                return order;
              };
              float pass_minimum = schedule && iteration >= 10 ? 0.f : maximum;
              float pass_upper =
                  schedule && iteration >= 10 ? maximum * 2.f : upper;
              float pass_smoothing =
                  schedule && iteration >= 10 ? 0.f : smoothing;
              std::memcpy(context.data() + 0x174, &pass_minimum, 4);
              std::memcpy(context.data() + 0x178, &pass_upper, 4);
              std::memcpy(context.data() + 0x11c, &pass_smoothing, 4);
              using Pass = void(__attribute__((ms_abi)) *)(void *, void *);
              if (wrapper) {
                auto a = original_surface->edge_lengths(original),
                     b = solid_sharp_edge_lengths(*mesh);
                if (std::memcmp(&a, &b, sizeof(a)))
                  throw std::runtime_error("Edge statistics differ");
                original_test::Mesh warm(image);
                for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id)
                  warm.vertex(mesh->vertex_pool().record(id).position.data());
                for (unsigned id = 0; id < mesh->triangle_pool().extent();
                     ++id) {
                  auto f = mesh->triangle_pool().record(id).vertices;
                  warm.triangle(f[0], f[1], f[2]);
                }
                original_surface->smooth_project(warm);
                auto native_warm = solid_sharp_warm_start(
                    *mesh, [&](const SolidPoint &p) { return (*surface)(p); });
                auto &warm_view =
                    *reinterpret_cast<VertexStorageHeader *>(warm.data());
                for (unsigned id = 0; id < native_warm->vertex_pool().extent();
                     ++id) {
                  float p[3];
                  read_vertex(warm_view, id, p, nullptr);
                  if (std::memcmp(
                          p,
                          native_warm->vertex_pool().record(id).position.data(),
                          12))
                    throw std::runtime_error("Warm-start position differs at " +
                                             std::to_string(id));
                }
                auto c = original_surface->edge_lengths(warm),
                     d = solid_sharp_edge_lengths(*native_warm);
                if (std::memcmp(&c, &d, sizeof(c)))
                  throw std::runtime_error("Warmed edge statistics differ");
                original_surface->sharp_finish(original);
              } else if (driver) {
                float r = maximum * 1.5f, min = r * (2.f / 3.f),
                      max = r * (4.f / 3.f);
                std::memcpy(context.data() + 0x174, &min, 4);
                std::memcpy(context.data() + 0x178, &max, 4);
                original_surface->sharp_refine(original, r, .03f, false,
                                               context.data());
              } else
                image.function<Pass>(0x6d38d0)(context.data(), nullptr);
              auto native = [&] {
                try {
                  if (wrapper)
                    return solid_sharp_finish(
                        *mesh,
                        [&](const SolidPoint &p) { return (*surface)(p); },
                        10000);
                  if (driver)
                    return solid_sharp_refine(
                        *mesh, maximum * 1.5f, .03f, false,
                        [&](const SolidPoint &p) { return (*surface)(p); },
                        &constraints, 10000);
                  return solid_remesh_pass(*mesh, pass_minimum, pass_upper,
                                           pass_smoothing, &constraints, 10000,
                                           {},
                                           schedule ? &*final_order : nullptr);
                } catch (const std::exception &e) {
                  throw std::runtime_error("Combined case " +
                                           std::to_string(cases) + ": " +
                                           e.what());
                }
              }();
              if (project && !driver && iteration < 10) {
                auto a = original_surface->sharp_project(
                    original, schedule ? maximum * 1.5f : .7f, .03f, false);
                auto b = solid_sharp_project(
                    *native.mesh, schedule ? maximum * 1.5f : .7f, .03f, false,
                    [&](const SolidPoint &p) { return (*surface)(p); });
                if (std::memcmp(&a.total_distance, &b.total_distance, 4) ||
                    (!(std::isnan(a.mean_distance) &&
                       std::isnan(b.mean_distance)) &&
                     std::memcmp(&a.mean_distance, &b.mean_distance, 4)))
                  throw std::runtime_error(
                      "Interleaved projection statistics differ case " +
                      std::to_string(cases));
              }
              if (schedule) {
                native.vertex_keys = native.slot_order.vertices;
                native.face_keys = native.slot_order.faces;
                final_order = std::move(native.slot_order);
              } else if (repeated) {
                for (auto &key : native.vertex_keys)
                  key = vertex_identity.at(key);
                for (auto &key : native.face_keys)
                  key = face_identity.at(key);
              }
              std::map<unsigned, unsigned> vertex_ids, face_ids;
              for (unsigned id = 0; id < native.vertex_keys.size(); ++id)
                vertex_ids[native.vertex_keys[id]] = id;
              for (unsigned id = 0; id < native.face_keys.size(); ++id)
                face_ids[native.face_keys[id]] = id;
              const auto &view =
                  *reinterpret_cast<VertexStorageHeader *>(original.data());
              if (schedule) {
                auto vertices = allocation_order(
                    *reinterpret_cast<const PoolState<VertexRecord> *>(
                        static_cast<const std::byte *>(original.data()) + 0xe0),
                    vertex_storage_extent(view));
                auto faces = allocation_order(
                    *reinterpret_cast<const PoolState<TriangleRecord> *>(
                        static_cast<const std::byte *>(original.data()) +
                        0x148),
                    triangle_storage_extent(view));
                if (vertices != final_order->vertex_allocations ||
                    faces != final_order->face_allocations ||
                    final_order->vertex_extent != vertex_storage_extent(view) ||
                    final_order->face_extent != triangle_storage_extent(view))
                  throw std::runtime_error("Native pool history differs case " +
                                           std::to_string(cases));
              }
              for (unsigned id = 0; id < vertex_storage_extent(view); ++id) {
                if (vertex_slot_is_live(view, id) != bool(vertex_ids.count(id)))
                  throw std::runtime_error(
                      "Combined pass live vertex differs case " +
                      std::to_string(cases));
                if (!vertex_ids.count(id))
                  continue;
                float p[3], n[3];
                read_vertex(view, id, p, n);
                const auto &v =
                    native.mesh->vertex_pool().record(vertex_ids.at(id));
                const auto &ov = view.blocks[id / view.block_size]
                                     .records[id % view.block_size];
                if (ov.unknown32 != v.unknown32 ||
                    std::memcmp(ov.auxiliary.data(), v.auxiliary.data(), 16))
                  throw std::runtime_error("Combined attributes differ case " +
                                           std::to_string(cases) + " vertex " +
                                           std::to_string(id));
                if (std::memcmp(p, v.position.data(), 12) ||
                    std::memcmp(n, v.normal.data(), 12))
                  throw std::runtime_error(
                      "Combined pass vertex bits differ case " +
                      std::to_string(cases) + " vertex " + std::to_string(id) +
                      " position differs " +
                      std::to_string(
                          bool(std::memcmp(p, v.position.data(), 12))) +
                      " normal differs " +
                      std::to_string(
                          bool(std::memcmp(n, v.normal.data(), 12))));
              }
              std::map<unsigned, unsigned> reverse;
              for (auto [a, b] : vertex_ids)
                reverse[b] = a;

              for (unsigned id = 0; id < triangle_storage_extent(view); ++id) {
                if (triangle_slot_is_live(view, id) != bool(face_ids.count(id)))
                  throw std::runtime_error(
                      "Combined pass live face differs case " +
                      std::to_string(cases));
                if (!face_ids.count(id))
                  continue;
                unsigned f[3];
                read_triangle(view, id, f);
                auto nf = native.mesh->triangle_pool()
                              .record(face_ids.at(id))
                              .vertices;
                for (unsigned i = 0; i < 3; ++i)
                  if (f[i] != reverse.at(nf[i]))
                    throw std::runtime_error(
                        "Combined pass triangle order differs case " +
                        std::to_string(cases) + " face " + std::to_string(id) +
                        " corner " + std::to_string(i) + " original " +
                        std::to_string(f[i]) + " native " +
                        std::to_string(reverse.at(nf[i])) + " triangles [" +
                        std::to_string(f[0]) + "," + std::to_string(f[1]) +
                        "," + std::to_string(f[2]) + "] [" +
                        std::to_string(reverse.at(nf[0])) + "," +
                        std::to_string(reverse.at(nf[1])) + "," +
                        std::to_string(reverse.at(nf[2])) + "]");
              }
              using EdgeQuery =
                  bool(__attribute__((ms_abi)) *)(void *, unsigned, unsigned);
              using VertexQuery =
                  bool(__attribute__((ms_abi)) *)(void *, unsigned);
              if (!wrapper)
                for (unsigned a = 0; a < vertex_storage_extent(view); ++a) {
                  auto na = vertex_ids.find(a);
                  bool membership = na != vertex_ids.end() &&
                                    native.constraints.has_vertex(na->second);
                  bool junction = na != vertex_ids.end() &&
                                  native.constraints.junction(na->second);
                  if (image.function<VertexQuery>(0x6c87b0)(
                          original_constraints[0], a) != membership ||
                      image.function<VertexQuery>(0x6def80)(context.data(),
                                                            a) != junction)
                    throw std::runtime_error(
                        "Collapse feature vertex remap differs");
                  for (unsigned b = 0; b < vertex_storage_extent(view); ++b) {
                    auto nb = vertex_ids.find(b);
                    bool edge =
                        na != vertex_ids.end() && nb != vertex_ids.end() &&
                        native.constraints.contains(na->second, nb->second);
                    if (image.function<EdgeQuery>(0x6c8550)(
                            original_constraints[0], a, b) != edge)
                      throw std::runtime_error(
                          "Collapse feature edge remap differs");
                  }
                }

              try {
                original_test::compare_adjacency(original.data(), *native.mesh,
                                                 native.vertex_keys,
                                                 native.face_keys);
              } catch (const std::exception &e) {
                throw std::runtime_error("Adjacency case " +
                                         std::to_string(cases) + ": " +
                                         e.what());
              }
              if (cases == (driver     ? 0u
                            : schedule ? 12u
                            : repeated ? 9u
                                       : 6u) &&
                  argc >= 3) {
                std::ofstream out(argv[2], std::ios::binary);
                write_binary_stl(out, {native.mesh.get()});
                if (!out)
                  throw std::runtime_error("Combined export failed");
              }
              rejected_flips += native.flip_rejections;
              applied += native.splits + native.collapses + native.cleanups +
                         native.flips;
              ++cases;
              vertex_identity = native.vertex_keys;
              face_identity = native.face_keys;
              constraints = native.constraints;
              mesh = std::move(native.mesh);
            }

            for (void *p : original_test::allocations)
              std::free(p);
            original_test::allocations.clear();
          }
    if (!repeated && !rejected_flips)
      throw std::runtime_error("Mutation rejection not exercised");
    std::cout << rejected_flips << " flip mutations rejected\n";
    if (!applied)
      throw std::runtime_error("No combined mutations exercised");
    std::cout << cases
              << (wrapper    ? " complete-wrapper"
                  : driver   ? " complete-driver"
                  : schedule ? " scheduled"
                  : project  ? " projected persistent"
                  : repeated ? " persistent"
                             : " combined")
              << " original/native passes match; " << applied << " mutations\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

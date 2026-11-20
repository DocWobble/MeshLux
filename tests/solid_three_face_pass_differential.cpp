#include "inspection.hpp"
#include "mesh_fixtures.hpp"
#include "original_mesh.hpp"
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
  if (argc != 2 && argc != 3)
    return 2;
  try {
    original_test::Image image(argv[1]);
    static float nan = std::numeric_limits<float>::quiet_NaN();
    image.bind_import("_FNan", &nan);
    image.bind_import("sqrt", &root);
    image.bind_import("_finite", &finite_value);
    image.bind_import("sqrtf", &root_float);
    image.bind_import("InitializeCriticalSection", &critical);
    image.bind_import("EnterCriticalSection", &critical);
    image.bind_import("LeaveCriticalSection", &critical);
    image.bind_import("atan", &arctangent);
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
    unsigned cases = 0, applied = 0, proposed = 0, neighbor_skips = 0;
    for (unsigned shape : {0u, 1u, 2u})
      for (float maximum : {.4f, .9f, 1.3f, 1.8f, 2.5f})
        for (unsigned variation : {0u, 1u, 2u})
          for (float threshold : {-1.f, 0.f, .5f, .75f, .95f, 1.1f}) {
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
            if (shape == 2) {
              mesh = std::make_unique<Mesh>();
              for (SolidPoint p :
                   {SolidPoint{1, 1, 1}, SolidPoint{-1, -1, 1},
                    SolidPoint{-1, 1, -1}, SolidPoint{1, -1, -1}})
                mesh->append_vertex(p.data());
              mesh->append_triangle(0, 2, 1);
              mesh->append_triangle(0, 1, 3);
              mesh->append_triangle(0, 3, 2);
              mesh->append_triangle(1, 2, 3);
            }
            for (unsigned depth = 0; depth < variation; ++depth) {
              auto fan = std::make_unique<Mesh>();
              for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id)
                fan->append_vertex(
                    mesh->vertex_pool().record(id).position.data());
              auto f = mesh->triangle_pool().record(0).vertices;
              float p[3] = {};
              for (unsigned v : f)
                for (unsigned axis = 0; axis < 3; ++axis)
                  p[axis] += mesh->vertex_pool().record(v).position[axis] / 3.f;
              p[2] += .02f * maximum;
              unsigned center = fan->append_vertex(p);
              for (unsigned id = 0; id < mesh->triangle_pool().extent(); ++id) {
                auto t = mesh->triangle_pool().record(id).vertices;
                if (id == 0)
                  for (unsigned i = 0; i < 3; ++i)
                    fan->append_triangle(t[i], t[(i + 1) % 3], center);
                else
                  fan->append_triangle(t[0], t[1], t[2]);
              }
              mesh = std::move(fan);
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
              auto &tail = mesh->triangle_pool().record(id).unknown_tail;
              unsigned words[3] = {id + 7, id * 3, id % 5 + 31};
              std::memcpy(tail.data(), words, 12);
              auto &view =
                  *reinterpret_cast<VertexStorageHeader *>(original.data());
              auto &record = const_cast<TriangleRecord &>(
                  view.triangle_blocks[id / view.triangle_block_size]
                      .records[id % view.triangle_block_size]);
              record.unknown_tail = tail;
            }
            alignas(8) std::array<std::byte, 0x500> context{};
            using Construct = void(__attribute__((ms_abi)) *)(void *);
            using Insert = void(__attribute__((ms_abi)) *)(
                void *, void *, unsigned, const unsigned *);
            image.function<Construct>(0x6cf720)(context.data());
            void *source = original.data();
            std::memcpy(context.data() + 0xc8, &source, 8);
            std::memcpy(context.data() + 0x174, &maximum, 4);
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
            using Pass = void(__attribute__((ms_abi)) *)(void *);
            image.function<Pass>(0x6d6ca0)(context.data());
            auto native = solid_remesh_three_face_pass(*mesh, &constraints);
            const auto &view =
                *reinterpret_cast<VertexStorageHeader *>(original.data());
            for (unsigned id = 0; id < vertex_storage_extent(view); ++id) {
              if (vertex_slot_is_live(view, id) !=
                  bool(native.vertex_ids.count(id)))
                throw std::runtime_error(
                    "Cleanup pass live vertex differs case " +
                    std::to_string(cases));
              if (!native.vertex_ids.count(id))
                continue;
              float p[3], n[3];
              read_vertex(view, id, p, n);
              const auto &v =
                  native.mesh->vertex_pool().record(native.vertex_ids.at(id));
              const auto &ov = view.blocks[id / view.block_size]
                                   .records[id % view.block_size];
              if (ov.unknown32 != v.unknown32 ||
                  std::memcmp(ov.auxiliary.data(), v.auxiliary.data(), 16))
                throw std::runtime_error(
                    "Constrained cleanup attributes differ case " +
                    std::to_string(cases) + " vertex " + std::to_string(id));
              if (std::memcmp(p, v.position.data(), 12) ||
                  std::memcmp(n, v.normal.data(), 12))
                throw std::runtime_error(
                    "Cleanup pass vertex bits differ case " +
                    std::to_string(cases) + " vertex " + std::to_string(id));
            }
            std::map<unsigned, unsigned> reverse;
            for (auto [a, b] : native.vertex_ids)
              reverse[b] = a;
            for (unsigned id = 0; id < triangle_storage_extent(view); ++id) {
              if (triangle_slot_is_live(view, id) !=
                  bool(native.face_ids.count(id)))
                throw std::runtime_error(
                    "Cleanup pass live face differs case " +
                    std::to_string(cases));
              if (!native.face_ids.count(id))
                continue;
              unsigned f[3];
              read_triangle(view, id, f);
              const auto &ot =
                  view.triangle_blocks[id / view.triangle_block_size]
                      .records[id % view.triangle_block_size];
              if (ot.unknown_tail != native.mesh->triangle_pool()
                                         .record(native.face_ids.at(id))
                                         .unknown_tail)
                throw std::runtime_error("Cleanup face metadata differs case " +
                                         std::to_string(cases) + " face " +
                                         std::to_string(id));
              auto nf = native.mesh->triangle_pool()
                            .record(native.face_ids.at(id))
                            .vertices;
              for (unsigned i = 0; i < 3; ++i)
                if (f[i] != reverse.at(nf[i]))
                  throw std::runtime_error(
                      "Cleanup pass triangle order differs case " +
                      std::to_string(cases));
            }
            using EdgeQuery =
                bool(__attribute__((ms_abi)) *)(void *, unsigned, unsigned);
            using VertexQuery =
                bool(__attribute__((ms_abi)) *)(void *, unsigned);
            for (unsigned a = 0; a < mesh->vertex_pool().extent(); ++a) {
              auto na = native.vertex_ids.find(a);
              bool membership = na != native.vertex_ids.end() &&
                                native.constraints.has_vertex(na->second);
              bool junction = na != native.vertex_ids.end() &&
                              native.constraints.junction(na->second);
              if (image.function<VertexQuery>(0x6c87b0)(original_constraints[0],
                                                        a) != membership ||
                  image.function<VertexQuery>(0x6def80)(context.data(), a) !=
                      junction)
                throw std::runtime_error(
                    "Cleanup feature vertex remap differs");
              for (unsigned b = 0; b < mesh->vertex_pool().extent(); ++b) {
                auto nb = native.vertex_ids.find(b);
                bool edge = na != native.vertex_ids.end() &&
                            nb != native.vertex_ids.end() &&
                            native.constraints.contains(na->second, nb->second);
                if (image.function<EdgeQuery>(0x6c8550)(original_constraints[0],
                                                        a, b) != edge)
                  throw std::runtime_error(
                      "Cleanup feature edge remap differs");
              }
            }
            proposed += native.candidates;
            neighbor_skips += native.rejected_neighbors;
            applied += native.applied;
            ++cases;
            if (shape == 1 && maximum == .9f && variation == 1 &&
                threshold == .75f && argc == 3) {
              std::ofstream out(argv[2], std::ios::binary);
              write_binary_stl(out, {native.mesh.get()});
            }
            for (void *p : original_test::allocations)
              std::free(p);
            original_test::allocations.clear();
          }
    auto cube = fixtures::cube();
    unsigned checks = 0;
    bool cancelled = false;
    try {
      solid_remesh_three_face_pass(*cube, nullptr,
                                   [&] { return ++checks > 15; });
    } catch (const std::runtime_error &e) {
      cancelled = std::string(e.what()).find("cancelled") != std::string::npos;
    }
    if (!cancelled || cube->vertex_pool().extent() != 8)
      throw std::runtime_error("Cancellation/source integrity failed");
    std::cout << proposed << " fan candidates, " << neighbor_skips
              << " neighbor skips\n";
    if (!neighbor_skips)
      throw std::runtime_error("Neighbor-candidate rule not exercised");
    if (!applied)
      throw std::runtime_error("No cleanups exercised");
    std::cout << cases << " original/native three-face cleanup passes match, "
              << applied << " cleanups applied\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

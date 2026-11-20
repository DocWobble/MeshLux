#include "compare_original_adjacency.hpp"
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
  if (argc != 2 && argc != 3 && argc != 4)
    return 2;
  try {
    const bool repeated = argc == 4 && std::string(argv[3]) == "--repeat";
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
    // Reuse the original context and sparse pools for ten calls. Splitting is
    // disabled: compaction preserves live ID order while identity maps retain
    // the original slots. Projection is deliberately outside this test.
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
            for (unsigned iteration = 0; iteration < (repeated ? 10u : 1u);
                 ++iteration) {
              using Pass = void(__attribute__((ms_abi)) *)(void *, void *);
              image.function<Pass>(0x6d38d0)(context.data(), nullptr);
              auto native = [&] {
                try {
                  return solid_remesh_pass(*mesh, maximum, upper, smoothing,
                                           &constraints, 10000);
                } catch (const std::exception &e) {
                  throw std::runtime_error("Combined case " +
                                           std::to_string(cases) + ": " +
                                           e.what());
                }
              }();
              if (repeated) {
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
                      std::to_string(cases) + " vertex " + std::to_string(id));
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
                        std::to_string(cases));
              }
              using EdgeQuery =
                  bool(__attribute__((ms_abi)) *)(void *, unsigned, unsigned);
              using VertexQuery =
                  bool(__attribute__((ms_abi)) *)(void *, unsigned);
              for (unsigned a = 0; a < vertex_storage_extent(view); ++a) {
                auto na = vertex_ids.find(a);
                bool membership = na != vertex_ids.end() &&
                                  native.constraints.has_vertex(na->second);
                bool junction = na != vertex_ids.end() &&
                                native.constraints.junction(na->second);
                if (image.function<VertexQuery>(0x6c87b0)(
                        original_constraints[0], a) != membership ||
                    image.function<VertexQuery>(0x6def80)(context.data(), a) !=
                        junction)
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
              if (cases == (repeated ? 9u : 6u) && argc >= 3) {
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
    std::cout << cases << (repeated ? " persistent" : " combined")
              << " original/native passes match; " << applied << " mutations\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

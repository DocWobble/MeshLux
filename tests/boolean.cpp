#include "boolean.hpp"
#include "inspection.hpp"
#include "mesh_fixtures.hpp"
#include "stl.hpp"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
using namespace meshmixer::recovered;
std::unique_ptr<Mesh> sphere(float x, unsigned rings = 12,
                             unsigned segments = 24) {
  auto mesh = std::make_unique<Mesh>();
  constexpr double pi = 3.14159265358979323846;
  float top[] = {x, 0, 1}, bottom[] = {x, 0, -1};
  mesh->append_vertex(top);
  for (unsigned r = 1; r < rings; ++r)
    for (unsigned s = 0; s < segments; ++s) {
      float p[] = {
          float(x + std::sin(pi * r / rings) * std::cos(2 * pi * s / segments)),
          float(std::sin(pi * r / rings) * std::sin(2 * pi * s / segments)),
          float(std::cos(pi * r / rings))};
      mesh->append_vertex(p);
    }
  auto last = mesh->append_vertex(bottom);
  for (unsigned s = 0; s < segments; ++s)
    mesh->append_triangle(0, 1 + s, 1 + (s + 1) % segments);
  for (unsigned r = 0; r < rings - 2; ++r)
    for (unsigned s = 0; s < segments; ++s) {
      auto a = 1 + r * segments + s, b = 1 + r * segments + (s + 1) % segments,
           c = a + segments, d = b + segments;
      mesh->append_triangle(a, c, b);
      mesh->append_triangle(b, c, d);
    }
  for (unsigned s = 0; s < segments; ++s)
    mesh->append_triangle(last, 1 + (rings - 2) * segments + (s + 1) % segments,
                          1 + (rings - 2) * segments + s);
  return mesh;
}
int main(int argc, char **argv) {
  try {
    auto first = sphere(0), second = sphere(1);
    BooleanOptions options;
    const bool adaptiveSpheres =
        argc > 2 && std::string(argv[2]) == "--adaptive-spheres";
    options.adaptive_only = adaptiveSpheres;
    options.maximum_edge_length = .25;
    options.tolerance = .001;
    options.refinement_levels = 5;
    options.zipper_iterations = 200;
    if (argc > 1) {
      std::filesystem::create_directories(argv[1]);
      std::ofstream a(std::filesystem::path(argv[1]) / "source-a.stl",
                      std::ios::binary),
          b(std::filesystem::path(argv[1]) / "source-b.stl", std::ios::binary);
      write_binary_stl(a, {first.get()});
      write_binary_stl(b, {second.get()});
    }

    for (auto operation :
         {BooleanOperation::Union, BooleanOperation::Intersection,
          BooleanOperation::Difference}) {
      auto result = mesh_boolean(*first, *second, operation, options);
      auto report = inspect_mesh(*result);
      std::cout << int(operation) << " volume " << report.signed_volume
                << " faces " << result->triangle_pool().state().live_count
                << std::endl;
      if (!report.volume_reliable || report.signed_volume <= 0 ||
          report.components != 1)
        throw std::runtime_error(
            "Boolean sphere result failed topology or orientation");
      double overlap = 5 * 3.14159265358979323846 / 12;
      double expected = operation == BooleanOperation::Union
                            ? 8 * 3.14159265358979323846 / 3 - overlap
                        : operation == BooleanOperation::Intersection
                            ? overlap
                            : 4 * 3.14159265358979323846 / 3 - overlap;
      if (std::abs(report.signed_volume - expected) > expected * .08)
        throw std::runtime_error(
            "Boolean sphere volume differs from analytic solid");
      if (argc > 1) {
        std::ofstream file(std::filesystem::path(argv[1]) /
                               (std::to_string(int(operation)) + ".stl"),
                           std::ios::binary);
        write_binary_stl(file, {result.get()});
      }
    }
    if (adaptiveSpheres)
      return 0;
    auto outer = fixtures::cube(0, 0, 0, 2),
         inner = fixtures::cube(.5f, .5f, .5f), remote = fixtures::cube(4);
    for (auto operation :
         {BooleanOperation::Union, BooleanOperation::Intersection,
          BooleanOperation::Difference}) {
      auto nested = mesh_boolean(*outer, *inner, operation, options);
      auto report = inspect_mesh(*nested);
      double expected = operation == BooleanOperation::Union          ? 8
                        : operation == BooleanOperation::Intersection ? 1
                                                                      : 7;
      if (!report.volume_reliable ||
          std::abs(report.signed_volume - expected) > 1e-8)
        throw std::runtime_error(
            "Nested Boolean volume or cavity orientation differs");
      auto disjoint = mesh_boolean(*inner, *remote, operation, options);
      auto away = inspect_mesh(*disjoint);
      expected = operation == BooleanOperation::Union          ? 2
                 : operation == BooleanOperation::Intersection ? 0
                                                               : 1;
      if (std::abs(away.signed_volume - expected) > 1e-8)
        throw std::runtime_error("Disjoint Boolean volume differs");
      auto identical = mesh_boolean(*inner, *inner, operation, options);
      auto same = inspect_mesh(*identical);
      expected = operation == BooleanOperation::Difference ? 0 : 1;
      if (std::abs(same.signed_volume - expected) > 1e-8)
        throw std::runtime_error("Identical Boolean volume differs");
    }
    unsigned checks = 0;
    options.cancelled = [&] { return ++checks > 10; };
    bool cancelled = false;
    try {
      mesh_boolean(*first, *second, BooleanOperation::Union, options);
    } catch (const std::runtime_error &) {
      cancelled = true;
    }
    if (!cancelled || first->triangle_pool().state().live_count != 528 ||
        second->triangle_pool().state().live_count != 528)
      throw std::runtime_error(
          "Boolean cancellation or source integrity failed");
    options.cancelled = {};
    auto cube = fixtures::cube(), box = fixtures::cube(.5f);
    for (auto operation :
         {BooleanOperation::Union, BooleanOperation::Intersection,
          BooleanOperation::Difference}) {
      auto result = mesh_boolean(*cube, *box, operation, options);
      auto report = inspect_mesh(*result);
      double expected = operation == BooleanOperation::Union ? 1.5 : .5;
      std::cout << "box " << int(operation) << " volume "
                << report.signed_volume << " faces "
                << result->triangle_pool().state().live_count << std::endl;
      if (argc > 1) {
        std::ofstream output(
            std::filesystem::path(argv[1]) /
                ("box-" + std::to_string(int(operation)) + ".stl"),
            std::ios::binary);
        write_binary_stl(output, {result.get()});
      }
      if (!report.volume_reliable ||
          std::abs(report.signed_volume - expected) > .02)
        throw std::runtime_error(
            "Aligned box Boolean failed analytic volume or topology");
    }
    auto rotated = fixtures::cube(.2f, .1f, .15f);
    for (unsigned id = 0; id < rotated->vertex_pool().extent(); ++id) {
      auto &p = rotated->vertex_pool().record(id).position;
      double x = p[0] - .5, y = p[1] - .5, z = p[2] - .5;
      double a = .31, b = .19;
      double u = std::cos(a) * x - std::sin(a) * y,
             v = std::sin(a) * x + std::cos(a) * y;
      p = {float(u + .5), float(std::cos(b) * v - std::sin(b) * z + .5),
           float(std::sin(b) * v + std::cos(b) * z + .5)};
    }
    double volumes[3];
    if (argc > 1) {
      std::ofstream output(std::filesystem::path(argv[1]) /
                               "rotated-source.stl",
                           std::ios::binary);
      write_binary_stl(output, {rotated.get()});
      std::ofstream original(std::filesystem::path(argv[1]) / "cube-source.stl",
                             std::ios::binary);
      write_binary_stl(original, {cube.get()});
    }
    unsigned index = 0;
    for (auto operation :
         {BooleanOperation::Union, BooleanOperation::Intersection,
          BooleanOperation::Difference}) {
      auto result = mesh_boolean(*cube, *rotated, operation, options);
      if (argc > 1) {
        std::ofstream output(
            std::filesystem::path(argv[1]) /
                ("rotated-" + std::to_string(int(operation)) + ".stl"),
            std::ios::binary);
        write_binary_stl(output, {result.get()});
      }
      auto report = inspect_mesh(*result);
      if (!report.volume_reliable || report.signed_volume <= 0)
        throw std::runtime_error(
            "Rotated box Boolean topology or orientation failed");
      volumes[index++] = report.signed_volume;
    }
    if (std::abs(volumes[0] + volumes[1] - 2) > .02 ||
        std::abs(volumes[2] + volumes[1] - 1) > .02)
      throw std::runtime_error("Rotated box Boolean volume identities failed");
    for (float scale : {.001f, 1.f, 10000.f}) {
      auto a = fixtures::cube(0, 0, 0, scale);
      auto b = fixtures::cube(scale * .5f, 0, 0, scale);
      for (auto operation :
           {BooleanOperation::Union, BooleanOperation::Intersection,
            BooleanOperation::Difference}) {
        auto result = mesh_boolean(*a, *b, operation, options);
        auto report = inspect_mesh(*result);
        double expected = double(scale) * scale * scale *
                          (operation == BooleanOperation::Union ? 1.5 : .5);
        if (!report.volume_reliable ||
            std::abs(report.signed_volume - expected) > expected * 1e-5)
          throw std::runtime_error("Scaled Boolean failed topology or volume");
      }
    }
    auto touching = fixtures::cube(1);
    auto joined =
        mesh_boolean(*cube, *touching, BooleanOperation::Union, options);
    auto contact = inspect_mesh(*joined);
    if (!contact.volume_reliable || contact.components != 1 ||
        std::abs(contact.signed_volume - 2) > 1e-8)
      throw std::runtime_error(
          "Face-contact union did not remove internal faces");
    Mesh empty;
    auto unchanged =
        mesh_boolean(*cube, empty, BooleanOperation::Difference, options);
    if (std::abs(inspect_mesh(*unchanged).signed_volume - 1) > 1e-8)
      throw std::runtime_error("Empty cutter changed the solid");
    std::stringstream stl(std::ios::in | std::ios::out | std::ios::binary);
    write_binary_stl(stl, {cube.get()});
    stl.seekg(0);
    auto unwelded = read_binary_stl_unwelded(stl);
    const auto verticesBefore =
        unwelded.front()->vertex_pool().state().live_count;
    auto importedUnion =
        mesh_boolean(*unwelded.front(), *box, BooleanOperation::Union, options);
    if (std::abs(inspect_mesh(*importedUnion).signed_volume - 1.5) > 1e-8 ||
        unwelded.front()->vertex_pool().state().live_count != verticesBefore ||
        verticesBefore != 36)
      throw std::runtime_error(
          "Unwelded STL Boolean or source integrity failed");
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

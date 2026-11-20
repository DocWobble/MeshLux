#include "solid.hpp"
#include "boolean.hpp"
#include "inspection.hpp"
#include "mesh_fixtures.hpp"
#include "stl.hpp"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace meshmixer::recovered;
void require(bool value, const char *message) {
  if (!value)
    throw std::runtime_error(message);
}
int main(int argc, char **argv) {
  try {
    auto cube = fixtures::cube();
    // A missing side is a real open scan defect, not an unwelded closed
    // fixture.
    auto open = copy_mesh(*cube, {4, 5});
    require(inspect_mesh(*open).boundary_count > 0,
            "Damaged fixture is closed");
    SolidOptions options;
    options.solid_accuracy = 24;
    options.mesh_density = 24;
    auto repaired = make_solid(*open, options);
    auto report = inspect_mesh(*repaired);
    require(report.volume_reliable && report.components == 1 &&
                report.signed_volume > .65 && report.signed_volume < 1.05,
            "Open cube was not reconstructed into a meaningful closed volume");
    require(inspect_mesh(*open).boundary_count > 0 &&
                open->triangle_pool().state().live_count == 10,
            "Make Solid altered its source");
    auto original = make_solid(*cube, options);
    double volume = inspect_mesh(*original).signed_volume;
    require(std::abs(volume - 1) < .03,
            "Closed cube dimensional accuracy failed");
    options.offset_distance = .1;
    auto outside = make_solid(*cube, options);
    auto outer = inspect_mesh(*outside);
    require(outer.minimum[0] < -.08 && outer.maximum[0] > 1.08 &&
                outer.signed_volume > volume * 1.5,
            "Positive offset did not expand the surface");
    options.offset_distance = -.1;
    auto inside = make_solid(*cube, options);
    auto inner = inspect_mesh(*inside);
    require(inner.minimum[0] > .08 && inner.maximum[0] < .92 &&
                std::abs(inner.signed_volume - .512) < .03,
            "Negative offset did not inset the surface");
    options.offset_distance = 0;
    options.mesh_density = 12;
    auto coarse = make_solid(*cube, options);
    require(coarse->triangle_pool().state().live_count <
                original->triangle_pool().state().live_count,
            "Mesh Density has no effect on tessellation");
    auto cutter = fixtures::cube(.5f);
    BooleanOptions booleans;
    auto edited = mesh_boolean(*repaired, *cutter, BooleanOperation::Difference,
                               booleans);
    require(inspect_mesh(*edited).volume_reliable,
            "Solid result cannot be used by CSG");
    auto overlap = combine_meshes({cube.get(), cutter.get()});
    auto merged = make_solid(*overlap, options);
    require(std::abs(inspect_mesh(*merged).signed_volume - 1.5) < .08,
            "Make Solid did not resolve overlapping shells");
    auto remote = fixtures::cube(3);
    auto pieces = combine_meshes({cube.get(), remote.get()});
    auto multiple = make_solid(*pieces, options);
    require(inspect_mesh(*multiple).components == 2,
            "Make Solid discarded a disconnected component");
    bool cancelled = false;
    unsigned checks = 0;
    options.cancelled = [&] { return ++checks > 50; };
    try {
      make_solid(*open, options);
    } catch (const std::runtime_error &) {
      cancelled = true;
    }
    require(cancelled, "Make Solid ignored cancellation");
    options.cancelled = {};
    options.maximum_field_samples = 100;
    bool limited = false;
    try {
      make_solid(*cube, options);
    } catch (const std::runtime_error &) {
      limited = true;
    }
    require(limited, "Make Solid ignored the field budget");
    options.maximum_field_samples = 4000000;
    options.maximum_triangles = 5;
    bool triangleLimited = false;
    try {
      make_solid(*cube, options);
    } catch (const std::runtime_error &e) {
      triangleLimited =
          std::string(e.what()).find("triangle budget") != std::string::npos;
    }
    require(triangleLimited,
            "Make Solid ignored the extraction triangle budget");
    options.maximum_triangles = 1000000;
    Mesh soup;
    for (unsigned id = 0; id < cube->triangle_pool().extent(); ++id) {
      const auto &face = cube->triangle_pool().record(id).vertices;
      unsigned first = soup.vertex_pool().extent();
      for (unsigned v : face)
        soup.append_vertex(cube->vertex_pool().record(v).position.data());
      soup.append_triangle(first, first + 1, first + 2);
    }
    options.offset_distance = 0;
    options.mesh_density = 24;
    auto soupSolid = make_solid(soup, options);
    require(inspect_mesh(*soupSolid).volume_reliable &&
                std::abs(inspect_mesh(*soupSolid).signed_volume - volume) <
                    1e-6,
            "STL-style triangle soup changed solid geometry");
    require(soup.vertex_pool().extent() == 36,
            "Make Solid welded the source in place");
    options.solid_type = SolidType::Fast;
    auto fast = make_solid(*cube, options);
    require(inspect_mesh(*fast).volume_reliable,
            "Fast mode did not produce a solid");
    require(fast->triangle_pool().state().live_count !=
                    original->triangle_pool().state().live_count ||
                std::abs(inspect_mesh(*fast).signed_volume - volume) > 1e-6,
            "Fast mode reused the Accurate output");
    options.offset_distance = .1;
    bool fastOffsetRejected = false;
    try {
      make_solid(*cube, options);
    } catch (const std::invalid_argument &) {
      fastOffsetRejected = true;
    }
    require(fastOffsetRejected,
            "Fast mode silently accepted an Accurate-only offset");
    options.solid_type = SolidType::Blocky;
    options.offset_distance = 0;
    auto blocky = make_solid(*cube, options);
    require(inspect_mesh(*blocky).volume_reliable,
            "Blocky cube is not a valid solid");
    options.mesh_density = 12;
    auto sameBlocky = make_solid(*cube, options);
    require(blocky->vertex_pool().extent() ==
                    sameBlocky->vertex_pool().extent() &&
                blocky->triangle_pool().extent() ==
                    sameBlocky->triangle_pool().extent(),
            "Blocky incorrectly used Mesh Density");
    for (unsigned id = 0; id < blocky->vertex_pool().extent(); ++id)
      require(blocky->vertex_pool().record(id).position ==
                  sameBlocky->vertex_pool().record(id).position,
              "Mesh Density moved Blocky vertices");
    SolidOptions scaledOptions;
    scaledOptions.solid_accuracy = scaledOptions.mesh_density = 16;
    auto tiny = fixtures::cube(0, 0, 0, 1e-6f);
    auto tinySolid = make_solid(*tiny, scaledOptions);
    require(std::abs(inspect_mesh(*tinySolid).signed_volume / 1e-18 - 1) < .04,
            "Make Solid is not scale consistent");
    auto distant = fixtures::cube(1e6f, 1e6f, 1e6f);
    bool precisionRejected = false;
    try {
      make_solid(*distant, scaledOptions);
    } catch (const std::invalid_argument &) {
      precisionRejected = true;
    }
    require(precisionRejected,
            "Insufficient coordinate precision was not reported");
    auto plate = fixtures::cube(0, 0, 0, 2);
    for (unsigned id = 0; id < plate->vertex_pool().extent(); ++id)
      plate->vertex_pool().record(id).position[2] *= .05f;
    SolidOptions thicknessOptions;
    thicknessOptions.solid_accuracy = thicknessOptions.mesh_density = 48;
    auto thin = make_solid(*plate, thicknessOptions);
    thicknessOptions.minimum_thickness = .4;
    auto thick = make_solid(*plate, thicknessOptions);
    auto thickReport = inspect_mesh(*thick);
    require(thickReport.volume_reliable && thickReport.components == 1 &&
                thickReport.signed_volume >
                    inspect_mesh(*thin).signed_volume * 3 &&
                thickReport.maximum[2] - thickReport.minimum[2] > .39,
            "Min Thickness did not thicken actual plate geometry");
    require(inspect_mesh(*plate).maximum[2] < .101,
            "Min Thickness mutated the source");
    thicknessOptions.maximum_thickness_samples = 1;
    bool thicknessBudget = false;
    try {
      make_solid(*plate, thicknessOptions);
    } catch (const std::runtime_error &e) {
      thicknessBudget = std::string(e.what()).find("thickness sample budget") !=
                        std::string::npos;
    }
    require(thicknessBudget, "Thickness sampling silently truncated at budget");
    if (argc > 1) {
      std::filesystem::create_directories(argv[1]);
      for (auto item : {std::make_pair("fast", fast.get()),
                        std::make_pair("blocky", blocky.get()),
                        std::make_pair("repaired", repaired.get()),
                        std::make_pair("original", original.get()),
                        std::make_pair("outside", outside.get()),
                        std::make_pair("inside", inside.get()),
                        std::make_pair("edited", edited.get())}) {
        std::ofstream out(std::filesystem::path(argv[1]) /
                              (std::string(item.first) + ".stl"),
                          std::ios::binary);
        write_binary_stl(out, {item.second});
      }
    }
    std::cout << "open volume " << report.signed_volume << " original "
              << volume << " offset " << outer.signed_volume << '/'
              << inner.signed_volume << '\n';
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

#include "boolean.hpp"
#include "inspection.hpp"
#include "mesh_io.hpp"
#include "solid.hpp"
#include "stl.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
using namespace meshmixer::recovered;
int main(int argc, char **argv) {
  if (argc != 4)
    return 2;
  try {
    auto imported = read_mesh_file(argv[1]);
    auto cutter = read_mesh_file(argv[2]);
    if (imported.size() != 1 || cutter.size() != 1)
      throw std::runtime_error("Continuation requires one source and cutter");
    auto bytes = [](const Mesh &mesh) {
      std::ostringstream out(std::ios::binary);
      write_binary_stl(out, {&mesh});
      return out.str();
    };
    auto sourceBytes = bytes(*imported[0].mesh);
    SolidOptions options;
    options.solid_type = SolidType::Fast;
    options.solid_accuracy = options.mesh_density = 128;
    auto solid = make_solid(*imported[0].mesh, options);
    auto solidVolume = inspect_mesh(*solid).signed_volume;
    std::filesystem::create_directories(argv[3]);
    auto path = std::filesystem::path(argv[3]);
    {
      std::ofstream out(path / "solid.stl", std::ios::binary);
      out << bytes(*solid);
      if (!out)
        throw std::runtime_error("Solid export failed");
    }
    // Continue from the exported geometry, as an actual interchange consumer.
    auto reopened = read_mesh_file((path / "solid.stl").string());
    auto input = weld_exact(*reopened[0].mesh);
    BooleanOptions boolean;
    boolean.maximum_edge_length = 3;
    boolean.tolerance = .003;
    auto result = mesh_boolean(*input, *cutter[0].mesh,
                               BooleanOperation::Difference, boolean);
    auto report = inspect_mesh(*result);
    if (!report.volume_reliable || report.signed_volume <= 0 ||
        report.signed_volume >= solidVolume * .9 || report.maximum[0] > .003)
      throw std::runtime_error("Exported solid did not survive the half cut");
    {
      std::ofstream out(path / "continued.stl", std::ios::binary);
      out << bytes(*result);
      if (!out)
        throw std::runtime_error("Continued export failed");
    }
    auto final = read_mesh_file((path / "continued.stl").string());
    auto welded = weld_exact(*final[0].mesh);
    auto verified = inspect_mesh(*welded);
    if (!verified.volume_reliable || verified.signed_volume <= 0 ||
        bytes(*imported[0].mesh) != sourceBytes)
      throw std::runtime_error("Continued export or source integrity failed");
    std::cout << "Make Solid/export/reimport/Boolean/export/reimport: "
              << verified.signed_volume << " volume, "
              << welded->triangle_pool().state().live_count << " faces\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

#include "boolean.hpp"
#include "editing.hpp"
#include "mesh_io.hpp"
#include "remesh.hpp"
#include "solid.hpp"
#include "stl.hpp"
#include <cerrno>
#include <climits>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>
using namespace meshmixer::recovered;

void write_atomic(const std::string &path, const std::string &data) {
  std::string temporary = path + ".meshlux-XXXXXX";
  int fd = mkstemp(temporary.data());
  if (fd < 0)
    throw std::runtime_error("Cannot create output temporary file");
  bool open = true;
  try {
    struct stat status {};
    mode_t mode;
    if (stat(path.c_str(), &status) == 0) {
      if (!S_ISREG(status.st_mode))
        throw std::runtime_error("Output is not a regular file");
      mode = status.st_mode & 0777;
    } else {
      auto mask = umask(0);
      umask(mask);
      mode = 0666 & ~mask;
    }
    if (fchmod(fd, mode))
      throw std::runtime_error("Cannot set output permissions");
    std::size_t cursor = 0;
    while (cursor < data.size()) {
      auto written = ::write(fd, data.data() + cursor, data.size() - cursor);
      if (written < 0 && errno == EINTR)
        continue;
      if (written <= 0)
        throw std::runtime_error("Writing output failed");
      cursor += written;
    }
    if (fsync(fd))
      throw std::runtime_error("Flushing output failed");
    auto result = ::close(fd);
    open = false;
    if (result)
      throw std::runtime_error("Closing output failed");
    std::filesystem::rename(temporary, path);
  } catch (...) {
    if (open)
      ::close(fd);
    ::unlink(temporary.c_str());
    throw;
  }
}

int remesh_main(int argc, char **argv) {
  if (argc != 5 && argc != 6)
    throw std::invalid_argument(
        "usage: meshmixer-core remesh INPUT OUTPUT MAX_EDGE [ITERATIONS]");
  RemeshOptions options;
  std::size_t consumed = 0;
  options.maximum_edge_length = std::stod(argv[4], &consumed);
  if (consumed != std::strlen(argv[4]))
    throw std::invalid_argument("Invalid maximum edge length");
  options.smoothing_alpha =
      .01 * options.maximum_edge_length * options.maximum_edge_length;
  if (argc == 6) {
    auto value = std::stoul(argv[5], &consumed);
    if (consumed != std::strlen(argv[5]) || value > 100)
      throw std::invalid_argument("Invalid iteration count");
    options.iterations = unsigned(value);
  }
  auto imported = read_mesh_file(argv[2]);
  if (imported.empty())
    throw std::invalid_argument("Input has no mesh objects");
  std::vector<NamedMeshView> named;
  std::vector<const Mesh *> views;
  std::vector<std::unique_ptr<Mesh>> meshes;
  for (auto &object : imported) {
    FaceSelection region;
    for (unsigned id = 0; id < object.mesh->triangle_pool().extent(); ++id) {
      auto count = object.mesh->triangle_pool().record(id).reference_count;
      if (count > 0 && count != INT_MAX)
        region.insert(id);
    }
    auto result = remesh_region(*object.mesh, region, options);
    std::cout << object.name << ": " << result.splits << " splits, "
              << result.collapses << " collapses, " << result.flips
              << " flips, " << result.moved << " vertex moves\n";
    meshes.push_back(std::move(result.mesh));
    views.push_back(meshes.back().get());
    named.push_back({object.name, meshes.back().get()});
  }
  std::ostringstream output(std::ios::binary);
  auto extension = std::filesystem::path(argv[3]).extension().string();
  for (auto &c : extension)
    c = char(std::tolower(static_cast<unsigned char>(c)));
  if (extension == ".obj")
    write_obj(output, named);
  else if (extension == ".stl") {
    auto combined = combine_meshes(views);
    write_binary_stl(output, {combined.get()});
  } else
    throw std::invalid_argument("Output extension must be OBJ or STL");
  write_atomic(argv[3], output.str());
  return 0;
}

int solid_main(int argc, char **argv) {
  if (argc < 5 || argc > 9)
    throw std::invalid_argument("usage: meshmixer-core make-solid INPUT OUTPUT "
                                "ACCURACY [DENSITY] [OFFSET] "
                                "[accurate|fast|blocky|sharp] [MIN_THICKNESS]");
  auto resolution = [](const char *text) {
    size_t consumed;
    auto value = std::stoul(text, &consumed);
    if (consumed != std::strlen(text) || value < 8 || value > 256)
      throw std::invalid_argument(
          "Make Solid resolution must be 8 through 256");
    return unsigned(value);
  };
  SolidOptions options;
  options.solid_accuracy = resolution(argv[4]);
  options.mesh_density =
      argc >= 6 ? resolution(argv[5]) : options.solid_accuracy;
  if (argc >= 7) {
    size_t consumed;
    options.offset_distance = std::stod(argv[6], &consumed);
    if (consumed != std::strlen(argv[6]))
      throw std::invalid_argument("Invalid solid offset");
  }
  if (argc >= 8) {
    std::string mode = argv[7];
    if (mode == "accurate")
      options.solid_type = SolidType::Accurate;
    else if (mode == "fast")
      options.solid_type = SolidType::Fast;
    else if (mode == "blocky")
      options.solid_type = SolidType::Blocky;
    else if (mode == "sharp")
      options.solid_type = SolidType::Sharp;
    else
      throw std::invalid_argument("Unknown Solid Type");
  }
  if (argc == 9) {
    size_t consumed;
    options.minimum_thickness = std::stod(argv[8], &consumed);
    if (consumed != std::strlen(argv[8]))
      throw std::invalid_argument("Invalid minimum thickness");
  }
  auto imported = read_mesh_file(argv[2]);
  std::vector<const Mesh *> views;
  for (const auto &object : imported)
    views.push_back(object.mesh.get());
  auto source = combine_meshes(views);
  auto result = make_solid(*source, options);
  std::ostringstream output(std::ios::binary);
  auto extension = std::filesystem::path(argv[3]).extension().string();
  for (auto &c : extension)
    c = char(std::tolower(static_cast<unsigned char>(c)));
  if (extension == ".obj")
    write_obj(output, {{"Solid", result.get()}});
  else if (extension == ".stl")
    write_binary_stl(output, {result.get()});
  else
    throw std::invalid_argument("Output extension must be OBJ or STL");
  write_atomic(argv[3], output.str());
  std::cout << result->vertex_pool().state().live_count << " vertices, "
            << result->triangle_pool().state().live_count << " triangles\n";
  return 0;
}
int boolean_main(int argc, char **argv) {
  if (argc != 7 && argc != 8)
    throw std::invalid_argument(
        "usage: meshmixer-core boolean union|intersection|difference A B "
        "OUTPUT MAX_EDGE [TOLERANCE]");
  std::string name = argv[2];
  BooleanOperation operation;
  if (name == "union")
    operation = BooleanOperation::Union;
  else if (name == "intersection")
    operation = BooleanOperation::Intersection;
  else if (name == "difference")
    operation = BooleanOperation::Difference;
  else
    throw std::invalid_argument("Unknown Boolean operation");
  BooleanOptions options;
  std::size_t consumed;
  options.maximum_edge_length = std::stod(argv[6], &consumed);
  if (consumed != std::strlen(argv[6]))
    throw std::invalid_argument("Invalid Boolean edge length");
  options.tolerance = options.maximum_edge_length * .001;
  if (argc >= 8) {
    options.tolerance = std::stod(argv[7], &consumed);
    if (consumed != std::strlen(argv[7]))
      throw std::invalid_argument("Invalid Boolean tolerance");
  }
  auto load = [](const char *path) {
    auto imported = read_mesh_file(path);
    std::vector<const Mesh *> views;
    for (const auto &object : imported)
      views.push_back(object.mesh.get());
    auto combined = combine_meshes(views);
    return weld_exact(*combined);
  };
  auto first = load(argv[3]), second = load(argv[4]);
  auto result = mesh_boolean(*first, *second, operation, options);
  std::ostringstream output(std::ios::binary);
  auto extension = std::filesystem::path(argv[5]).extension().string();
  for (auto &c : extension)
    c = char(std::tolower(static_cast<unsigned char>(c)));
  if (extension == ".obj")
    write_obj(output, {{name, result.get()}});
  else if (extension == ".stl")
    write_binary_stl(output, {result.get()});
  else
    throw std::invalid_argument("Output extension must be OBJ or STL");
  write_atomic(argv[5], output.str());
  std::cout << result->vertex_pool().state().live_count << " vertices, "
            << result->triangle_pool().state().live_count << " triangles\n";
  return 0;
}

int main(int argc, char **argv) {
  if (argc > 1 && std::string(argv[1]) == "make-solid") {
    try {
      return solid_main(argc, argv);
    } catch (const std::exception &error) {
      std::cerr << error.what() << '\n';
      return 1;
    }
  }
  if (argc > 1 && std::string(argv[1]) == "boolean") {
    try {
      return boolean_main(argc, argv);
    } catch (const std::exception &error) {
      std::cerr << error.what() << '\n';
      return 1;
    }
  }
  if (argc > 1 && std::string(argv[1]) == "remesh") {
    try {
      return remesh_main(argc, argv);
    } catch (const std::exception &error) {
      std::cerr << error.what() << '\n';
      return 1;
    }
  }
  bool legacy = argc == 5 && std::string(argv[1]) == "convert-stl" &&
                std::string(argv[4]) == "--no-weld";
  bool generic =
      (argc == 4 || (argc == 5 && std::string(argv[4]) == "--ascii-stl")) &&
      std::string(argv[1]) == "convert";
  if (!legacy && !generic) {
    std::cerr
        << "usage: meshmixer-core convert INPUT.{obj,stl} OUTPUT.{obj,stl} "
           "[--ascii-stl]\n"
        << "       meshmixer-core convert-stl INPUT.stl OUTPUT.stl --no-weld\n";
    return 2;
  }
  try {
    std::vector<ImportedMesh> objects;
    if (legacy) {
      std::ifstream input(argv[2], std::ios::binary);
      if (!input)
        throw std::runtime_error("Cannot open input STL");
      for (auto &mesh : read_binary_stl_unwelded(input))
        objects.push_back({{}, std::move(mesh), {}});
    } else {
      objects = read_mesh_file(argv[2]);
      if (objects.empty())
        throw std::runtime_error("Input has no mesh objects");
    }
    std::vector<const Mesh *> meshes;
    std::vector<NamedMeshView> named;
    std::size_t vertices = 0, triangles = 0;
    for (const auto &object : objects) {
      meshes.push_back(object.mesh.get());
      named.push_back({object.name, object.mesh.get()});
      vertices += object.mesh->vertex_pool().state().live_count;
      triangles += object.mesh->triangle_pool().state().live_count;
      for (const auto &notice : object.notices)
        std::cerr << "Import notice: " << notice << '\n';
    }
    std::ostringstream output(std::ios::binary);
    auto extension = std::filesystem::path(argv[3]).extension().string();
    for (auto &c : extension)
      c = char(std::tolower(static_cast<unsigned char>(c)));
    if (!legacy && argc == 5 && extension != ".stl")
      throw std::invalid_argument("--ascii-stl requires an STL output path");
    if (legacy)
      write_binary_stl(output, meshes);
    else if (extension == ".obj")
      write_obj(output, named);
    else if (extension == ".stl") {
      auto combined = combine_meshes(meshes);
      if (argc == 5)
        write_ascii_stl(output, {{"MeshLux", combined.get()}});
      else
        write_binary_stl(output, {combined.get()});
    } else
      throw std::invalid_argument("Output extension must be OBJ or STL");
    write_atomic(argv[3], output.str());
    std::cout << objects.size() << " objects, " << vertices << " vertices, "
              << triangles << " triangles\n";
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

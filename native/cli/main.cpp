#include "editing.hpp"
#include "mesh_io.hpp"
#include "stl.hpp"
#include <cerrno>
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

int main(int argc, char **argv) {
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

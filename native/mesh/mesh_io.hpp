#pragma once
#include "mesh.hpp"
#include <istream>
#include <ostream>
#include <string>
namespace meshmixer::recovered {
struct ImportedMesh {
  std::string name;
  std::unique_ptr<Mesh> mesh;
  std::vector<std::string> notices;
};
struct NamedMeshView {
  std::string name;
  const Mesh *mesh;
};
std::vector<ImportedMesh> read_obj(std::istream &);
std::vector<ImportedMesh> read_stl_auto(std::istream &);
std::vector<ImportedMesh> read_mesh_file(const std::string &path);
void write_obj(std::ostream &, const std::vector<NamedMeshView> &);
void write_ascii_stl(std::ostream &, const std::vector<NamedMeshView> &);
} // namespace meshmixer::recovered

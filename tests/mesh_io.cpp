#include "mesh_io.hpp"
#include "inspection.hpp"
#include "stl.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace meshmixer::recovered;
void require(bool value, const char *message) {
  if (!value)
    throw std::runtime_error(message);
}
template <class Reader> bool rejects(const std::string &text, Reader reader) {
  try {
    std::istringstream input(text);
    reader(input);
    return false;
  } catch (const std::exception &) {
    return true;
  }
}
int main(int argc, char **argv) {
  std::string obj =
      "\xef\xbb\xbf# concave polygon\r\no Pièce alpha\n"
      "v 0 0 0 1 0 0\nv 2 0 0\nv 2 1 0\nv 1 1 0\nv 1 2 0\nv 0 2 0\n"
      "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nvt .5 .5\nvt .2 .2\nvn 0 0 1\n"
      "g surface\nusemtl paint\nf -6/1/-1 -5/2/-1 -4/3/-1 \\\n -3/4/-1 -2/5/-1 "
      "-1/6/-1\n"
      "o Second\nf 1//1 2//1 3//1\n";
  std::istringstream source(obj);
  auto objects = read_obj(source);
  require(objects.size() == 2 && objects[0].name == "Pièce alpha" &&
              objects[1].name == "Second",
          "OBJ lost object identities");
  require(objects[0].mesh->vertex_pool().state().live_count == 6 &&
              objects[0].mesh->triangle_pool().state().live_count == 4,
          "Concave OBJ triangulation counts wrong");
  require(std::abs(inspect_mesh(*objects[0].mesh).surface_area - 3) < 1e-12,
          "Concave OBJ triangulation changed area");
  require(!objects[0].notices.empty(),
          "OBJ unsupported attributes were silent");
  require(objects[0].mesh->vertex_pool().record(0).auxiliary[0] == 1 &&
              objects[0].mesh->vertex_pool().record(0).auxiliary[1] == 0,
          "OBJ vertex color lost");
  std::ostringstream output;
  write_obj(output, {{objects[0].name, objects[0].mesh.get()},
                     {objects[1].name, objects[1].mesh.get()}});
  std::istringstream roundtrip(output.str());
  auto restored = read_obj(roundtrip);
  require(restored.size() == 2 &&
              restored[1].mesh->triangle_pool().state().live_count == 1,
          "Global OBJ indices broke multi-object roundtrip");
  for (unsigned object = 0; object < 2; ++object) {
    auto &expected = *objects[object].mesh;
    auto &actual = *restored[object].mesh;
    require(expected.triangle_pool().state().live_count ==
                actual.triangle_pool().state().live_count,
            "OBJ roundtrip lost faces");
    for (unsigned face = 0; face < expected.triangle_pool().extent(); ++face)
      for (unsigned corner = 0; corner < 3; ++corner)
        require(
            expected.vertex_pool()
                    .record(
                        expected.triangle_pool().record(face).vertices[corner])
                    .position ==
                actual.vertex_pool()
                    .record(
                        actual.triangle_pool().record(face).vertices[corner])
                    .position,
            "OBJ roundtrip changed geometry");
  }
  for (auto face : {"f 0 1 2\n", "f -4 -2 -1\n", "f 1/1 2/1 3/1\n",
                    "f 1//2 2//2 3//2\n", "f 1 1 3\n"})
    require(rejects(std::string("v 0 0 0\nv 1 0 0\nv 0 1 0\nvn 0 0 1\n") + face,
                    read_obj),
            "Invalid OBJ index was accepted");
  require(rejects("v nan 0 0\n", read_obj),
          "Nonfinite OBJ position was accepted");
  require(rejects("v 0 0 0\nsurf 0 1 0 1 1\n", read_obj),
          "Unsupported freeform OBJ was silently imported");
  std::istringstream weighted("v 2 0 0 2\nv 0 2 0\nv 0 0 0\nf 1 2 3\n");
  auto polygon = read_obj(weighted);
  require(polygon[0].mesh->vertex_pool().record(0).position[0] == 2,
          "Polygonal coordinates incorrectly divided by rational weight");
  std::istringstream orphan("v 0 0 0\nv 1 0 0\nv 0 1 0\nv 99 99 99\nf 1 2 3\n");
  auto orphaned = read_obj(orphan);
  require(inspect_mesh(*orphaned[0].mesh).isolated_vertices == 1,
          "Unreferenced OBJ vertex discarded");
  std::istringstream points("o First\nv 1 2 3\no Second\nv 4 5 6\n");
  auto point_objects = read_obj(points);
  require(point_objects.size() == 2 &&
              point_objects[0].mesh->vertex_pool().state().live_count == 1 &&
              point_objects[1].mesh->vertex_pool().record(0).position[0] == 4,
          "Point-only object data duplicated across objects");
  std::string ascii = "solid One\nfacet normal 0 0 1 outer loop\nvertex 0 0 0 "
                      "vertex 1e0 0 0 vertex 0 1 0\nendloop endfacet\nendsolid "
                      "One\nsolid Empty\nendsolid Empty\n";
  std::istringstream ascii_input(ascii);
  auto solids = read_stl_auto(ascii_input);
  require(solids.size() == 2 && solids[0].name == "One" &&
              solids[0].mesh->vertex_pool().state().live_count == 3 &&
              solids[1].mesh->triangle_pool().state().live_count == 0,
          "ASCII STL solids or empty sections lost");
  std::ostringstream ascii_output;
  write_ascii_stl(ascii_output, {{"One", solids[0].mesh.get()},
                                 {"Empty", solids[1].mesh.get()}});
  std::istringstream ascii_again(ascii_output.str());
  require(read_stl_auto(ascii_again).size() == 2,
          "ASCII STL writer output did not reimport");
  require(rejects("solid broken\nfacet normal 0 0 1\nouter loop\nvertex 0 0 "
                  "0\nendloop\nendfacet\nendsolid\n",
                  read_stl_auto),
          "Truncated ASCII STL accepted");
  require(rejects("solid bad\nfacet normal 0 0 1 outer loop vertex nan 0 0 "
                  "vertex 1 0 0 vertex 0 1 0 endloop endfacet\nendsolid\n",
                  read_stl_auto),
          "Nonfinite ASCII STL accepted");
  std::ostringstream binary(std::ios::binary);
  write_binary_stl(binary, {solids[0].mesh.get()});
  auto bytes = binary.str();
  bytes.replace(0, 12, "solid forged");
  std::istringstream forged(bytes, std::ios::binary);
  auto detected = read_stl_auto(forged);
  require(detected.size() == 1 &&
              detected[0].mesh->triangle_pool().state().live_count == 1,
          "Binary solid header misclassified as ASCII");
  bytes.pop_back();
  require(rejects(bytes, read_stl_auto), "Truncated binary STL accepted");
  auto combined =
      combine_meshes({objects[0].mesh.get(), objects[1].mesh.get()});
  require(combined->triangle_pool().state().live_count == 5,
          "Scene combination dropped faces");
  if (argc > 1) {
    std::filesystem::create_directories(argv[1]);
    std::ofstream obj_file(std::filesystem::path(argv[1]) / "concave.obj");
    obj_file << output.str();
    std::ofstream stl_file(std::filesystem::path(argv[1]) /
                           "triangle-ascii.stl");
    stl_file << ascii_output.str();
  }
  std::cout << "OBJ identities/indices, polygon triangulation, normals/colors, "
               "STL autodetection and malformed input checks passed\n";
}

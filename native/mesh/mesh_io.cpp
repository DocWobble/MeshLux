#include "mesh_io.hpp"
#include "polygon.hpp"
#include "stl.hpp"
#include "stl_conversion.hpp"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <climits>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <limits>
#include <locale>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

namespace meshmixer::recovered {
namespace {
using Point = std::array<double, 3>;
bool live(int count) { return count > 0 && count != INT_MAX; }
std::string trim(std::string text) {
  auto first = text.find_first_not_of(" \t\r\n");
  return first == std::string::npos
             ? std::string()
             : text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}
double number(const std::string &text) {
  std::istringstream stream(text);
  stream.imbue(std::locale::classic());
  double value;
  if (!(stream >> value) || !(stream >> std::ws).eof() ||
      !std::isfinite(value) ||
      std::abs(value) > std::numeric_limits<float>::max())
    throw std::invalid_argument("Invalid or non-finite numeric value");
  return value;
}
unsigned index(const std::string &text, std::size_t size) {
  long long value = 0;
  auto first = text.data(), last = first + text.size();
  if (first != last && *first == '+')
    ++first;
  auto parsed = std::from_chars(first, last, value);
  if (parsed.ec != std::errc() || parsed.ptr != last || !value ||
      (value > 0 && std::uint64_t(value) > size) ||
      (value < 0 && value < -static_cast<long long>(size)))
    throw std::invalid_argument("Face references an invalid OBJ index");
  return static_cast<unsigned>(
      value > 0 ? value - 1 : static_cast<long long>(size) + value);
}
std::vector<std::string> words(const std::string &line) {
  std::istringstream stream(line);
  std::vector<std::string> result;
  std::string word;
  while (stream >> word)
    result.push_back(word);
  return result;
}
struct Vertex {
  Point position;
  std::array<float, 4> color = {1, 1, 1, 1};
};
struct Corner {
  unsigned vertex;
  long long normal = -1;
};
struct Face {
  std::vector<Corner> corners;
  unsigned line;
};
struct ObjObject {
  std::string name;
  std::vector<Face> faces;
  bool declared = false;
  std::vector<unsigned> declaredVertices;
};
void validate_geometry(const Mesh &mesh) {
  for (unsigned id = 0; id < mesh.vertex_pool().extent(); ++id) {
    const auto &vertex = mesh.vertex_pool().record(id);
    if (!live(vertex.reference_count))
      continue;
    for (auto value : vertex.position)
      if (!std::isfinite(value))
        throw std::invalid_argument("Mesh contains non-finite positions");
    for (auto value : vertex.normal)
      if (!std::isfinite(value))
        throw std::invalid_argument("Mesh contains non-finite normals");
    for (auto value : vertex.auxiliary)
      if (!std::isfinite(value))
        throw std::invalid_argument(
            "Mesh contains non-finite vertex attributes");
  }
}
std::string safe_name(std::string name) {
  if (name.empty())
    name = "Mesh";
  for (auto &c : name)
    if (c == '\r' || c == '\n' || c == '#' || c == '\\' || c == '\0')
      c = '_';
  return name;
}
std::string token(std::istream &in) {
  std::string text;
  while (in >> text) {
    if (!text.empty() && text[0] == '#') {
      std::getline(in, text);
      continue;
    }
    return text;
  }
  throw std::invalid_argument("Unexpected end of ASCII STL");
}
void expect(std::istream &in, const char *expected) {
  if (token(in) != expected)
    throw std::invalid_argument(std::string("ASCII STL expected ") + expected);
}
bool binary_layout(const std::string &bytes) {
  if (bytes.size() < 80)
    return false;
  std::size_t cursor = 80;
  while (cursor < bytes.size()) {
    if (bytes.size() - cursor < 4)
      return false;
    std::uint32_t count = 0;
    for (unsigned i = 0; i < 4; ++i)
      count |= std::uint32_t(static_cast<unsigned char>(bytes[cursor++]))
               << (8 * i);
    if (!count)
      return true;
    if (count > (bytes.size() - cursor) / 50)
      return false;
    cursor += std::size_t(count) * 50;
  }
  return true;
}
} // namespace

std::vector<ImportedMesh> read_obj(std::istream &input) {
  std::vector<Vertex> vertices;
  std::vector<Point> normals;
  std::size_t texture_count = 0;
  std::vector<ObjObject> objects(1);
  std::set<std::string> notices;
  std::string line;
  unsigned line_number = 0;
  while (std::getline(input, line)) {
    ++line_number;
    if (line_number == 1 && line.compare(0, 3, "\xef\xbb\xbf") == 0)
      line.erase(0, 3);
    if (line.find('\0') != std::string::npos)
      throw std::invalid_argument("OBJ contains binary data");
    auto comment = line.find('#');
    if (comment != std::string::npos)
      line.erase(comment);
    line = trim(line);
    while (!line.empty() && line.back() == '\\') {
      line.pop_back();
      std::string continuation;
      if (!std::getline(input, continuation))
        throw std::invalid_argument("Unfinished OBJ line continuation");
      ++line_number;
      auto marker = continuation.find('#');
      if (marker != std::string::npos)
        continuation.erase(marker);
      line = trim(line + " " + continuation);
    }
    auto fields = words(line);
    if (fields.empty())
      continue;
    try {
      const auto &kind = fields[0];
      if (kind == "v") {
        if (fields.size() != 4 && fields.size() != 5 && fields.size() != 7)
          throw std::invalid_argument("Unsupported OBJ vertex layout");
        Vertex vertex;
        for (unsigned axis = 0; axis < 3; ++axis)
          vertex.position[axis] = number(fields[axis + 1]);
        if (fields.size() == 5)
          (void)number(fields[4]);
        if (fields.size() == 7)
          for (unsigned axis = 0; axis < 3; ++axis)
            vertex.color[axis] = float(number(fields[axis + 4]));
        if (vertices.size() >= UINT_MAX)
          throw std::length_error("OBJ exceeds mesh vertex index range");
        objects.back().declaredVertices.push_back(vertices.size());
        vertices.push_back(vertex);
      } else if (kind == "vn") {
        if (fields.size() != 4)
          throw std::invalid_argument("Invalid OBJ normal");
        normals.push_back(
            {number(fields[1]), number(fields[2]), number(fields[3])});
      } else if (kind == "vt") {
        if (fields.size() < 2 || fields.size() > 4)
          throw std::invalid_argument("Invalid OBJ texture coordinate");
        for (unsigned i = 1; i < fields.size(); ++i)
          (void)number(fields[i]);
        ++texture_count;
        notices.insert("Texture coordinates are present. Texture mapping "
                       "support is pending.");
      } else if (kind == "o") {
        if (objects.back().declared || !objects.back().faces.empty())
          objects.push_back({});
        objects.back().name = trim(line.substr(1));
        objects.back().declared = true;
      } else if (kind == "f") {
        if (fields.size() < 4)
          throw std::invalid_argument("OBJ face has fewer than three vertices");
        Face face;
        face.line = line_number;
        for (unsigned i = 1; i < fields.size(); ++i) {
          const auto &reference = fields[i];
          auto slash = reference.find('/');
          Corner corner{index(reference.substr(0, slash), vertices.size())};
          if (slash != std::string::npos) {
            auto second = reference.find('/', slash + 1);
            auto texture = reference.substr(
                slash + 1,
                second == std::string::npos ? second : second - slash - 1);
            if (!texture.empty())
              (void)index(texture, texture_count);
            if (second != std::string::npos) {
              if (reference.find('/', second + 1) != std::string::npos)
                throw std::invalid_argument("Invalid OBJ corner reference");
              auto normal = reference.substr(second + 1);
              if (!normal.empty())
                corner.normal = index(normal, normals.size());
              else
                throw std::invalid_argument("OBJ corner normal index is empty");
            } else if (texture.empty())
              throw std::invalid_argument("OBJ corner texture index is empty");
          }
          face.corners.push_back(corner);
        }
        objects.back().faces.push_back(std::move(face));
      } else if (kind == "mtllib" || kind == "usemtl") {
        notices.insert("Material records are present. Material rendering "
                       "support is pending.");
      } else if (kind == "g" || kind == "s") {
        notices.insert("OBJ face/smoothing groups are present. Group editing "
                       "support is pending.");
      } else
        throw std::invalid_argument("Unsupported OBJ record type");
    } catch (const std::exception &error) {
      throw std::invalid_argument("OBJ line " + std::to_string(line_number) +
                                  ": " + error.what());
    }
  }
  if (input.bad())
    throw std::ios_base::failure("OBJ read failed");
  std::vector<ImportedMesh> result;
  bool has_faces = false;
  for (const auto &object : objects)
    has_faces = has_faces || !object.faces.empty();
  std::set<unsigned> referenced;
  for (const auto &object : objects)
    for (const auto &face : object.faces)
      for (const auto &corner : face.corners)
        referenced.insert(corner.vertex);
  for (const auto &object : objects) {
    if (object.faces.empty() && !object.declared && has_faces)
      continue;
    if (object.faces.empty() && !object.declared && vertices.empty())
      continue;
    auto mesh = std::make_unique<Mesh>();
    std::map<unsigned, unsigned> ids;
    std::map<unsigned, Point> normal_sum, first_normal, geometric_normal;
    std::map<unsigned, unsigned> normal_count;
    std::set<std::string> object_notices = notices;
    auto add_vertex = [&](unsigned source) {
      auto found = ids.find(source);
      if (found != ids.end())
        return found->second;
      std::array<float, 3> p;
      for (unsigned k = 0; k < 3; ++k)
        p[k] = float(vertices[source].position[k]);
      auto id = mesh->append_vertex(p.data());
      ids[source] = id;
      mesh->vertex_pool().record(id).auxiliary = vertices[source].color;
      return id;
    };
    for (const auto &face : object.faces) {
      try {
        std::vector<Point> polygon;
        for (const auto &corner : face.corners) {
          add_vertex(corner.vertex);
          polygon.push_back(vertices[corner.vertex].position);
          if (corner.normal >= 0) {
            const auto &normal = normals[corner.normal];
            if (normal_count[corner.vertex] &&
                first_normal[corner.vertex] != normal)
              object_notices.insert(
                  "Per-corner normals were averaged at shared vertices.");
            else if (!normal_count[corner.vertex])
              first_normal[corner.vertex] = normal;
            for (unsigned k = 0; k < 3; ++k)
              normal_sum[corner.vertex][k] += normal[k];
            ++normal_count[corner.vertex];
          }
        }
        std::vector<std::array<unsigned, 3>> triangles;
        if (polygon.size() == 3)
          triangles.push_back({0, 1, 2});
        else {
          double extent = 0;
          for (const auto &p : polygon)
            extent = std::max(extent, std::hypot(p[0] - polygon[0][0],
                                                 p[1] - polygon[0][1],
                                                 p[2] - polygon[0][2]));
          auto triangulation = triangulate_polygon(polygon, extent);
          for (const auto &p : polygon) {
            double distance = 0;
            for (unsigned k = 0; k < 3; ++k)
              distance +=
                  (p[k] - triangulation.origin[k]) * triangulation.normal[k];
            if (std::abs(distance) > extent * 1e-5)
              object_notices.insert(
                  "Nonplanar polygons were triangulated by projection.");
          }
          triangles = std::move(triangulation.triangles);
        }
        for (const auto &triangle : triangles) {
          unsigned a = ids.at(face.corners[triangle[0]].vertex),
                   b = ids.at(face.corners[triangle[1]].vertex),
                   c = ids.at(face.corners[triangle[2]].vertex);
          if (a == b || a == c || b == c)
            throw std::invalid_argument("OBJ face repeats a vertex index");
          mesh->append_triangle(a, b, c);
        }
      } catch (const std::exception &error) {
        throw std::invalid_argument("OBJ face at line " +
                                    std::to_string(face.line) + ": " +
                                    error.what());
      }
    }
    if (!has_faces) {
      for (auto id : object.declaredVertices)
        add_vertex(id);
      if (!object.declaredVertices.empty())
        object_notices.insert("Point-only OBJ data imported. Surface "
                              "reconstruction support is pending.");
    }
    for (unsigned face = 0; face < mesh->triangle_pool().extent(); ++face) {
      auto v = mesh->triangle_pool().record(face).vertices;
      const auto &a = mesh->vertex_pool().record(v[0]).position;
      const auto &b = mesh->vertex_pool().record(v[1]).position;
      const auto &c = mesh->vertex_pool().record(v[2]).position;
      Point cross{};
      for (unsigned k = 0; k < 3; ++k)
        cross[k] = (double(b[(k + 1) % 3]) - a[(k + 1) % 3]) *
                       (double(c[(k + 2) % 3]) - a[(k + 2) % 3]) -
                   (double(b[(k + 2) % 3]) - a[(k + 2) % 3]) *
                       (double(c[(k + 1) % 3]) - a[(k + 1) % 3]);
      for (auto id : v)
        for (unsigned k = 0; k < 3; ++k)
          geometric_normal[id][k] += cross[k];
    }
    for (const auto &entry : ids) {
      auto source = entry.first, id = entry.second;
      Point normal;
      if (normal_count[source])
        normal = normal_sum[source];
      else
        normal = geometric_normal[id];
      double length = std::hypot(normal[0], normal[1], normal[2]);
      for (unsigned k = 0; k < 3; ++k)
        mesh->vertex_pool().record(id).normal[k] =
            length > 0 ? float(normal[k] / length) : 0;
    }
    result.push_back({object.name,
                      std::move(mesh),
                      {object_notices.begin(), object_notices.end()}});
  }
  if (has_faces && !result.empty())
    for (unsigned id = 0; id < vertices.size(); ++id)
      if (!referenced.count(id)) {
        std::array<float, 3> position;
        for (unsigned k = 0; k < 3; ++k)
          position[k] = float(vertices[id].position[k]);
        auto added = result.front().mesh->append_vertex(position.data());
        result.front().mesh->vertex_pool().record(added).auxiliary =
            vertices[id].color;
      }
  if (result.empty())
    throw std::invalid_argument("OBJ contains no supported geometry");
  return result;
}

std::vector<ImportedMesh> read_stl_auto(std::istream &input) {
  std::string data((std::istreambuf_iterator<char>(input)), {});
  if (input.bad())
    throw std::ios_base::failure("STL read failed");
  std::vector<ImportedMesh> result;
  if (binary_layout(data)) {
    std::istringstream stream(data, std::ios::binary);
    for (auto &mesh : read_binary_stl_unwelded(stream)) {
      validate_geometry(*mesh);
      result.push_back({{}, std::move(mesh), {}});
    }
    return result;
  }
  std::istringstream stream(data);
  stream.imbue(std::locale::classic());
  if (data.compare(0, 3, "\xef\xbb\xbf") == 0)
    stream.seekg(3);
  while (stream >> std::ws && !stream.eof()) {
    expect(stream, "solid");
    std::string name;
    std::getline(stream, name);
    StlSoup soup;
    for (;;) {
      auto word = token(stream);
      if (word == "endsolid") {
        std::string ending;
        std::getline(stream, ending);
        break;
      }
      if (word != "facet")
        throw std::invalid_argument("ASCII STL expected facet or endsolid");
      expect(stream, "normal");
      for (unsigned i = 0; i < 3; ++i)
        (void)number(token(stream));
      expect(stream, "outer");
      expect(stream, "loop");
      StlSoupFace face;
      for (unsigned vertex = 0; vertex < 3; ++vertex) {
        expect(stream, "vertex");
        Point p;
        for (auto &coordinate : p)
          coordinate = number(token(stream));
        if (soup.positions.size() >= UINT_MAX)
          throw std::length_error("STL exceeds vertex index range");
        face.vertices[vertex] = soup.positions.size();
        soup.positions.push_back(p);
      }
      expect(stream, "endloop");
      expect(stream, "endfacet");
      soup.faces.push_back(face);
    }
    result.push_back(
        {trim(name), convert_stl_soup(soup, StlVertexMerge::None), {}});
  }
  if (result.empty())
    throw std::invalid_argument("STL contains no solid records");
  return result;
}
std::vector<ImportedMesh> read_mesh_file(const std::string &path) {
  std::ifstream stream(path, std::ios::binary);
  if (!stream)
    throw std::runtime_error("Cannot open mesh file");
  auto extension = std::filesystem::path(path).extension().string();
  std::transform(extension.begin(), extension.end(), extension.begin(),
                 [](unsigned char c) { return char(std::tolower(c)); });
  if (extension == ".obj")
    return read_obj(stream);
  if (extension == ".stl")
    return read_stl_auto(stream);
  throw std::invalid_argument("Supported mesh extensions are OBJ and STL");
}
void write_obj(std::ostream &output,
               const std::vector<NamedMeshView> &objects) {
  output.imbue(std::locale::classic());
  output << std::setprecision(std::numeric_limits<float>::max_digits10);
  output << "# MeshLux polygon mesh\n";
  std::size_t offset = 0;
  for (const auto &object : objects) {
    validate_geometry(*object.mesh);
    output << "o " << safe_name(object.name) << '\n';
    std::map<unsigned, std::size_t> ids;
    for (unsigned id = 0; id < object.mesh->vertex_pool().extent(); ++id) {
      const auto &vertex = object.mesh->vertex_pool().record(id);
      if (!live(vertex.reference_count))
        continue;
      ids[id] = ++offset;
      output << "v";
      for (auto value : vertex.position)
        output << ' ' << value;
      for (unsigned k = 0; k < 3; ++k)
        output << ' ' << vertex.auxiliary[k];
      output << '\n';
    }
    for (unsigned id = 0; id < object.mesh->vertex_pool().extent(); ++id) {
      const auto &vertex = object.mesh->vertex_pool().record(id);
      if (!live(vertex.reference_count))
        continue;
      output << "vn";
      for (auto value : vertex.normal)
        output << ' ' << value;
      output << '\n';
    }
    for (unsigned id = 0; id < object.mesh->triangle_pool().extent(); ++id) {
      const auto &face = object.mesh->triangle_pool().record(id);
      if (!live(face.reference_count))
        continue;
      output << "f";
      for (auto vertex : face.vertices)
        output << ' ' << ids.at(vertex) << "//" << ids.at(vertex);
      output << '\n';
    }
  }
  if (!output)
    throw std::ios_base::failure("OBJ write failed");
}
void write_ascii_stl(std::ostream &output,
                     const std::vector<NamedMeshView> &objects) {
  output.imbue(std::locale::classic());
  output << std::setprecision(std::numeric_limits<float>::max_digits10);
  for (const auto &object : objects) {
    validate_geometry(*object.mesh);
    auto name = safe_name(object.name);
    output << "solid " << name << '\n';
    for (unsigned id = 0; id < object.mesh->triangle_pool().extent(); ++id) {
      const auto &face = object.mesh->triangle_pool().record(id);
      if (!live(face.reference_count))
        continue;
      auto normal = facet_normal(
          object.mesh->vertex_pool().record(face.vertices[0]).position.data(),
          object.mesh->vertex_pool().record(face.vertices[1]).position.data(),
          object.mesh->vertex_pool().record(face.vertices[2]).position.data());
      output << "  facet normal";
      for (auto value : normal)
        output << ' ' << value;
      output << "\n    outer loop\n";
      for (auto vertex : face.vertices) {
        output << "      vertex";
        for (auto value : object.mesh->vertex_pool().record(vertex).position)
          output << ' ' << value;
        output << '\n';
      }
      output << "    endloop\n  endfacet\n";
    }
    output << "endsolid " << name << '\n';
  }
  if (!output)
    throw std::ios_base::failure("ASCII STL write failed");
}
} // namespace meshmixer::recovered

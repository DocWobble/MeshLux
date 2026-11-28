#pragma once
#include "editing.hpp"
#include <functional>
namespace meshmixer::recovered {
enum class ExtrudeDirection { Normal, Constant, X, Y, Z };
enum class ExtrudeEnd { Offset, Flat };
struct ExtrudeOptions {
  double distance=.1;
  ExtrudeDirection direction=ExtrudeDirection::Constant;
  ExtrudeEnd end=ExtrudeEnd::Offset;
  unsigned wall_segments=3;
  std::size_t maximum_triangles=1000000;
  std::function<bool()> cancelled;
};
struct ExtrudeResult {std::unique_ptr<Mesh> mesh;FaceSelection cap_faces;std::size_t boundary_edges=0;};
ExtrudeResult extrude_region(const Mesh&,const FaceSelection&,const ExtrudeOptions&);
}

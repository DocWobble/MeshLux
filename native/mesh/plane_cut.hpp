#pragma once
#include "editing.hpp"
#include <functional>
namespace meshmixer::recovered {
struct PlaneCutOptions {
  std::array<double,3> origin{}, normal{0,1,0};
  bool fill = true;
  std::size_t maximum_triangles = 1000000;
  std::function<bool()> cancelled;
};
struct PlaneCutResult {std::unique_ptr<Mesh> positive,negative;};
PlaneCutResult plane_cut(const Mesh&,const PlaneCutOptions&);
}

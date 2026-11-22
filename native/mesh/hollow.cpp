#include "hollow.hpp"
#include "boolean.hpp"
#include "inspection.hpp"
#include "spatial.hpp"
#include <cmath>
#include <stdexcept>
namespace meshmixer::recovered {
HollowResult hollow_mesh(const Mesh& source,const HollowOptions& o) {
  auto cancel=[&]{if(o.cancelled && o.cancelled())throw std::runtime_error("Hollow cancelled");};
  cancel();
  if(!std::isfinite(o.wall_thickness) || o.wall_thickness<=0 || o.solid_accuracy<8 || o.solid_accuracy>256 ||
     o.mesh_density<8 || o.mesh_density>256 || !o.maximum_field_samples || !o.maximum_triangles || o.holes.size()>64)
    throw std::invalid_argument("Invalid hollow parameters");
  auto clean=inspect_mesh(source).boundary_count ? weld_exact(source) : copy_mesh(source);
  auto report=inspect_mesh(*clean);
  if(!report.volume_reliable || report.signed_volume<=0 || report.degenerate_faces || report.duplicate_faces)
    throw std::invalid_argument("Hollow requires a closed, outward-oriented manifold. Repair or Make Solid first.");
  double extent=0;for(int k=0;k<3;++k)extent=std::max(extent,report.maximum[k]-report.minimum[k]);
  if(extent/std::min(o.solid_accuracy,o.mesh_density)>o.wall_thickness*.5)
    throw std::invalid_argument("Wall thickness is undersampled. Increase both resolutions or the nominal wall thickness.");
  SolidOptions solid;solid.solid_type=SolidType::Accurate;
  solid.solid_accuracy=o.solid_accuracy;solid.mesh_density=o.mesh_density;
  solid.offset_distance=-o.wall_thickness;solid.maximum_field_samples=o.maximum_field_samples;
  solid.maximum_triangles=o.maximum_triangles;solid.cancelled=o.cancelled;
  auto inner=make_solid(*clean,solid);cancel();
  auto cavity=inspect_mesh(*inner);
  if(!cavity.volume_reliable || cavity.signed_volume<=0 || cavity.signed_volume>=report.signed_volume)
    throw std::runtime_error("No usable inward cavity at these settings");
  BooleanOptions boolean;boolean.maximum_triangles=o.maximum_triangles;boolean.cancelled=o.cancelled;
  auto shell=mesh_boolean(*clean,*inner,BooleanOperation::Difference,boolean);
  auto shellReport=inspect_mesh(*shell);
  if(!shellReport.volume_reliable || shellReport.signed_volume<=0 || shellReport.signed_volume>=report.signed_volume)
    throw std::runtime_error("Hollow did not remove a valid interior cavity");
  MeshSpatial exterior(*clean), interior(*inner);
  for(const auto& hole:o.holes) {
    cancel();
    if(!std::isfinite(hole.radius) || hole.radius<=0 || !std::isfinite(hole.depth) || hole.depth<=0)
      throw std::invalid_argument("Escape hole radius and depth must be positive");
    SpatialPoint axis{}, center{};double length=0;
    for(int k=0;k<3;++k) {
      if(!std::isfinite(hole.center[k]) || !std::isfinite(hole.direction[k]))throw std::invalid_argument("Invalid escape hole position or axis");
      axis[k]=hole.direction[k];center[k]=hole.center[k];length+=axis[k]*axis[k];
    }
    if(length<1e-20)throw std::invalid_argument("Escape hole axis is zero");
    length=std::sqrt(length);for(auto& v:axis)v/=length;
    const double pad=std::max(hole.radius,2*extent/o.solid_accuracy);
    SpatialPoint start{},end{};
    for(int k=0;k<3;++k){start[k]=center[k]-axis[k]*pad;end[k]=center[k]+axis[k]*hole.depth;}
    if(exterior.side(start,extent*1e-7)!=SurfaceSide::Outside || interior.side(end,extent*1e-7)!=SurfaceSide::Inside)
      throw std::invalid_argument("Escape hole must start outside and end inside the cavity. Adjust position, direction or depth.");
    // Orthonormal frame for a closed 64-sided drilling cylinder.
    SpatialPoint u=std::abs(axis[0])<.8 ? SpatialPoint{1,0,0} : SpatialPoint{0,1,0};
    const double projection=u[0]*axis[0]+u[1]*axis[1]+u[2]*axis[2];
    double ulength=0;for(int k=0;k<3;++k){u[k]-=projection*axis[k];ulength+=u[k]*u[k];}
    for(auto& v:u)v/=std::sqrt(ulength);
    SpatialPoint v{axis[1]*u[2]-axis[2]*u[1],axis[2]*u[0]-axis[0]*u[2],axis[0]*u[1]-axis[1]*u[0]};
    Mesh drill;constexpr unsigned segments=64;
    for(const auto& p:{start,end})for(unsigned i=0;i<segments;++i) {
      const double angle=2*3.14159265358979323846*i/segments;float point[3];
      for(int k=0;k<3;++k)point[k]=float(p[k]+hole.radius*(std::cos(angle)*u[k]+std::sin(angle)*v[k]));
      drill.append_vertex(point);
    }
    float a[3],b[3];for(int k=0;k<3;++k){a[k]=start[k];b[k]=end[k];}
    const auto first=drill.append_vertex(a),last=drill.append_vertex(b);
    for(unsigned i=0;i<segments;++i) {
      const auto j=(i+1)%segments;
      drill.append_triangle(first,j,i);drill.append_triangle(last,segments+i,segments+j);
      drill.append_triangle(i,j,segments+j);drill.append_triangle(i,segments+j,segments+i);
    }
    const auto before=inspect_mesh(*shell);
    shell=mesh_boolean(*shell,drill,BooleanOperation::Difference,boolean);cancel();
    const auto after=inspect_mesh(*shell);
    if(!after.volume_reliable || after.signed_volume<=0 || after.signed_volume>=before.signed_volume)
      throw std::runtime_error("Escape hole did not remove a valid channel");
  }
  cancel();
  return {std::move(shell),report.signed_volume,report.signed_volume-shellReport.signed_volume};
}
}

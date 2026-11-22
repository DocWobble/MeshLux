#include "thickness.hpp"
#include <climits>
#include <cmath>
#include <stdexcept>
namespace meshmixer::recovered {
namespace {
using P=SpatialPoint;
P sub(P a,P b){for(int k=0;k<3;++k)a[k]-=b[k];return a;}
P cross(P a,P b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
double dot(P a,P b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
}
ThicknessReport measure_wall_thickness(const Mesh& mesh,const ThicknessOptions& o){
  auto cancel=[&]{if(o.cancelled && o.cancelled())throw std::runtime_error("Thickness analysis cancelled");};cancel();
  if(!std::isfinite(o.threshold) || o.threshold<=0 || !std::isfinite(o.sample_spacing) || o.sample_spacing<=0 || !o.maximum_samples)
    throw std::invalid_argument("Invalid thickness threshold, spacing or sample budget");
  const auto& m=o.transform;
  if(m[3]!=0 || m[7]!=0 || m[11]!=0 || m[15]!=1)throw std::invalid_argument("Thickness requires an affine transform");
  const double det=m[0]*(m[5]*m[10]-m[9]*m[6])-m[4]*(m[1]*m[10]-m[9]*m[2])+m[8]*(m[1]*m[6]-m[5]*m[2]);
  if(!std::isfinite(det) || det==0)throw std::invalid_argument("Thickness transform is singular or nonfinite");
  auto inspection=inspect_mesh(mesh,o.transform);
  if(!inspection.volume_reliable || inspection.signed_volume<=0)
    throw std::invalid_argument("Thickness analysis requires closed, outward-oriented manifold geometry. Weld STL seams, repair or Make Solid first.");
  double extent=0;P center{};
  for(int k=0;k<3;++k){extent=std::max(extent,inspection.maximum[k]-inspection.minimum[k]);center[k]=inspection.minimum[k]+(inspection.maximum[k]-inspection.minimum[k])*.5;}
  if(!(extent>0) || !std::isfinite(extent))throw std::invalid_argument("Invalid thickness analysis bounds");
  std::vector<std::array<P,3>> triangles;std::vector<unsigned> ids, divisions;
  std::size_t sample_count=0;
  for(unsigned f=0;f<mesh.triangle_pool().extent();++f){
    const auto& face=mesh.triangle_pool().record(f);if(face.reference_count<=0 || face.reference_count==INT_MAX)continue;
    cancel();std::array<P,3> t;
    for(int corner=0;corner<3;++corner){auto p=mesh.vertex_pool().record(face.vertices[corner]).position;
      for(int k=0;k<3;++k)t[corner][k]=((m[k]*p[0]+m[4+k]*p[1]+m[8+k]*p[2]+m[12+k])-center[k])/extent;}
    if(det<0)std::swap(t[1],t[2]);
    double longest=0;for(int k=0;k<3;++k){auto e=sub(t[(k+1)%3],t[k]);longest=std::max(longest,std::sqrt(dot(e,e))*extent);}
    double n=std::max(1.,std::ceil(longest/o.sample_spacing));
    if(n>4096 || n*n>o.maximum_samples-sample_count)throw std::runtime_error("Thickness sample budget exceeded; increase spacing or the sample budget");
    sample_count+=std::size_t(n)*std::size_t(n);divisions.push_back(unsigned(n));triangles.push_back(t);ids.push_back(f);
  }
  MeshSpatial tree(triangles,ids);ThicknessReport report;report.faces.reserve(ids.size());
  report.comparison_tolerance=64*std::numeric_limits<double>::epsilon()*extent;
  for(std::size_t f=0;f<triangles.size();++f){
    cancel();const auto& t=triangles[f];auto normal=cross(sub(t[1],t[0]),sub(t[2],t[0]));
    const double length=std::sqrt(dot(normal,normal));for(auto& v:normal)v/=-length;
    FaceThickness measured;measured.face=ids[f];const unsigned n=divisions[f];
    auto sample=[&](double u,double v){
      cancel();P point{};for(int k=0;k<3;++k)point[k]=t[0][k]*(1-u-v)+t[1][k]*u+t[2][k]*v;
      auto hit=tree.ray_first(point,normal,ids[f],o.cancelled);++measured.samples;++report.samples;
      // The first intersection must leave material. Missing, near-zero or
      // back-facing hits are unresolved, never evidence of a thick region.
      if(!hit || hit->distance<=1e-12 || dot(normal,hit->normal)<=1e-8){++measured.unresolved;++report.unresolved_samples;return;}
      const double distance=hit->distance*extent;
      measured.maximum=std::max(measured.maximum,distance);
      if(distance<measured.minimum){measured.minimum=distance;measured.opposing_face=hit->triangle;measured.direction=normal;
        for(int k=0;k<3;++k){measured.origin[k]=center[k]+point[k]*extent;measured.opposite[k]=center[k]+hit->point[k]*extent;}}
    };
    for(unsigned i=0;i<n;++i)for(unsigned j=0;j<n-i;++j){sample((i+1./3)/n,(j+1./3)/n);if(i+j+1<n)sample((i+2./3)/n,(j+2./3)/n);}
    measured.threshold_ambiguous=std::isfinite(measured.minimum) && std::abs(measured.minimum-o.threshold)<=report.comparison_tolerance;
    if(measured.minimum<o.threshold-report.comparison_tolerance)report.thin_faces.insert(ids[f]);
    if(measured.unresolved || measured.threshold_ambiguous)report.unresolved_faces.insert(ids[f]);
    report.minimum=std::min(report.minimum,measured.minimum);report.maximum=std::max(report.maximum,measured.maximum);report.faces.push_back(measured);
  }
  cancel();return report;
}
}

#include "plane_cut.hpp"
#include "inspection.hpp"
#include "solid_boolean.hpp"
#include <manifold/manifold.h>
#include <climits>
#include <cmath>
#include <map>
#include <stdexcept>
namespace meshmixer::recovered {
namespace {
bool live(int n){return n>0 && n!=INT_MAX;}
using Edge=std::pair<unsigned,unsigned>;
struct ClipVertex {Edge key;std::array<float,3> position,normal;std::array<float,4> color;unsigned flags=0;};
}
PlaneCutResult plane_cut(const Mesh& input,const PlaneCutOptions& o){
  auto cancel=[&]{if(o.cancelled && o.cancelled())throw std::runtime_error("Plane Cut cancelled");};cancel();
  double length=0;for(int k=0;k<3;++k){if(!std::isfinite(o.origin[k]) || !std::isfinite(o.normal[k]))throw std::invalid_argument("Plane contains nonfinite values");length+=o.normal[k]*o.normal[k];}
  if(!(length>0) || !std::isfinite(length) || !o.maximum_triangles)throw std::invalid_argument("Plane normal is zero or parameters are invalid");
  auto normal=o.normal;for(auto& n:normal)n/=std::sqrt(length);
  auto initial=inspect_mesh(input);bool seams=false;
  if(initial.boundary_count){std::set<std::array<float,3>> positions;
    for(unsigned v=0;v<input.vertex_pool().extent();++v)if(live(input.vertex_pool().record(v).reference_count) && !positions.insert(input.vertex_pool().record(v).position).second){seams=true;break;}}
  auto source=seams?weld_exact(input):copy_mesh(input);auto report=inspect_mesh(*source);
  if(!report.has_bounds || report.nonfinite_faces || report.degenerate_faces || report.duplicate_faces || report.winding_edges || report.nonmanifold_edges || report.nonmanifold_vertices)
    throw std::invalid_argument("Plane Cut requires finite, consistently wound manifold surfaces");
  if(o.fill && (!report.volume_reliable || report.signed_volume<=0))throw std::invalid_argument("Filled Plane Cut requires a closed outward-oriented mesh. Use No Fill or repair first.");
  PlaneCutResult result;
  if(o.fill){
    BooleanOptions boolean;boolean.maximum_triangles=o.maximum_triangles;boolean.cancelled=o.cancelled;
    auto solid=solid_from_mesh(*source,boolean);cancel();
    const double offset=normal[0]*o.origin[0]+normal[1]*o.origin[1]+normal[2]*o.origin[2];
    auto halves=solid.SplitByPlane({normal[0],normal[1],normal[2]},offset);cancel();
    result.positive=mesh_from_solid(halves.first,boolean);result.negative=mesh_from_solid(halves.second,boolean);
  }else{
    // Canonical edge intersections are shared by both half meshes. Original
    // vertices on the plane retain their identity within each output.
    std::vector<double> distances(source->vertex_pool().extent());
    for(unsigned v=0;v<distances.size();++v)if(live(source->vertex_pool().record(v).reference_count)){
      const auto& p=source->vertex_pool().record(v).position;
      for(int k=0;k<3;++k)distances[v]+=(double(p[k])-o.origin[k])*normal[k];
    }
    std::map<Edge,ClipVertex> vertices;
    auto vertex=[&](unsigned id)->ClipVertex{
      const auto& v=source->vertex_pool().record(id);return {{id,id},v.position,v.normal,v.auxiliary,v.flags};
    };
    auto intersect=[&](unsigned a,unsigned b)->ClipVertex{
      if(distances[a]==0)return vertex(a);if(distances[b]==0)return vertex(b);
      auto pair=std::minmax(a,b);Edge key{pair.first,pair.second};auto found=vertices.find(key);if(found!=vertices.end())return found->second;
      const auto& first=source->vertex_pool().record(key.first);const auto& last=source->vertex_pool().record(key.second);
      const double t=distances[key.first]/(distances[key.first]-distances[key.second]);
      ClipVertex v;v.key=key;v.flags=first.flags&last.flags;double norm=0;
      for(int k=0;k<3;++k){v.position[k]=float(first.position[k]+t*(double(last.position[k])-first.position[k]));v.normal[k]=float(first.normal[k]+t*(double(last.normal[k])-first.normal[k]));norm+=double(v.normal[k])*v.normal[k];}
      if(norm>0)for(auto& n:v.normal)n/=std::sqrt(norm);
      for(int k=0;k<4;++k)v.color[k]=float(first.auxiliary[k]+t*(double(last.auxiliary[k])-first.auxiliary[k]));
      vertices.emplace(key,v);return v;
    };
    result.positive=std::make_unique<Mesh>();result.negative=std::make_unique<Mesh>();std::size_t total=0;
    for(int side:{1,-1}){
      auto& output=side==1?*result.positive:*result.negative;std::map<Edge,unsigned> ids;
      auto add=[&](const ClipVertex& v){auto found=ids.find(v.key);if(found!=ids.end())return found->second;
        auto id=output.append_vertex(v.position.data(),v.normal.data());auto& added=output.vertex_pool().record(id);added.auxiliary=v.color;added.flags=v.flags;
        if(v.key.first==v.key.second)added.unknown32=source->vertex_pool().record(v.key.first).unknown32;
        ids.emplace(v.key,id);return id;};
      for(unsigned f=0;f<source->triangle_pool().extent();++f){cancel();const auto& face=source->triangle_pool().record(f);if(!live(face.reference_count))continue;
        const auto& v=face.vertices;
        if(distances[v[0]]==0 && distances[v[1]]==0 && distances[v[2]]==0){
          const auto& a=source->vertex_pool().record(v[0]).position;const auto& b=source->vertex_pool().record(v[1]).position;const auto& c=source->vertex_pool().record(v[2]).position;
          double u[3],w[3];for(int k=0;k<3;++k){u[k]=double(b[k])-a[k];w[k]=double(c[k])-a[k];}
          const double alignment=(u[1]*w[2]-u[2]*w[1])*normal[0]+(u[2]*w[0]-u[0]*w[2])*normal[1]+(u[0]*w[1]-u[1]*w[0])*normal[2];
          if((alignment<0?1:-1)!=side)continue;
        }
        std::vector<ClipVertex> polygon;
        for(unsigned k=0;k<3;++k){auto a=v[k],b=v[(k+1)%3];const bool insideA=side*distances[a]>=0,insideB=side*distances[b]>=0;
          if(insideA)polygon.push_back(vertex(a));if(insideA!=insideB)polygon.push_back(intersect(a,b));}
        std::vector<ClipVertex> unique;for(const auto& p:polygon)if(unique.empty() || unique.back().key!=p.key)unique.push_back(p);
        if(unique.size()>1 && unique.front().key==unique.back().key)unique.pop_back();
        if(unique.size()<3)continue;
        std::vector<unsigned> polygonIds;for(const auto& p:unique)polygonIds.push_back(add(p));
        for(unsigned k=1;k+1<polygonIds.size();++k){
          if(++total>o.maximum_triangles)throw std::runtime_error("Plane Cut triangle budget exceeded");
          auto id=output.append_triangle(polygonIds[0],polygonIds[k],polygonIds[k+1]);output.triangle_pool().record(id).unknown_tail=face.unknown_tail;
        }
      }
    }
  }
  if(result.positive->triangle_pool().state().live_count+result.negative->triangle_pool().state().live_count>o.maximum_triangles)
    throw std::runtime_error("Plane Cut triangle budget exceeded");
  for(const auto* mesh:{result.positive.get(),result.negative.get()}){
    cancel();auto checked=inspect_mesh(*mesh);if(!mesh->triangle_pool().state().live_count)continue;
    if(checked.nonfinite_faces || checked.degenerate_faces || checked.duplicate_faces || checked.winding_edges || checked.nonmanifold_edges || checked.nonmanifold_vertices || (o.fill && !checked.volume_reliable))
      throw std::runtime_error("Plane Cut output failed topology validation at native precision");
  }
  return result;
}
}

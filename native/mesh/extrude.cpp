#include "extrude.hpp"
#include "inspection.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <climits>
#include <map>
#include <stdexcept>

namespace meshmixer::recovered {
namespace {
using V=std::array<double,3>;
V add(V a,V b){for(int k=0;k<3;++k)a[k]+=b[k];return a;}
V sub(V a,V b){for(int k=0;k<3;++k)a[k]-=b[k];return a;}
V mul(V a,double s){for(auto& x:a)x*=s;return a;}
double dot(V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
V cross(V a,V b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
V unit(V a){double n=std::sqrt(dot(a,a));if(!std::isfinite(n) || n==0)throw std::invalid_argument("Selected normals do not define an extrusion direction");return mul(a,1/n);}
bool live(int n){return n>0 && n!=INT_MAX;}
V point(const Mesh& m,unsigned id){auto p=m.vertex_pool().record(id).position;return {p[0],p[1],p[2]};}
}
ExtrudeResult extrude_region(const Mesh& source,const FaceSelection& selected,const ExtrudeOptions& o){
  if(selected.empty() || !std::isfinite(o.distance) || o.wall_segments<1 || o.wall_segments>128 || unsigned(o.direction)>4 || unsigned(o.end)>1)throw std::invalid_argument("Invalid extrusion selection or parameters");
  auto check=[&]{if(o.cancelled && o.cancelled())throw std::runtime_error("Extrusion cancelled");};check();
  const auto input=inspect_mesh(source);
  if(input.nonmanifold_edges || input.nonmanifold_vertices || input.winding_edges || input.degenerate_faces || input.nonfinite_faces || input.duplicate_faces || input.isolated_vertices)throw std::invalid_argument("Repair invalid or inconsistently wound source geometry before extrusion");
  struct Edge {unsigned a,b,count=0;};std::map<std::pair<unsigned,unsigned>,Edge> edges;
  std::map<unsigned,V> vertexNormals;V average{},center{};double areaSum=0;std::set<unsigned> capVertices,retained;
  for(auto id:selected){check();if(id>=source.triangle_pool().extent() || !live(source.triangle_pool().record(id).reference_count))throw std::invalid_argument("Selection contains a missing face");
    const auto& f=source.triangle_pool().record(id);auto a=point(source,f.vertices[0]),b=point(source,f.vertices[1]),c=point(source,f.vertices[2]);auto normal=cross(sub(b,a),sub(c,a));const double area=std::sqrt(dot(normal,normal));average=add(average,normal);center=add(center,mul(add(add(a,b),c),area/3));areaSum+=area;
    for(int k=0;k<3;++k){unsigned v=f.vertices[k],next=f.vertices[(k+1)%3];capVertices.insert(v);vertexNormals[v]=add(vertexNormals[v],normal);auto key=std::minmax(v,next);auto& e=edges[{key.first,key.second}];if(e.count++==0){e.a=v;e.b=next;}}
  }
  if(areaSum==0)throw std::invalid_argument("Selected surface has zero area");center=mul(center,1/areaSum);
  std::vector<std::pair<unsigned,unsigned>> boundary;std::map<unsigned,unsigned> incoming,outgoing;
  for(auto entry:edges){const auto& e=entry.second;if(e.count==1){boundary.push_back({e.a,e.b});++outgoing[e.a];++incoming[e.b];retained.insert(e.a);retained.insert(e.b);}else if(e.count!=2)throw std::invalid_argument("Selected region is nonmanifold");}
  for(auto e:outgoing)if(e.second!=1 || incoming[e.first]!=1)throw std::invalid_argument("Selected boundary pinches at a vertex; separate the regions first");
  const bool whole=selected.size()==source.triangle_pool().state().live_count;
  if(whole && input.boundary_count==0 && o.direction!=ExtrudeDirection::Normal)throw std::invalid_argument("Whole-object translation does not form material volume; select a region or use normal extrusion");
  for(unsigned id=0;id<source.triangle_pool().extent();++id){const auto& f=source.triangle_pool().record(id);if(live(f.reference_count) && (whole || !selected.count(id)))retained.insert(f.vertices.begin(),f.vertices.end());}
  const auto count=source.triangle_pool().state().live_count;
  if(count+2ull*o.wall_segments*boundary.size()+(whole?selected.size():0)>o.maximum_triangles)throw std::runtime_error("Extrusion exceeds triangle budget");
  V axis{};if(unsigned(o.direction)>=2)axis[unsigned(o.direction)-2]=1;else if(o.direction==ExtrudeDirection::Constant || o.end==ExtrudeEnd::Flat)axis=unit(average);
  std::map<unsigned,V> offsets;
  for(auto id:capVertices){auto d=o.direction==ExtrudeDirection::Normal?unit(vertexNormals[id]):axis;double length=o.distance;
    if(o.end==ExtrudeEnd::Flat){double denominator=dot(d,axis);if(denominator<=1e-8)throw std::invalid_argument("Selected directions cannot reach one flat end plane");length=(dot(center,axis)+o.distance-dot(point(source,id),axis))/denominator;}
    offsets[id]=mul(d,length);
  }
  ExtrudeResult result;result.mesh=std::make_unique<Mesh>();auto& out=*result.mesh;result.boundary_edges=boundary.size();
  std::map<unsigned,unsigned> old,cap;std::map<std::pair<unsigned,unsigned>,unsigned> layers;std::set<unsigned> wallVertices;
  auto vertex=[&](unsigned sourceId,V p,bool invert){check();float position[3];for(int k=0;k<3;++k){position[k]=float(p[k]);if(!std::isfinite(position[k]))throw std::runtime_error("Extrusion exceeds coordinate range");}
    const auto& before=source.vertex_pool().record(sourceId);float n[3];for(int k=0;k<3;++k)n[k]=invert?-before.normal[k]:before.normal[k];auto id=out.append_vertex(position,n);auto& v=out.vertex_pool().record(id);v.auxiliary=before.auxiliary;v.flags=before.flags;v.unknown32=before.unknown32;return id;};
  for(auto id:retained)old[id]=vertex(id,point(source,id),whole);
  for(auto id:capVertices)cap[id]=vertex(id,add(point(source,id),offsets[id]),false);
  auto face=[&](std::array<unsigned,3> v,const TriangleRecord* original=nullptr){check();auto id=out.append_triangle(v[0],v[1],v[2]);if(original)out.triangle_pool().record(id).unknown_tail=original->unknown_tail;return id;};
  for(unsigned id=0;id<source.triangle_pool().extent();++id){const auto& f=source.triangle_pool().record(id);if(!live(f.reference_count))continue;
    if(whole)face({old.at(f.vertices[0]),old.at(f.vertices[2]),old.at(f.vertices[1])},&f);
    else if(!selected.count(id))face({old.at(f.vertices[0]),old.at(f.vertices[1]),old.at(f.vertices[2])},&f);
  }
  for(auto id:selected){const auto& f=source.triangle_pool().record(id);result.cap_faces.insert(face({cap.at(f.vertices[0]),cap.at(f.vertices[1]),cap.at(f.vertices[2])},&f));}
  auto ring=[&](unsigned id,unsigned level){if(level==0)return old.at(id);if(level==o.wall_segments)return cap.at(id);auto key=std::make_pair(id,level);auto found=layers.find(key);if(found!=layers.end())return found->second;
    auto added=vertex(id,add(point(source,id),mul(offsets[id],double(level)/o.wall_segments)),false);layers[key]=added;wallVertices.insert(added);return added;};
  for(auto e:boundary)for(unsigned level=0;level<o.wall_segments;++level){auto a=ring(e.first,level),b=ring(e.second,level),c=ring(e.second,level+1),d=ring(e.first,level+1);face({a,b,c});face({a,c,d});}
  // Recompute only new wall normals and changed-shape cap normals. Unselected records stay intact.
  const bool changedCap=o.direction==ExtrudeDirection::Normal || o.end==ExtrudeEnd::Flat;std::map<unsigned,V> normals;
  for(unsigned id=0;id<out.triangle_pool().extent();++id){const auto& f=out.triangle_pool().record(id);auto n=cross(sub(point(out,f.vertices[1]),point(out,f.vertices[0])),sub(point(out,f.vertices[2]),point(out,f.vertices[0])));
    for(auto v:f.vertices){const auto& oldNormal=out.vertex_pool().record(v).normal;const bool missing=oldNormal[0]==0 && oldNormal[1]==0 && oldNormal[2]==0;if(wallVertices.count(v) || ((changedCap || missing) && result.cap_faces.count(id)))normals[v]=add(normals[v],n);}
  }
  for(auto entry:normals){auto n=unit(entry.second);for(int k=0;k<3;++k)out.vertex_pool().record(entry.first).normal[k]=float(n[k]);}
  check();const auto output=inspect_mesh(out);
  if(output.degenerate_faces || output.nonfinite_faces || output.nonmanifold_edges || output.nonmanifold_vertices || output.winding_edges || output.duplicate_faces)throw std::runtime_error("Extrusion produced degenerate or invalid surface geometry; revise the direction or offset");
  double extent=0;for(int k=0;k<3;++k)extent=std::max(extent,input.maximum[k]-input.minimum[k]);
  if((input.boundary_count==0 || whole) && (!output.volume_reliable || output.signed_volume<=extent*extent*extent*1e-12))throw std::runtime_error("Extrusion does not enclose positive material volume; revise the selection or direction");
  return result;
}
}

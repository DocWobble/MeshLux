#include "sculpt.hpp"
#include "inspection.hpp"
#include <cmath>
#include <climits>
#include <limits>
#include <queue>
#include <stdexcept>
namespace meshmixer::recovered {
namespace {
using V = std::array<double,3>;
bool live(int n) {return n>0 && n!=INT_MAX;}
V subtract(const std::array<float,3>& a,const std::array<float,3>& b) {
  return {double(a[0])-b[0],double(a[1])-b[1],double(a[2])-b[2]};
}
V cross(V a,V b) {return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
double dot(V a,V b) {return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
}
SculptResult sculpt_stamp(const Mesh& source,const SculptOptions& o) {
  if(!std::isfinite(o.radius) || o.radius<=0 || !std::isfinite(o.strength) || o.strength<0 || o.strength>1)
    throw std::invalid_argument("Invalid sculpt radius or strength");
  if(o.brush!=SculptBrush::Inflate && o.brush!=SculptBrush::Smooth && o.brush!=SculptBrush::Drag)
    throw std::invalid_argument("Unknown sculpt brush");
  for(int k=0;k<3;++k) if(!std::isfinite(o.center[k]) || !std::isfinite(o.drag[k]))
    throw std::invalid_argument("Invalid sculpt point or displacement");
  if(o.seed_face>=source.triangle_pool().extent() || !live(source.triangle_pool().record(o.seed_face).reference_count))
    throw std::invalid_argument("Sculpt seed face is missing");
  for(auto face:o.selection)
    if(face>=source.triangle_pool().extent() || !live(source.triangle_pool().record(face).reference_count))
      throw std::invalid_argument("Sculpt selection contains a missing face");
  if(!o.selection.empty() && !o.selection.count(o.seed_face))
    throw std::invalid_argument("Brush is outside the selected region");
  const auto inspection=inspect_mesh(source);
  if(inspection.nonmanifold_edges || inspection.nonmanifold_vertices || inspection.nonfinite_faces ||
     inspection.degenerate_faces || inspection.winding_edges || inspection.duplicate_faces)
    throw std::invalid_argument("Sculpt requires finite, consistently wound manifold geometry; repair the mesh first");
  const unsigned n=source.vertex_pool().extent();
  std::vector<std::array<float,3>> points(n), next;
  std::vector<std::vector<unsigned>> neighbors(n), incident(n);
  std::vector<bool> locked(n), changed(n), affected(n);
  std::vector<V> normals(n);
  for(unsigned i=0;i<n;++i) points[i]=source.vertex_pool().record(i).position;
  for(unsigned f=0;f<source.triangle_pool().extent();++f) {
    const auto& face=source.triangle_pool().record(f);
    if(!live(face.reference_count)) continue;
    auto normal=cross(subtract(points[face.vertices[1]],points[face.vertices[0]]),subtract(points[face.vertices[2]],points[face.vertices[0]]));
    for(auto v:face.vertices) {
      incident[v].push_back(f);
      if(!o.selection.empty() && !o.selection.count(f)) locked[v]=true;
      for(int k=0;k<3;++k) normals[v][k]+=normal[k];
    }
  }
  for(unsigned e=0;e<source.edge_pool().extent();++e) {
    const auto& edge=source.edge_pool().record(e);
    if(!live(edge.reference_count)) continue;
    auto a=edge.vertices[0], b=edge.vertices[1];
    neighbors[a].push_back(b);neighbors[b].push_back(a);
    if(o.hold_boundary && edge.triangles[1]==UINT_MAX) locked[a]=locked[b]=true;
  }
  // Edge-graph distance confines a stamp to the hit surface. Spatially close
  // disconnected shells never enter the queue.
  std::vector<double> distance(n,std::numeric_limits<double>::infinity());
  using Entry=std::pair<double,unsigned>;
  std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> queue;
  for(auto v:source.triangle_pool().record(o.seed_face).vertices) {
    auto d=subtract(points[v],o.center);distance[v]=std::sqrt(dot(d,d));
    if(distance[v]<o.radius) queue.push({distance[v],v});
  }
  next=points;
  while(!queue.empty()) {
    auto [d,v]=queue.top();queue.pop();
    if(d!=distance[v]) continue;
    const double t=d/o.radius;
    const double weight=(1-t*t)*(1-t*t)*o.strength;
    if(!locked[v] && weight>0) {
      const double length=std::sqrt(dot(normals[v],normals[v]));
      for(int k=0;k<3;++k) {
        double delta=0;
        if(o.brush==SculptBrush::Inflate && length>0)
          delta=normals[v][k]/length*o.radius*.1*(o.invert?-1:1);
        else if(o.brush==SculptBrush::Drag) delta=o.drag[k];
        else if(o.brush==SculptBrush::Smooth && !neighbors[v].empty()) {
          for(auto neighbor:neighbors[v]) delta+=points[neighbor][k];
          delta=delta/neighbors[v].size()-points[v][k];
        }
        next[v][k]=float(points[v][k]+weight*delta);
        if(!std::isfinite(next[v][k])) throw std::runtime_error("Sculpt produced nonfinite geometry");
      }
      changed[v]=next[v]!=points[v];
    }
    for(auto neighbor:neighbors[v]) {
      // Do not traverse outside a face-selection mask.
      if(!o.selection.empty() && locked[neighbor]) continue;
      auto edge=subtract(points[v],points[neighbor]);
      auto candidate=d+std::sqrt(dot(edge,edge));
      if(candidate<o.radius && candidate<distance[neighbor]) {
        distance[neighbor]=candidate;queue.push({candidate,neighbor});
      }
    }
  }
  for(unsigned f=0;f<source.triangle_pool().extent();++f) {
    const auto& face=source.triangle_pool().record(f);
    if(!live(face.reference_count)) continue;
    auto v=face.vertices;
    if(!changed[v[0]] && !changed[v[1]] && !changed[v[2]]) continue;
    auto before=cross(subtract(points[v[1]],points[v[0]]),subtract(points[v[2]],points[v[0]]));
    auto after=cross(subtract(next[v[1]],next[v[0]]),subtract(next[v[2]],next[v[0]]));
    if(dot(before,before)>0 && (dot(before,after)<=0 || dot(after,after)<dot(before,before)*1e-16))
      throw std::runtime_error("Stroke would collapse or invert a face; reduce strength or displacement");
    for(auto vertex:v) affected[vertex]=true;
  }
  SculptResult result;
  result.mesh=copy_mesh(source);
  unsigned output=0, faceOutput=0;
  for(unsigned f=0;f<source.triangle_pool().extent();++f)
    if(live(source.triangle_pool().record(f).reference_count)) {
      if(o.selection.count(f)) result.selection.insert(faceOutput);
      ++faceOutput;
    }
  for(unsigned v=0;v<n;++v) if(live(source.vertex_pool().record(v).reference_count)) {
    auto& vertex=result.mesh->vertex_pool().record(output++);
    vertex.position=next[v];
    if(changed[v]) ++result.moved_vertices;
    if(!affected[v]) continue;
    V normal{};
    for(auto f:incident[v]) {
      auto ids=source.triangle_pool().record(f).vertices;
      auto faceNormal=cross(subtract(next[ids[1]],next[ids[0]]),subtract(next[ids[2]],next[ids[0]]));
      for(int k=0;k<3;++k) normal[k]+=faceNormal[k];
    }
    const double length=std::sqrt(dot(normal,normal));
    if(length>0) for(int k=0;k<3;++k) vertex.normal[k]=float(normal[k]/length);
  }
  return result;
}
}

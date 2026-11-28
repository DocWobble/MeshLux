#include "spatial.hpp"
#include <algorithm>
#include <climits>
#include <cmath>
#include <numeric>
#include <queue>
#include <stdexcept>
namespace meshmixer::recovered {
namespace {
using Point = SpatialPoint;
using Triangle = std::array<Point, 3>;
Point add(Point a, const Point &b) {
  for (unsigned k = 0; k < 3; ++k)
    a[k] += b[k];
  return a;
}
Point sub(Point a, const Point &b) {
  for (unsigned k = 0; k < 3; ++k)
    a[k] -= b[k];
  return a;
}
Point mul(Point a, double s) {
  for (auto &x : a)
    x *= s;
  return a;
}
double dot(const Point &a, const Point &b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
Point cross(const Point &a, const Point &b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
          a[0] * b[1] - a[1] * b[0]};
}
double length2(const Point &p) { return dot(p, p); }
bool live(int n) { return n > 0 && n != INT_MAX; }
void validate(const Point &p) {
  for (auto x : p)
    if (!std::isfinite(x))
      throw std::invalid_argument(
          "Spatial query contains non-finite coordinates");
}
Point closest(const Point &p, const Triangle &t) {
  auto ab = sub(t[1], t[0]), ac = sub(t[2], t[0]), ap = sub(p, t[0]);
  double d1 = dot(ab, ap), d2 = dot(ac, ap);
  if (d1 <= 0 && d2 <= 0)
    return t[0];
  auto bp = sub(p, t[1]);
  double d3 = dot(ab, bp), d4 = dot(ac, bp);
  if (d3 >= 0 && d4 <= d3)
    return t[1];
  double vc = d1 * d4 - d3 * d2;
  if (vc <= 0 && d1 >= 0 && d3 <= 0)
    return add(t[0], mul(ab, d1 / (d1 - d3)));
  auto cp = sub(p, t[2]);
  double d5 = dot(ab, cp), d6 = dot(ac, cp);
  if (d6 >= 0 && d5 <= d6)
    return t[2];
  double vb = d5 * d2 - d1 * d6;
  if (vb <= 0 && d2 >= 0 && d6 <= 0)
    return add(t[0], mul(ac, d2 / (d2 - d6)));
  double va = d3 * d6 - d5 * d4;
  if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0)
    return add(t[1], mul(sub(t[2], t[1]), (d4 - d3) / ((d4 - d3) + (d5 - d6))));
  double denominator = 1 / (va + vb + vc);
  return add(t[0], add(mul(ab, vb * denominator), mul(ac, vc * denominator)));
}
bool overlap(const Triangle &a, const Triangle &b, double tolerance) {
  std::array<Point, 3> u, v;
  Triangle relativeA, relativeB;
  for (unsigned i = 0; i < 3; ++i) {
    u[i] = sub(a[(i + 1) % 3], a[i]);
    v[i] = sub(b[(i + 1) % 3], b[i]);
    relativeA[i] = sub(a[i], a[0]);
    relativeB[i] = sub(b[i], a[0]);
  }
  auto na = cross(u[0], u[1]), nb = cross(v[0], v[1]);
  auto separates = [&](const Point &axis) {
    double squared = length2(axis);
    if (squared == 0)
      return false;
    double amin = INFINITY, amax = -INFINITY, bmin = INFINITY, bmax = -INFINITY;
    for (unsigned i = 0; i < 3; ++i) {
      auto x = dot(relativeA[i], axis), y = dot(relativeB[i], axis);
      amin = std::min(amin, x);
      amax = std::max(amax, x);
      bmin = std::min(bmin, y);
      bmax = std::max(bmax, y);
    }
    double margin = tolerance * std::sqrt(squared);
    return amin > bmax + margin || bmin > amax + margin;
  };
  if (separates(na) || separates(nb))
    return false;
  for (auto x : u)
    for (auto y : v)
      if (separates(cross(x, y)))
        return false;
  for (auto x : u)
    if (separates(cross(na, x)))
      return false;
  for (auto x : v)
    if (separates(cross(nb, x)))
      return false;
  return true;
}
bool coplanar(const Triangle &a, const Triangle &b, double tolerance) {
  auto n = cross(sub(a[1], a[0]), sub(a[2], a[0])),
       m = cross(sub(b[1], b[0]), sub(b[2], b[0]));
  if (length2(cross(n, m)) > 1e-16 * length2(n) * length2(m))
    return false;
  return std::abs(dot(n, sub(b[0], a[0]))) <= tolerance * std::sqrt(length2(n));
}
void intersection_segment(const Triangle &a, const Triangle &b,
                          double tolerance, SurfaceIntersections &result, bool strict = false) {
  auto na = cross(sub(a[1], a[0]), sub(a[2], a[0])),
       nb = cross(sub(b[1], b[0]), sub(b[2], b[0]));
  if (length2(cross(na, nb)) <= (strict ? 0 : 1e-16 * length2(na) * length2(nb)))
    return;
  na = mul(na, 1 / std::sqrt(length2(na)));
  nb = mul(nb, 1 / std::sqrt(length2(nb)));
  std::vector<Point> points;
  auto inside = [&](const Point &p, const Triangle &t, const Point &normal) {
    for (unsigned i = 0; i < 3; ++i) {
      auto edge = sub(t[(i + 1) % 3], t[i]);
      if (dot(cross(edge, sub(p, t[i])), normal) <
          -tolerance * std::sqrt(length2(edge)))
        return false;
    }
    return true;
  };
  auto cut = [&](const Triangle &t, const Triangle &other,
                 const Point &normal) {
    for (unsigned i = 0; i < 3; ++i) {
      auto p = t[i], q = t[(i + 1) % 3];
      double x = dot(sub(p, other[0]), normal),
             y = dot(sub(q, other[0]), normal);
      if (std::abs(x) <= tolerance && inside(p, other, normal))
        points.push_back(p);
      if ((x < 0 && y > 0) || (x > 0 && y < 0)) {
        auto point = add(p, mul(sub(q, p), x / (x - y)));
        if (inside(point, other, normal))
          points.push_back(point);
      }
    }
  };
  cut(a, b, nb);
  cut(b, a, na);
  double longest = 0;
  std::pair<Point, Point> segment;
  for (const auto &p : points)
    for (const auto &q : points) {
      auto distance = length2(sub(p, q));
      if (distance > longest) {
        longest = distance;
        segment = {p, q};
      }
    }
  if (longest > 0)
    result.segments.push_back(segment);
}
// Positive-area intersection of coplanar triangles by convex clipping in their
// dominant projection. Coordinates are relative to a[0] to avoid origin drift.
bool coplanar_area(const Triangle& a,const Triangle& b) {
  auto n=cross(sub(a[1],a[0]),sub(a[2],a[0]));unsigned drop=0;
  for(unsigned k=1;k<3;++k)if(std::abs(n[k])>std::abs(n[drop]))drop=k;
  using P=std::array<double,2>;
  auto project=[&](const Point& p){auto q=sub(p,a[0]);return P{q[(drop+1)%3],q[(drop+2)%3]};};
  auto side=[](P x,P y,P p){return (y[0]-x[0])*(p[1]-x[1])-(y[1]-x[1])*(p[0]-x[0]);};
  std::vector<P> polygon;for(auto p:a)polygon.push_back(project(p));
  std::array<P,3> clip;for(unsigned k=0;k<3;++k)clip[k]=project(b[k]);
  const double sign=side(clip[0],clip[1],clip[2])>0?1:-1;
  double scale2=0;for(auto p:a)for(auto q:b)scale2=std::max(scale2,length2(sub(p,q)));
  for(unsigned k=0;k<3 && !polygon.empty();++k){
    std::vector<P> next;auto x=clip[k],y=clip[(k+1)%3];
    for(unsigned j=0;j<polygon.size();++j){auto p=polygon[j],q=polygon[(j+1)%polygon.size()];double u=sign*side(x,y,p),v=sign*side(x,y,q);
      if(u>=0)next.push_back(p);
      if((u<0 && v>0)||(u>0 && v<0)){double t=u/(u-v);next.push_back({p[0]+t*(q[0]-p[0]),p[1]+t*(q[1]-p[1])});}
    }polygon=std::move(next);
  }
  double area2=0;for(unsigned j=0;j<polygon.size();++j){auto p=polygon[j],q=polygon[(j+1)%polygon.size()];area2+=p[0]*q[1]-p[1]*q[0];}
  return std::abs(area2)>64*std::numeric_limits<double>::epsilon()*scale2;
}
std::optional<SelfIntersectionKind> improper_contact(const Triangle& a,const Triangle& b) {
  if(!overlap(a,b,0))return {};
  std::vector<Point> shared;
  for(auto p:a)for(auto q:b)if(p==q)shared.push_back(p);
  if(shared.size()==3)return SelfIntersectionKind::CoplanarOverlap;
  auto na=cross(sub(a[1],a[0]),sub(a[2],a[0])),nb=cross(sub(b[1],b[0]),sub(b[2],b[0]));
  // Require actual coplanarity rather than the angular near-coplanarity shortcut
  // used by the two-surface intersection query.
  bool planar=true;for(auto p:b)if(dot(na,sub(p,a[0]))!=0)planar=false;
  for(auto p:a)if(dot(nb,sub(p,b[0]))!=0)planar=false;
  if(planar){
    if(coplanar_area(a,b))return SelfIntersectionKind::CoplanarOverlap;
    if(shared.empty())return SelfIntersectionKind::Contact;
    return {};
  }
  if(shared.size()>=2)return {};
  // Put an exact common vertex at both plane origins. Otherwise cancellation in
  // dot(n, shared-other[0]) can move that known-zero point off its plane and
  // invent a short crossing along an incident edge.
  Triangle localA=a,localB=b;
  if(shared.size()==1){
    for(auto* triangle:{&localA,&localB}){
      auto found=std::find(triangle->begin(),triangle->end(),shared[0]);
      std::rotate(triangle->begin(),found,triangle->end());
    }
  }
  SurfaceIntersections contact;intersection_segment(localA,localB,0,contact,true);
  if(shared.empty())return contact.segments.empty()?SelfIntersectionKind::Contact:SelfIntersectionKind::Crossing;
  double scale2=0;for(auto p:a)for(auto q:b)scale2=std::max(scale2,length2(sub(p,q)));
  const double epsilon2=std::pow(64*std::numeric_limits<double>::epsilon(),2)*scale2;
  for(auto segment:contact.segments)if(length2(sub(segment.first,shared[0]))>epsilon2 || length2(sub(segment.second,shared[0]))>epsilon2)return SelfIntersectionKind::Crossing;
  return {};
}
FaceSelection all_faces(const Mesh &mesh) {
  FaceSelection result;
  for (unsigned i = 0; i < mesh.triangle_pool().extent(); ++i)
    if (live(mesh.triangle_pool().record(i).reference_count))
      result.insert(i);
  return result;
}
} // namespace
struct MeshSpatial::Impl {
  struct Node {
    Point low, high;
    unsigned begin, end, left = UINT_MAX, right = UINT_MAX;
    Point oriented_area{};
  };
  std::vector<Triangle> triangles;
  std::vector<unsigned> ids, order;
  std::vector<Node> nodes;
  explicit Impl(const Mesh &mesh, const FaceSelection &region) {
    for (auto id : region) {
      if (id >= mesh.triangle_pool().extent() ||
          !live(mesh.triangle_pool().record(id).reference_count))
        throw std::invalid_argument("Spatial index references a missing face");
      Triangle t;
      for (unsigned k = 0; k < 3; ++k) {
        const auto &p = mesh.vertex_pool()
                            .record(mesh.triangle_pool().record(id).vertices[k])
                            .position;
        t[k] = {p[0], p[1], p[2]};
        validate(t[k]);
      }
      if (length2(cross(sub(t[1], t[0]), sub(t[2], t[0]))) == 0)
        throw std::invalid_argument(
            "Spatial index contains a zero-area triangle");
      triangles.push_back(t);
      ids.push_back(id);
    }
    initialize();
  }
  Impl(std::vector<Triangle> data,std::vector<unsigned> face_ids)
      :triangles(std::move(data)),ids(std::move(face_ids)) {
    if(triangles.size()!=ids.size() || std::set<unsigned>(ids.begin(),ids.end()).size()!=ids.size())
      throw std::invalid_argument("Spatial triangles require unique corresponding face IDs");
    for(const auto& t:triangles){for(const auto& p:t)validate(p);
      if(length2(cross(sub(t[1],t[0]),sub(t[2],t[0])))==0)
        throw std::invalid_argument("Spatial index contains a zero-area triangle");}
    initialize();
  }
  void initialize() {
    order.resize(triangles.size());
    std::iota(order.begin(), order.end(), 0u);
    if (!order.empty())
      build(0, order.size());
  }
  unsigned build(unsigned begin, unsigned end) {
    Point low{INFINITY, INFINITY, INFINITY},
        high{-INFINITY, -INFINITY, -INFINITY};
    for (unsigned i = begin; i < end; ++i)
      for (const auto &p : triangles[order[i]])
        for (unsigned k = 0; k < 3; ++k) {
          low[k] = std::min(low[k], p[k]);
          high[k] = std::max(high[k], p[k]);
        }
    unsigned index = nodes.size();
    nodes.push_back({low, high, begin, end});
    for (unsigned i = begin; i < end; ++i) {
      const auto &t = triangles[order[i]];
      nodes[index].oriented_area =
          add(nodes[index].oriented_area,
              mul(cross(sub(t[1], t[0]), sub(t[2], t[0])), .5));
    }
    if (end - begin > 8) {
      unsigned axis = 0;
      for (unsigned k = 1; k < 3; ++k)
        if (high[k] - low[k] > high[axis] - low[axis])
          axis = k;
      unsigned middle = begin + (end - begin) / 2;
      std::nth_element(order.begin() + begin, order.begin() + middle,
                       order.begin() + end, [&](unsigned a, unsigned b) {
                         return triangles[a][0][axis] + triangles[a][1][axis] +
                                    triangles[a][2][axis] <
                                triangles[b][0][axis] + triangles[b][1][axis] +
                                    triangles[b][2][axis];
                       });
      auto left = build(begin, middle), right = build(middle, end);
      nodes[index].left = left;
      nodes[index].right = right;
    }
    return index;
  }
  double distance(unsigned index, const Point &p) const {
    double sum = 0;
    for (unsigned k = 0; k < 3; ++k) {
      double delta = std::max(
          {nodes[index].low[k] - p[k], 0., p[k] - nodes[index].high[k]});
      sum += delta * delta;
    }
    return sum;
  }
  bool ray_box(unsigned index, const Point &origin, const Point &direction,
               double maximum) const {
    double low = 0, high = maximum;
    for (unsigned k = 0; k < 3; ++k) {
      if (direction[k] == 0) {
        if (origin[k] < nodes[index].low[k] || origin[k] > nodes[index].high[k])
          return false;
        continue;
      }
      double a = (nodes[index].low[k] - origin[k]) / direction[k],
             b = (nodes[index].high[k] - origin[k]) / direction[k];
      if (a > b)
        std::swap(a, b);
      low = std::max(low, a);
      high = std::min(high, b);
      if (low > high)
        return false;
    }
    return true;
  }
  bool ray_inside(const Point &origin, const Point &direction) const {
    double nearest = INFINITY;
    bool inside = false;
    std::vector<unsigned> stack{0};
    while (!stack.empty()) {
      auto index = stack.back();
      stack.pop_back();
      if (!ray_box(index, origin, direction, nearest))
        continue;
      const auto &node = nodes[index];
      if (node.left != UINT_MAX) {
        stack.push_back(node.left);
        stack.push_back(node.right);
        continue;
      }
      for (unsigned i = node.begin; i < node.end; ++i) {
        const auto &t = triangles[order[i]];
        auto e1 = sub(t[1], t[0]), e2 = sub(t[2], t[0]);
        auto h = cross(direction, e2);
        double det = dot(e1, h);
        if (std::abs(det) <= 1e-14 * std::sqrt(length2(e1) * length2(e2)))
          continue;
        auto s = sub(origin, t[0]);
        double u = dot(s, h) / det;
        if (u < 0 || u > 1)
          continue;
        auto q = cross(s, e1);
        double v = dot(direction, q) / det;
        if (v < 0 || u + v > 1)
          continue;
        double distance = dot(e2, q) / det;
        if (distance > 0 && distance < nearest) {
          nearest = distance;
          inside = dot(cross(e1, e2), direction) > 0;
        }
      }
    }
    return inside;
  }
};
MeshSpatial::MeshSpatial(const Mesh &mesh)
    : MeshSpatial(mesh, all_faces(mesh)) {}
MeshSpatial::MeshSpatial(const Mesh &mesh, const FaceSelection &region)
    : impl(std::make_unique<Impl>(mesh, region)) {}
MeshSpatial::MeshSpatial(std::vector<Triangle> data,std::vector<unsigned> ids)
    :impl(std::make_unique<Impl>(std::move(data),std::move(ids))) {}
MeshSpatial::~MeshSpatial() = default;
MeshSpatial::MeshSpatial(MeshSpatial &&) noexcept = default;
MeshSpatial &MeshSpatial::operator=(MeshSpatial &&) noexcept = default;
std::optional<SpatialRayHit> MeshSpatial::ray_first(const Point& origin,const Point& direction,
    unsigned ignored_face,const std::function<bool()>& cancelled) const {
  validate(origin);validate(direction);
  const double length=std::sqrt(length2(direction));
  if(!(length>0) || !std::isfinite(length))throw std::invalid_argument("Ray direction is zero or nonfinite");
  const auto d=mul(direction,1/length);
  std::optional<SpatialRayHit> result;
  if(impl->nodes.empty())return result;
  double nearest=INFINITY;std::vector<unsigned> stack{0};
  while(!stack.empty()){
    if(cancelled && cancelled())throw std::runtime_error("Spatial ray cancelled");
    auto index=stack.back();stack.pop_back();
    if(!impl->ray_box(index,origin,d,nearest))continue;
    const auto& node=impl->nodes[index];
    if(node.left!=UINT_MAX){stack.push_back(node.left);stack.push_back(node.right);continue;}
    for(unsigned i=node.begin;i<node.end;++i){
      const unsigned triangle=impl->order[i];if(impl->ids[triangle]==ignored_face)continue;
      const auto& t=impl->triangles[triangle];
      auto a=sub(t[1],t[0]),b=sub(t[2],t[0]),h=cross(d,b);
      const double det=dot(a,h);
      if(std::abs(det)<=1e-14*std::sqrt(length2(a)*length2(b)))continue;
      auto s=sub(origin,t[0]);const double u=dot(s,h)/det;
      if(u<0 || u>1)continue;
      auto q=cross(s,a);const double v=dot(d,q)/det;
      if(v<0 || u+v>1)continue;
      const double distance=dot(b,q)/det;
      if(distance<0 || distance>=nearest)continue;
      auto normal=cross(a,b);normal=mul(normal,1/std::sqrt(length2(normal)));
      nearest=distance;result=SpatialRayHit{add(origin,mul(d,distance)),normal,impl->ids[triangle],distance};
    }
  }
  return result;
}
NearestSurface MeshSpatial::nearest(const Point &p) const {
  validate(p);
  NearestSurface result;
  result.point = p;
  if (impl->nodes.empty())
    return result;
  using Queue = std::pair<double, unsigned>;
  std::priority_queue<Queue, std::vector<Queue>, std::greater<Queue>> queue;
  queue.push({impl->distance(0, p), 0});
  while (!queue.empty()) {
    auto [lower, index] = queue.top();
    queue.pop();
    if (lower > result.squared_distance)
      continue;
    const auto &node = impl->nodes[index];
    if (node.left != UINT_MAX) {
      for (auto child : {node.left, node.right}) {
        double bound = impl->distance(child, p);
        if (bound <= result.squared_distance)
          queue.push({bound, child});
      }
      continue;
    }
    for (unsigned i = node.begin; i < node.end; ++i) {
      auto triangle = impl->order[i];
      auto point = closest(p, impl->triangles[triangle]);
      double distance = length2(sub(p, point));
      if (distance < result.squared_distance) {
        result = {point, distance, impl->ids[triangle]};
        auto &t = impl->triangles[triangle];
        result.normal = cross(sub(t[1], t[0]), sub(t[2], t[0]));
        result.normal =
            mul(result.normal, 1 / std::sqrt(length2(result.normal)));
      }
    }
  }
  return result;
}
SurfaceSide MeshSpatial::side(const Point &p, double tolerance) const {
  if (!std::isfinite(tolerance) || tolerance < 0)
    throw std::invalid_argument("Invalid surface tolerance");
  auto closest = nearest(p);
  if (closest.triangle == UINT_MAX)
    return SurfaceSide::Outside;
  if (closest.squared_distance <= tolerance * tolerance)
    return SurfaceSide::OnSurface;
  unsigned inside = 0;
  constexpr unsigned count = 19;
  for (unsigned i = 0; i < count; ++i) {
    double z = 1 - 2 * (i + .5) / count, angle = i * 2.399963229728653;
    double radius = std::sqrt(1 - z * z);
    if (impl->ray_inside(
            p, {radius * std::cos(angle), radius * std::sin(angle), z}))
      ++inside;
  }
  return inside > count / 2 ? SurfaceSide::Inside : SurfaceSide::Outside;
}
double MeshSpatial::winding_number(const Point &p, double opening) const {
  validate(p);
  if (!std::isfinite(opening) || opening < 0 || opening > .5)
    throw std::invalid_argument("Invalid winding approximation opening");
  if (impl->nodes.empty())
    return 0;
  std::vector<unsigned> stack{0};
  double angle = 0;
  while (!stack.empty()) {
    auto index = stack.back();
    stack.pop_back();
    const auto &node = impl->nodes[index];
    auto center = mul(add(node.low, node.high), .5);
    auto r = sub(center, p);
    double distance2 = length2(r),
           radius2 = .25 * length2(sub(node.high, node.low));
    if (opening > 0 && radius2 < opening * opening * distance2) {
      angle += dot(node.oriented_area, r) / (distance2 * std::sqrt(distance2));
    } else if (node.left != UINT_MAX) {
      stack.push_back(node.left);
      stack.push_back(node.right);
    } else {
      for (unsigned i = node.begin; i < node.end; ++i) {
        const auto &t = impl->triangles[impl->order[i]];
        auto a = sub(t[0], p), b = sub(t[1], p), c = sub(t[2], p);
        double x = std::sqrt(length2(a)), y = std::sqrt(length2(b)),
               z = std::sqrt(length2(c));
        angle += 2 * std::atan2(dot(a, cross(b, c)), x * y * z + dot(a, b) * z +
                                                         dot(b, c) * x +
                                                         dot(c, a) * y);
      }
    }
  }
  return angle / (4 * 3.14159265358979323846);
}
SelfIntersectionReport MeshSpatial::self_intersections(const SelfIntersectionOptions& options) const {
  if(!options.maximum_pairs || !options.maximum_triangle_tests)throw std::invalid_argument("Intersection limits must be positive");
  SelfIntersectionReport result;
  auto cancel=[&]{if(options.cancelled && options.cancelled())throw std::runtime_error("Self-intersection analysis cancelled");};
  cancel();if(impl->nodes.empty())return result;
  // Traverse unordered BVH node pairs once. A same-node pair splits into LL,
  // LR and RR; distinct pairs split only one side, avoiding symmetric repeats.
  std::vector<std::pair<unsigned,unsigned>> stack{{0,0}};
  while(!stack.empty()){
    cancel();auto [a,b]=stack.back();stack.pop_back();const auto& first=impl->nodes[a];const auto& second=impl->nodes[b];
    bool disjoint=false;for(unsigned k=0;k<3;++k)if(first.low[k]>second.high[k] || second.low[k]>first.high[k])disjoint=true;
    if(disjoint)continue;
    if(first.left==UINT_MAX && second.left==UINT_MAX){
      for(unsigned i=first.begin;i<first.end;++i)for(unsigned j=second.begin;j<second.end;++j){
        if(a==b && j<=i)continue;cancel();
        if(result.triangle_tests>=options.maximum_triangle_tests){result.complete=false;return result;}
        ++result.triangle_tests;auto x=impl->order[i],y=impl->order[j];
        auto kind=improper_contact(impl->triangles[x],impl->triangles[y]);
        if(kind){if(result.pairs.size()>=options.maximum_pairs){result.complete=false;return result;}
          auto u=impl->ids[x],v=impl->ids[y];if(u>v)std::swap(u,v);
          result.pairs.push_back({u,v,*kind});result.faces.insert(u);result.faces.insert(v);}
      }
    }else if(a==b){stack.push_back({first.left,first.left});stack.push_back({first.left,first.right});stack.push_back({first.right,first.right});}
    else if(first.left!=UINT_MAX && (second.left==UINT_MAX || first.end-first.begin>=second.end-second.begin)){stack.push_back({first.left,b});stack.push_back({first.right,b});}
    else{stack.push_back({a,second.left});stack.push_back({a,second.right});}
  }
  std::sort(result.pairs.begin(),result.pairs.end(),[](const auto& a,const auto& b){return std::tie(a.first,a.second)<std::tie(b.first,b.second);});
  return result;
}
SurfaceIntersections
MeshSpatial::intersections(const MeshSpatial &other, double tolerance,
                           const std::function<bool()> &cancelled) const {
  if (!std::isfinite(tolerance) || tolerance < 0)
    throw std::invalid_argument("Invalid intersection tolerance");
  SurfaceIntersections result;
  if (impl->nodes.empty() || other.impl->nodes.empty())
    return result;
  std::vector<std::pair<unsigned, unsigned>> stack{{0, 0}};
  while (!stack.empty()) {
    if (cancelled && cancelled())
      throw std::runtime_error("Intersection query cancelled");
    auto [a, b] = stack.back();
    stack.pop_back();
    const auto &first = impl->nodes[a];
    const auto &second = other.impl->nodes[b];
    bool disjoint = false;
    for (unsigned k = 0; k < 3; ++k)
      if (first.low[k] > second.high[k] + tolerance ||
          second.low[k] > first.high[k] + tolerance)
        disjoint = true;
    if (disjoint)
      continue;
    if (first.left == UINT_MAX && second.left == UINT_MAX) {
      for (unsigned i = first.begin; i < first.end; ++i)
        for (unsigned j = second.begin; j < second.end; ++j) {
          ++result.triangle_tests;
          unsigned x = impl->order[i], y = other.impl->order[j];
          if (overlap(impl->triangles[x], other.impl->triangles[y],
                      tolerance)) {
            result.first.insert(impl->ids[x]);
            result.second.insert(other.impl->ids[y]);
            intersection_segment(impl->triangles[x], other.impl->triangles[y],
                                 tolerance, result);
            if (coplanar(impl->triangles[x], other.impl->triangles[y],
                         tolerance))
              result.has_coplanar = true;
          }
        }
    } else if (first.left != UINT_MAX &&
               (second.left == UINT_MAX ||
                first.end - first.begin >= second.end - second.begin)) {
      stack.push_back({first.left, b});
      stack.push_back({first.right, b});
    } else {
      stack.push_back({a, second.left});
      stack.push_back({a, second.right});
    }
  }
  return result;
}
} // namespace meshmixer::recovered

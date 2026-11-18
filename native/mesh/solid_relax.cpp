#include "solid_relax.hpp"
#include <cmath>
#include <stdexcept>
namespace meshmixer::recovered {
void solid_uniform_relax(Mesh &mesh, unsigned iterations, float strength,
                         const std::function<bool()> &cancelled) {
  if (!std::isfinite(strength))
    throw std::invalid_argument("Nonfinite smoothing strength");
  std::vector<std::vector<unsigned>> neighbors(mesh.vertex_pool().extent());
  std::vector<bool> locked(neighbors.size());
  auto view = mesh.view();
  for (unsigned id = 0; id < neighbors.size(); ++id) {
    if (!vertex_slot_is_live(view, id)) {
      locked[id] = true;
      continue;
    }
    const auto *a = mesh.vertex_pool().record(id).adjacency;
    auto add = [&](unsigned edge) {
      const auto &e = mesh.edge_pool().record(edge);
      neighbors[id].push_back(e.vertices[0] == id ? e.vertices[1]
                                                  : e.vertices[0]);
      if (e.triangles[1] == ~0u)
        locked[id] = true;
    };
    for (unsigned i = 0; i < std::min(a->edge_count, 7u); ++i)
      add(a->edges[i]);
    for (auto *node = a->edge_overflow; node; node = node->next)
      add(node->id);
  }
  std::vector<std::array<float, 3>> next(neighbors.size());
  for (unsigned pass = 0; pass < iterations; ++pass) {
    for (unsigned id = 0; id < neighbors.size(); ++id) {
      if (cancelled && cancelled())
        throw std::runtime_error("Make Solid cancelled");
      const auto &p = mesh.vertex_pool().record(id).position;
      next[id] = p;
      if (locked[id] || neighbors[id].empty())
        continue;
      float count = 0;
      for (unsigned n : neighbors[id]) {
        (void)n;
        count += 1.f;
      }
      float weight = 1.f / count;
      std::array<float, 3> delta{};
      for (unsigned n : neighbors[id])
        for (unsigned a = 0; a < 3; ++a)
          delta[a] = delta[a] +
                     weight * (mesh.vertex_pool().record(n).position[a] - p[a]);
      for (unsigned a = 0; a < 3; ++a)
        next[id][a] = delta[a] * strength + p[a];
    }
    for (unsigned id = 0; id < neighbors.size(); ++id)
      if (!locked[id])
        mesh.vertex_pool().record(id).position = next[id];
  }
}
} // namespace meshmixer::recovered

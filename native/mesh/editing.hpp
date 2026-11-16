#pragma once
#include "mesh.hpp"
#include <set>

namespace meshmixer::recovered {
using FaceSelection = std::set<std::uint32_t>;
std::unique_ptr<Mesh> copy_mesh(const Mesh &source,
                                const FaceSelection &omitted = {});
std::unique_ptr<Mesh> combine_meshes(const std::vector<const Mesh *> &meshes);
std::vector<FaceSelection> face_components(const Mesh &,
                                           const FaceSelection &excluded = {});
std::vector<std::unique_ptr<Mesh>>
partition_faces(const Mesh &, const std::vector<FaceSelection> &);
FaceSelection grow_selection(const Mesh &, const FaceSelection &);
FaceSelection shrink_selection(const Mesh &, const FaceSelection &);
FaceSelection connected_selection(const Mesh &, std::uint32_t seed);
std::unique_ptr<Mesh> smooth_region(const Mesh &, const FaceSelection &,
                                    float strength, unsigned iterations,
                                    bool fix_boundaries);
std::unique_ptr<Mesh> weld_exact(const Mesh &);
} // namespace meshmixer::recovered

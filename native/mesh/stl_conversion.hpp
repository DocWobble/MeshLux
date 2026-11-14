#pragma once
#include "mesh.hpp"
namespace meshmixer::recovered {
struct StlSoupFace {
    std::array<std::uint32_t,3> vertices;
    std::array<float,4> color={1,1,1,1};
};
static_assert(sizeof(StlSoupFace)==28);
struct StlSoup {
    std::vector<std::array<double,3>> positions;
    std::vector<StlSoupFace> faces;
    bool has_colors=false;
};
enum class StlVertexMerge { None, Exact };
// Mesh-generation stage 0x14059a550. This excludes the separate cleanup pass
// 0x140597cf0 used after welded file import.
std::unique_ptr<Mesh> convert_stl_soup(const StlSoup&,StlVertexMerge);
}

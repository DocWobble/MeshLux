#include "stl_conversion.hpp"
#include <cmath>
#include <limits>
namespace meshmixer::recovered {
namespace {
using Cell=std::array<std::int32_t,3>;
std::int32_t cell_coordinate(double value) {
    value=std::floor(value);
    // Match CVTTSD2SI's indefinite integer for zero-size/invalid grid divisions.
    if(!std::isfinite(value) || value<std::numeric_limits<std::int32_t>::min() || value>std::numeric_limits<std::int32_t>::max())
        return std::numeric_limits<std::int32_t>::min();
    return static_cast<std::int32_t>(value);
}
}
std::unique_ptr<Mesh> convert_stl_soup(const StlSoup& soup,StlVertexMerge merge) {
    auto mesh=std::make_unique<Mesh>();
    std::vector<std::uint32_t> ids(soup.positions.size(),0xffffffffu);
    std::map<Cell,std::vector<std::uint32_t>> cells;
    std::array<double,3> minimum{},maximum{};double size=0;
    if(!soup.positions.empty()) {
        minimum=maximum=soup.positions.front();
        for(const auto& position:soup.positions)for(unsigned axis=0;axis<3;++axis) {
            if(position[axis]<minimum[axis])minimum[axis]=position[axis];
            if(maximum[axis]<position[axis])maximum[axis]=position[axis];
        }
        for(unsigned axis=0;axis<3;++axis)if(size<maximum[axis]-minimum[axis])size=maximum[axis]-minimum[axis];
        size*=0.0078125; // recovered maximum bounding-box dimension / 128
    }
    auto cell=[&](const std::array<double,3>& position) {
        Cell key;for(unsigned axis=0;axis<3;++axis)key[axis]=cell_coordinate((position[axis]-minimum[axis])/size);return key;
    };
    if(merge==StlVertexMerge::Exact)
        for(std::uint32_t i=0;i<soup.positions.size();++i)cells[cell(soup.positions[i])].push_back(i);
    for(std::uint32_t i=0;i<soup.positions.size();++i) {
        if(ids[i]!=0xffffffffu)continue;
        const auto& position=soup.positions[i];float p[]={static_cast<float>(position[0]),static_cast<float>(position[1]),static_cast<float>(position[2])};
        auto id=mesh->append_vertex(p);ids[i]=id;
        if(merge==StlVertexMerge::Exact) {
            if(soup.has_colors)mesh->vertex_pool().record(id).auxiliary.fill(0.0f);
            for(auto candidate:cells[cell(position)])if(candidate!=i) {
                const auto& other=soup.positions[candidate];
                double x=other[0]-position[0],y=other[1]-position[1],z=other[2]-position[2];
                if(x*x+y*y+z*z<=0.0)ids[candidate]=id;
            }
        }
    }
    for(const auto& face:soup.faces) {
        for(auto id:face.vertices)if(id>=ids.size())throw std::invalid_argument("STL face index is out of range");
        auto a=ids[face.vertices[0]],b=ids[face.vertices[1]],c=ids[face.vertices[2]];
        if(a==b||a==c||b==c)continue;
        mesh->append_triangle(a,b,c);
        if(soup.has_colors)for(auto id:{a,b,c}) {
            auto& color=mesh->vertex_pool().record(id).auxiliary;
            for(unsigned axis=0;axis<3;++axis)color[axis]+=face.color[axis];
            color[3]+=1.0f;
        }
    }
    if(soup.has_colors)for(std::uint32_t id=0;id<mesh->vertex_pool().extent();++id) {
        auto& color=mesh->vertex_pool().record(id).auxiliary;
        for(unsigned axis=0;axis<3;++axis)color[axis]/=color[3];
        color[3]=1.0f;
    }
    return mesh;
}
}

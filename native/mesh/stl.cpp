#include "stl.hpp"
#include "stl_conversion.hpp"
#include <cmath>
#include <limits>
#include <iterator>
namespace meshmixer::recovered {
std::array<float,3> facet_normal(const float* a,const float* b,const float* c) {
    const double x=static_cast<double>(b[0])-a[0],y=static_cast<double>(b[1])-a[1],z=static_cast<double>(b[2])-a[2];
    const double u=static_cast<double>(c[0])-a[0],v=static_cast<double>(c[1])-a[1],w=static_cast<double>(c[2])-a[2];
    const double inverse_ab=1.0/std::sqrt(y*y+x*x+z*z);
    const double inverse_ac=1.0/std::sqrt(v*v+u*u+w*w);
    const double nx=w*inverse_ac*y*inverse_ab-v*inverse_ac*z*inverse_ab;
    const double ny=u*inverse_ac*z*inverse_ab-w*inverse_ac*x*inverse_ab;
    const double nz=v*inverse_ac*x*inverse_ab-u*inverse_ac*y*inverse_ab;
    const double length=std::sqrt(ny*ny+nx*nx+nz*nz);
    if(!std::isfinite(length) || length<static_cast<double>(std::numeric_limits<float>::epsilon()))return {0,0,0};
    const double inverse=1.0/length;
    return {static_cast<float>(inverse*nx),static_cast<float>(inverse*ny),static_cast<float>(inverse*nz)};
}
namespace {
void u32(std::ostream& out,std::uint32_t value){for(unsigned i=0;i<4;++i)out.put(static_cast<char>(value>>(8*i)));}
void f32(std::ostream& out,float value){std::uint32_t bits;std::memcpy(&bits,&value,4);u32(out,bits);}
}
void write_binary_stl(std::ostream& out,const std::vector<const Mesh*>& objects) {
    static constexpr char header[]="MESHMIXER-STL-BINARY-FORMAT----------------------------------------------------";
    static_assert(sizeof(header)==80);out.write(header,80);
    for(auto* mesh:objects) {
        u32(out,static_cast<std::uint32_t>(mesh->triangle_pool().state().live_count));
        auto view=mesh->view();
        for(std::uint32_t id=0;id<triangle_storage_extent(view);++id) {
            if(!triangle_slot_is_live(view,id))continue;
            auto& triangle=mesh->triangle_pool().record(id);
            const auto& a=mesh->vertex_pool().record(triangle.vertices[0]);
            const auto& b=mesh->vertex_pool().record(triangle.vertices[1]);
            const auto& c=mesh->vertex_pool().record(triangle.vertices[2]);
            auto normal=facet_normal(a.position.data(),b.position.data(),c.position.data());
            for(float x:normal)f32(out,x);
            for(auto* record:{&a,&b,&c})for(float x:record->position)f32(out,x);
            std::uint16_t color=0x8000;
            for(unsigned axis=0;axis<3;++axis) {
                float average=(b.auxiliary[axis]+a.auxiliary[axis]+c.auxiliary[axis])/3.0f;
                float scaled=average*31.0f;
                scaled=scaled<0?0:(scaled>31?31:scaled);
                color|=static_cast<std::uint16_t>(scaled)<<(10-5*axis);
            }
            out.put(static_cast<char>(color));out.put(static_cast<char>(color>>8));
        }
    }
    if(!out)throw std::ios_base::failure("binary STL write failed");
}

std::vector<std::unique_ptr<Mesh>> read_binary_stl_unwelded(std::istream& in) {
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)),{});
    if(bytes.size()<80)throw std::runtime_error("truncated binary STL header");
    std::size_t cursor=80;
    auto read_u32=[&]() {
        if(bytes.size()-cursor<4)throw std::runtime_error("truncated binary STL word");
        std::uint32_t value=0;
        for(unsigned i=0;i<4;++i)value|=std::uint32_t(bytes[cursor++])<<(8*i);
        return value;
    };
    auto read_float=[&]() {auto word=read_u32();float value;std::memcpy(&value,&word,4);return value;};
    std::vector<std::unique_ptr<Mesh>> objects;
    while(cursor<bytes.size()) {
        auto count=read_u32();
        if(!count){objects.push_back(std::make_unique<Mesh>());break;}
        if(count>(bytes.size()-cursor)/50)throw std::runtime_error("truncated binary STL facets");
        StlSoup soup;soup.positions.reserve(std::size_t(count)*3);soup.faces.reserve(count);
        for(std::uint32_t i=0;i<count;++i) {
            for(unsigned axis=0;axis<3;++axis)(void)read_float();
            StlSoupFace face;
            for(unsigned vertex=0;vertex<3;++vertex) {
                std::array<double,3> position;
                for(auto& coordinate:position)coordinate=static_cast<double>(read_float());
                face.vertices[vertex]=static_cast<std::uint32_t>(soup.positions.size());soup.positions.push_back(position);
            }
            auto attribute=std::uint16_t(bytes[cursor])|std::uint16_t(bytes[cursor+1])<<8;cursor+=2;
            if(attribute&0x8000) {
                soup.has_colors=true;
                for(unsigned axis=0;axis<3;++axis)face.color[axis]=float((attribute>>(10-5*axis))&31)/31.0f;
            }
            soup.faces.push_back(face);
        }
        objects.push_back(convert_stl_soup(soup,StlVertexMerge::None));
    }
    return objects;
}
}

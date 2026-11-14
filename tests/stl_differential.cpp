#include "stl_stream_adapter.hpp"
#include "stl.hpp"
#include <filesystem>
#include <iostream>
#include <random>
#include <sstream>
using namespace meshmixer::recovered;
struct Pair {
    alignas(16) std::array<std::byte,0x208> original{};
    Mesh native;
    using AddVertex=std::uint32_t(__attribute__((ms_abi)) *)(void*,const float*,const float*);
    using AddTriangle=std::uint32_t(__attribute__((ms_abi)) *)(void*,std::uint32_t,std::uint32_t,std::uint32_t);
    original_test::Image& image;
    explicit Pair(original_test::Image& ref):image(ref) {
        using Construct=void*(__attribute__((ms_abi)) *)(void*);
        image.function<Construct>(0x5bd8d0)(original.data());
    }
    void vertex(float x,float y,float z,std::array<float,4> color={1,1,1,1}) {
        float p[]={x,y,z};auto actual=native.append_vertex(p);
        auto expected=image.function<AddVertex>(0x5c0210)(original.data(),p,nullptr);
        if(actual!=expected)throw std::runtime_error("STL fixture vertex ID differs");
        native.vertex_pool().record(actual).auxiliary=color;
        auto& view=*reinterpret_cast<VertexStorageHeader*>(original.data());
        auto& v=const_cast<VertexRecord*>(view.blocks[expected/view.block_size].records)[expected%view.block_size];v.auxiliary=color;
    }
    void triangle(unsigned a,unsigned b,unsigned c) {
        if(native.append_triangle(a,b,c)!=image.function<AddTriangle>(0x5c0120)(original.data(),a,b,c))throw std::runtime_error("STL fixture triangle ID differs");
    }
};
std::vector<unsigned char> reference_export(original_test::Image& image,const std::vector<Pair*>& objects) {
    struct Object {std::array<std::byte,40> prefix{};void* mesh=nullptr;};static_assert(sizeof(Object)==48);
    std::vector<Object> entries;for(auto* p:objects)entries.push_back({{},p->original.data()});
    alignas(16) std::array<std::byte,0xc0> context{};
    std::uint64_t capacity=15;std::memcpy(context.data()+0x60,&capacity,8);
    auto* begin=entries.data();auto* end=entries.empty()?begin:begin+entries.size();
    std::memcpy(context.data()+0x90,&begin,8);std::memcpy(context.data()+0x98,&end,8);std::memcpy(context.data()+0xa0,&end,8);
    original_test::stl_stream::output.clear();
    using Write=void(__attribute__((ms_abi)) *)(void*);
    image.function<Write>(0x5ac6a0)(context.data());
    return original_test::stl_stream::output;
}
void check_export(original_test::Image& image,const std::vector<Pair*>& objects,const std::filesystem::path& file) {
    auto expected=reference_export(image,objects);
    std::vector<const Mesh*> native;for(auto* pair:objects)native.push_back(&pair->native);
    {
        std::ofstream out(file,std::ios::binary);write_binary_stl(out,native);out.close();
        if(!out)throw std::runtime_error("closing native STL file failed");
    }
    std::ifstream in(file,std::ios::binary);std::vector<unsigned char> actual((std::istreambuf_iterator<char>(in)),{});
    if(actual!=expected) {
        std::size_t pos=0;while(pos<actual.size() && pos<expected.size() && actual[pos]==expected[pos])++pos;
        std::cerr<<"file="<<file<<" actual="<<actual.size()<<" expected="<<expected.size()<<" first mismatch="<<pos;
        if(pos<actual.size() && pos<expected.size())std::cerr<<" bytes="<<unsigned(actual[pos])<<","<<unsigned(expected[pos]);
        std::cerr<<"\n";
        std::ofstream ref(file.string()+".reference",std::ios::binary);ref.write(reinterpret_cast<const char*>(expected.data()),expected.size());
        throw std::runtime_error("binary STL export differs");
    }
}
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    original_test::Image image(argv[1]);original_test::stl_stream::install(image);
    std::filesystem::path output(argv[2]);std::filesystem::create_directories(output);
    using Normal=float*(__attribute__((ms_abi)) *)(float*,const float*,const float*,const float*,float*);
    auto original_normal=image.function<Normal>(0x581f30);
    std::mt19937 random(0x3505);std::uniform_real_distribution<float> distribution(-1000,1000);
    unsigned normals=0;
    for(unsigned i=0;i<20000;++i) {
        float a[3],b[3],c[3];for(unsigned axis=0;axis<3;++axis){a[axis]=distribution(random);b[axis]=distribution(random);c[axis]=distribution(random);}
        if(i%17==0)std::memcpy(b,a,12);
        if(i%23==0)for(unsigned axis=0;axis<3;++axis)c[axis]=b[axis]+(b[axis]-a[axis]);
        if(i%29==0)for(unsigned axis=0;axis<3;++axis){a[axis]*=1e-30f;b[axis]*=1e-30f;c[axis]*=1e-30f;}
        float expected[3];original_normal(expected,a,b,c,nullptr);auto actual=facet_normal(a,b,c);
        if(std::memcmp(expected,actual.data(),12))throw std::runtime_error("facet normal differs at case "+std::to_string(i));
        ++normals;
    }
    Pair empty(image),tetra(image),outward(image),colored(image),random_mesh(image);
    tetra.vertex(0,0,0);tetra.vertex(1,0,0);tetra.vertex(0,1,0);tetra.vertex(0,0,1);
    tetra.triangle(0,1,2);tetra.triangle(0,3,1);tetra.triangle(1,3,2);tetra.triangle(0,2,3);
    outward.vertex(0,0,0);outward.vertex(1,0,0);outward.vertex(0,1,0);outward.vertex(0,0,1);
    outward.triangle(0,2,1);outward.triangle(0,1,3);outward.triangle(1,2,3);outward.triangle(0,3,2);
    colored.vertex(-0.125f,0,0,{0,0.5f,1,1});colored.vertex(0,0.625f,0,{1.2f,-1,0.25f,1});colored.vertex(0,0,0.875f,{0.33f,0.75f,0,1});colored.triangle(0,1,2);
    for(unsigned i=0;i<1000;++i) {
        unsigned id=i*3;
        for(unsigned k=0;k<3;++k)random_mesh.vertex(distribution(random),distribution(random),distribution(random),{distribution(random)*0.001f,distribution(random)*0.001f,distribution(random)*0.001f,1});
        random_mesh.triangle(id,id+1,id+2);
    }
    unsigned exports=0;
    check_export(image,{},output/"no-objects.stl");++exports;
    check_export(image,{&empty},output/"empty-mesh.stl");++exports;
    check_export(image,{&tetra},output/"tetrahedron.stl");++exports;
    check_export(image,{&outward},output/"tetrahedron-outward.stl");++exports;
    check_export(image,{&colored},output/"colored.stl");++exports;
    check_export(image,{&random_mesh},output/"random.stl");++exports;
    check_export(image,{&tetra,&colored,&random_mesh},output/"multiple-objects.stl");++exports;
    std::cout<<normals<<" original/native facet normals matched; "<<exports<<" native STL files matched original writer byte-for-byte\n";
}

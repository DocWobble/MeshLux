#include "stl_reference.hpp"
#include "stl_conversion.hpp"
#include <random>
using namespace meshmixer::recovered;
template<class T> struct VectorView{const T* begin;const T* end;const T* capacity;};
template<class T> VectorView<T> view(const std::vector<T>& v){auto* p=v.data();auto* end=v.empty()?p:p+v.size();return {p,end,end};}
struct RawSoup{VectorView<std::array<double,3>> positions;VectorView<std::array<double,3>> normals;VectorView<StlSoupFace> faces;};
static_assert(sizeof(RawSoup)==72 && offsetof(RawSoup,faces)==48);
void check(original_test::Image& image,const StlSoup& soup,StlVertexMerge merge,bool triangular_cleanup=false) {
    alignas(16) std::array<std::byte,0x208> original{};
    using Construct=void*(__attribute__((ms_abi)) *)(void*);
    using Convert=void(__attribute__((ms_abi)) *)(const void*,void*,bool,std::uint64_t,bool);
    image.function<Construct>(0x5bd8d0)(original.data());
    RawSoup raw{view(soup.positions),{nullptr,nullptr,nullptr},view(soup.faces)};
    image.function<Convert>(0x59a550)(&raw,original.data(),merge==StlVertexMerge::Exact,0,soup.has_colors);
    auto native=convert_stl_soup(soup,merge);
    if(triangular_cleanup) {
        using Cleanup=void(__attribute__((ms_abi)) *)(void*);
        image.function<Cleanup>(0x597cf0)(original.data());
        native->fill_triangular_boundary_loops();
    }
    compare_mesh(reinterpret_cast<const char*>(original.data()),*native);
}
int main(int argc,char** argv) {
    if(argc!=2)return 2;original_test::Image image(argv[1]);original_test::stl_input::install(image,{});
    std::vector<StlSoup> cases;
    StlSoup tetra;tetra.positions={{{0,0,0}},{{1,0,0}},{{0,1,0}},{{0,0,1}}};
    for(auto indices:{std::array<unsigned,3>{0,2,1},{0,1,3},{1,2,3},{0,3,2}})tetra.faces.push_back({indices});cases.push_back(tetra);
    StlSoup expanded;
    for(const auto& face:tetra.faces) {
        StlSoupFace output;
        for(unsigned i=0;i<3;++i){output.vertices[i]=expanded.positions.size();expanded.positions.push_back(tetra.positions[face.vertices[i]]);}
        expanded.faces.push_back(output);
    }
    cases.push_back(expanded);
    StlSoup duplicates;duplicates.positions={{{0,0,0}},{{-0.0,0,0}},{{1,0,0}},{{1,0,0}},{{0,1,0}},{{0,1,0}}};
    duplicates.faces={{{0,2,4}},{{1,3,5}},{{0,1,2}}};cases.push_back(duplicates);
    StlSoup rounded;rounded.positions={{{1,0,0}},{{1+1e-12,0,0}},{{0,1,0}},{{0,0,1}}};rounded.faces={{{0,2,3}},{{1,2,3}}};cases.push_back(rounded);
    StlSoup underflow;underflow.positions={{{0,0,0}},{{1e-162,0,0}},{{2e-162,0,0}},{{1,1,1}}};underflow.faces={{{0,1,3}},{{0,2,3}},{{1,2,3}}};cases.push_back(underflow);
    StlSoup zero;zero.positions={{{0,0,0}},{{0,0,0}},{{0,0,0}}};zero.faces={{{0,1,2}}};cases.push_back(zero);
    StlSoup isolated;isolated.positions={{{2,3,4}},{{2,3,4}},{{5,6,7}}};cases.push_back(isolated);
    std::mt19937 random(0x3506);std::uniform_real_distribution<double> distribution(-100,100);
    for(unsigned trial=0;trial<64;++trial) {
        StlSoup soup;unsigned count=3+random()%300;
        for(unsigned i=0;i<count;++i) {
            if(i && random()%3==0)soup.positions.push_back(soup.positions[random()%i]);
            else soup.positions.push_back({distribution(random),distribution(random),distribution(random)});
        }
        for(unsigned i=0;i<count;++i)soup.faces.push_back({{static_cast<std::uint32_t>(random()%count),static_cast<std::uint32_t>(random()%count),static_cast<std::uint32_t>(random()%count)}, {float(distribution(random)),float(distribution(random)),float(distribution(random)),0.25f}});
        cases.push_back(std::move(soup));
    }
    std::size_t comparisons=0;
    for(std::size_t i=0;i<cases.size();++i)for(bool colors:{false,true})for(auto mode:{StlVertexMerge::None,StlVertexMerge::Exact}) {
        auto soup=cases[i];soup.has_colors=colors;
        try{check(image,soup,mode);}catch(const std::exception& error){std::cerr<<"case="<<i<<" colors="<<colors<<" exact="<<(mode==StlVertexMerge::Exact)<<" "<<error.what()<<"\n";throw;}
        ++comparisons;
    }
    unsigned cleanup_checks=0;
    StlSoup open_tetra=tetra;open_tetra.faces.pop_back();
    StlSoup single;single.positions={{{0,0,0}},{{1,0,0}},{{0,1,0}}};single.faces={{{0,1,2}}};
    StlSoup reversed=single;reversed.faces[0].vertices={2,1,0};
    for(auto soup:{tetra,open_tetra,single,reversed})for(bool colors:{false,true}) {
        soup.has_colors=colors;
        for(auto& face:soup.faces)face.color={0.25f,0.5f,0.75f,1};
        for(auto mode:{StlVertexMerge::None,StlVertexMerge::Exact}){check(image,soup,mode,true);++cleanup_checks;}
    }
    expanded.has_colors=true;
    auto native_closed=convert_stl_soup(expanded,StlVertexMerge::Exact);
    std::ostringstream output(std::ios::binary);write_binary_stl(output,{native_closed.get()});auto bytes=output.str();
    unsigned file_checkpoints=0;
    for(unsigned strategy:{1u,3u}) {
        auto original=reference_read(image,std::vector<unsigned char>(bytes.begin(),bytes.end()),strategy);
        if(original.size()!=1)throw std::runtime_error("closed mesh reader returned wrong object count");
        compare_mesh(original[0],*native_closed);++file_checkpoints;
    }
    std::cout<<comparisons<<" STL soup conversion states matched original exact/unwelded routine before cleanup; "<<file_checkpoints<<" closed-mesh exact/adaptive reader checkpoints and "<<cleanup_checks<<" triangular cleanup states matched\n";
}

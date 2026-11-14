#include "stl_reference.hpp"
int main(int argc,char** argv) {
    if(argc!=3)return 2;original_test::Image image(argv[1]);std::filesystem::path folder(argv[2]);
    auto mutate=[&](const char* source,const char* dest,int mode) {
        std::ifstream file(folder/source,std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)),{});
        if(bytes.size()<134)throw std::runtime_error("missing mutation source");
        for(std::size_t pos=132,facet=0;pos+1<bytes.size();pos+=50,++facet)
            if(mode!=1 || facet%2==0){bytes[pos]=0;bytes[pos+1]=0;}
        if(mode==2)std::fill(bytes.begin()+96,bytes.begin()+132,0);
        std::ofstream out(folder/dest,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
    };
    mutate("colored.stl","without-color.stl",0);
    mutate("random.stl","mixed-color.stl",1);
    mutate("colored.stl","degenerate.stl",2);
    unsigned files=0,meshes=0;std::size_t triangles=0;
    for(const char* name:{"no-objects.stl","empty-mesh.stl","tetrahedron.stl","tetrahedron-outward.stl","colored.stl","random.stl","multiple-objects.stl","without-color.stl","mixed-color.stl","degenerate.stl"}) {
        auto file=folder/name;std::ifstream input(file,std::ios::binary);if(!input)throw std::runtime_error("missing STL fixture");
        std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(input)),{});
        auto originals=reference_read(image,bytes);
        std::istringstream stream(std::string(bytes.begin(),bytes.end()),std::ios::binary);
        auto native=read_binary_stl_unwelded(stream);
        if(originals.size()!=native.size())throw std::runtime_error("imported object count differs");
        std::vector<const Mesh*> pointers;
        for(std::size_t i=0;i<native.size();++i){compare_mesh(originals[i],*native[i]);pointers.push_back(native[i].get());triangles+=native[i]->triangle_pool().state().live_count;++meshes;}
        auto expected=reference_export(image,originals);
        std::ostringstream output(std::ios::binary);write_binary_stl(output,pointers);auto text=output.str();
        std::vector<unsigned char> actual(text.begin(),text.end());
        if(actual!=expected)throw std::runtime_error(std::string("import/export bytes differ: ")+name);
        std::ofstream saved(file.string()+".transcoded",std::ios::binary);saved.write(text.data(),text.size());
        std::ofstream reference(file.string()+".transcoded.reference",std::ios::binary);reference.write(reinterpret_cast<const char*>(expected.data()),expected.size());
        ++files;
    }
    std::cout<<files<<" binary STL imports matched original NoWeld reader ("<<meshes<<" meshes, "<<triangles<<" triangles); all re-exports matched byte-for-byte\n";
}

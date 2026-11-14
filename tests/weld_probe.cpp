#include "stl_reference.hpp"
int main(int argc,char** argv) {
    if(argc!=4)return 2;
    original_test::Image image(argv[1]);std::ifstream in(argv[2],std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)),{});
    auto meshes=reference_read(image,bytes,std::stoul(argv[3]));
    std::cout<<"objects="<<meshes.size()<<std::endl;
    for(auto* mesh:meshes) {
        auto& view=*reinterpret_cast<const VertexStorageHeader*>(mesh);
        std::cout<<"vertices="<<vertex_storage_extent(view)<<" triangles="<<triangle_storage_extent(view)<<std::endl;
    }
}

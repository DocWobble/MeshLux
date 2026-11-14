#include "stl.hpp"
#include <fstream>
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=5 || std::string(argv[1])!="convert-stl" || std::string(argv[4])!="--no-weld") {
        std::cerr<<"usage: meshmixer-core convert-stl INPUT.stl OUTPUT.stl --no-weld\n";return 2;
    }
    try {
        std::ifstream input(argv[2],std::ios::binary);
        if(!input)throw std::runtime_error("cannot open input STL");
        auto objects=meshmixer::recovered::read_binary_stl_unwelded(input);
        std::vector<const meshmixer::recovered::Mesh*> meshes;
        std::size_t vertices=0,triangles=0;
        for(auto& object:objects){meshes.push_back(object.get());vertices+=object->vertex_pool().state().live_count;triangles+=object->triangle_pool().state().live_count;}
        std::ofstream output(argv[3],std::ios::binary);
        if(!output)throw std::runtime_error("cannot open output STL");
        meshmixer::recovered::write_binary_stl(output,meshes);output.close();
        if(!output)throw std::runtime_error("closing output STL failed");
        std::cout<<objects.size()<<" objects, "<<vertices<<" vertices, "<<triangles<<" triangles\n";
    }catch(const std::exception& error){std::cerr<<error.what()<<"\n";return 1;}
}

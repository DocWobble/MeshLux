#include "plane_cut.hpp"
#include "inspection.hpp"
#include "mesh_fixtures.hpp"
#include "stl.hpp"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace meshmixer::recovered;
void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
int main(int argc,char** argv){try{
  auto cube=fixtures::cube(-1,-1,-1,2);
  for(unsigned v=0;v<8;++v){auto& vertex=cube->vertex_pool().record(v);vertex.flags=17;vertex.auxiliary={float(v)/8,.2f,.3f,1};vertex.unknown32.fill(std::byte{0x34});}
  auto bytes=[](const Mesh& m){std::ostringstream out(std::ios::binary);write_binary_stl(out,{&m});return out.str();};const auto before=bytes(*cube);
  PlaneCutOptions o;auto defaultCut=plane_cut(*cube,o);
  require(inspect_mesh(*defaultCut.positive).minimum[1]==0 && inspect_mesh(*defaultCut.positive).maximum[1]==1,"Default Plane Cut does not retain positive world Y like the original GUI");
  o.normal={0,0,1};auto referenceCut=plane_cut(*cube,o);o.fill=false;auto referenceOpen=plane_cut(*cube,o);o.fill=true;
  o.normal={1,0,0};auto filled=plane_cut(*cube,o);
  for(const auto* half:{filled.positive.get(),filled.negative.get()}){auto r=inspect_mesh(*half);require(r.volume_reliable && std::abs(r.signed_volume-4)<1e-6,"Filled half has incorrect volume or topology");}
  require(inspect_mesh(*filled.positive).minimum[0]==0 && inspect_mesh(*filled.negative).maximum[0]==0,"Plane side bounds differ");
  o.normal={1,1,1};auto diagonal=plane_cut(*cube,o);
  require(std::abs(inspect_mesh(*diagonal.positive).signed_volume-4)<1e-5,"Oblique centrally symmetric split differs");
  o.normal={1,0,0};o.fill=false;auto surface=plane_cut(*cube,o);
  for(const auto* half:{surface.positive.get(),surface.negative.get()}){auto r=inspect_mesh(*half);require(r.boundary_count==1 && !r.volume_reliable && !r.nonmanifold_edges && !r.degenerate_faces,"No Fill did not retain an open cut boundary");
    for(unsigned v=0;v<half->vertex_pool().extent();++v){const auto& vertex=half->vertex_pool().record(v);if(std::abs(vertex.position[0])==1)require(vertex.flags==17 && vertex.unknown32[0]==std::byte{0x34},"Uncut vertex attributes were lost");}}
  o.origin={-1,0,0};auto tangent=plane_cut(*cube,o);
  require(tangent.negative->triangle_pool().state().live_count==0 && inspect_mesh(*tangent.positive).volume_reliable,"Coplanar tangent faces created a spurious half");
  Mesh patch;for(auto p:std::vector<std::array<float,3>>{{-1,-1,0},{1,-1,0},{1,1,0},{-1,1,0}})patch.append_vertex(p.data());patch.append_triangle(0,1,2);patch.append_triangle(0,2,3);
  o.origin={0,0,0};auto open=plane_cut(patch,o);
  require(std::abs(inspect_mesh(*open.positive).surface_area-2)<1e-8 && std::abs(inspect_mesh(*open.negative).surface_area-2)<1e-8,"Open surface clipping changed area");
  o.fill=true;bool rejected=false;try{plane_cut(patch,o);}catch(const std::invalid_argument&){rejected=true;}require(rejected,"Open input accepted a filled solid cut");
  o.normal={0,0,0};rejected=false;try{plane_cut(*cube,o);}catch(const std::invalid_argument&){rejected=true;}require(rejected,"Zero plane normal was accepted");
  o.normal={1,0,0};o.maximum_triangles=1;rejected=false;try{plane_cut(*cube,o);}catch(const std::runtime_error&){rejected=true;}require(rejected,"Triangle budget returned a partial successful cut");
  o.maximum_triangles=1000000;unsigned checks=0;o.cancelled=[&]{return ++checks>10;};rejected=false;
  try{plane_cut(*cube,o);}catch(const std::runtime_error&){rejected=true;}require(rejected && checks>10 && bytes(*cube)==before,"Cancellation changed source or did not run after work began");
  if(argc>1){std::filesystem::create_directories(argv[1]);auto save=[&](const char* name,const Mesh& m){std::ofstream f(std::filesystem::path(argv[1])/name,std::ios::binary);write_binary_stl(f,{&m});};
    save("reference-z-filled.stl",*referenceCut.positive);save("reference-z-no-fill.stl",*referenceOpen.positive);save("source.stl",*cube);save("positive.stl",*filled.positive);save("negative.stl",*filled.negative);save("no-fill.stl",*surface.positive);save("oblique.stl",*diagonal.positive);}
  std::cout<<"Filled/oblique volumes, half-space bounds, open No Fill, tangent ownership, attributes, source integrity, budgets and cancellation passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

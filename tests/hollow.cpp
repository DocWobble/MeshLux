#include "hollow.hpp"
#include "inspection.hpp"
#include "spatial.hpp"
#include "stl.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <sstream>
using namespace meshmixer::recovered;
void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
int main(int argc,char** argv){try{
  Mesh box;
  for(auto p:std::vector<std::array<float,3>>{{0,0,0},{20,0,0},{20,20,0},{0,20,0},{0,0,20},{20,0,20},{20,20,20},{0,20,20}})box.append_vertex(p.data());
  for(auto f:std::vector<std::array<unsigned,3>>{{0,2,1},{0,3,2},{4,5,6},{4,6,7},{0,1,5},{0,5,4},{1,2,6},{1,6,5},{2,3,7},{2,7,6},{3,0,4},{3,4,7}})box.append_triangle(f[0],f[1],f[2]);
  HollowOptions o;o.wall_thickness=2;o.solid_accuracy=o.mesh_density=64;
  auto bytes=[](const Mesh& mesh){std::ostringstream out(std::ios::binary);write_binary_stl(out,{&mesh});return out.str();};
  const auto sourceBytes=bytes(box);
  auto result=hollow_mesh(box,o);
  auto shell=inspect_mesh(*result.mesh);
  require(shell.volume_reliable && shell.components==2,"Sealed hollow shell topology differs");
  require(std::abs(shell.signed_volume-(8000-4096))<150,"Hollow box volume differs from nominal wall thickness");
  MeshSpatial spatial(*result.mesh);
  require(spatial.side({10,10,10},1e-5)==SurfaceSide::Outside,"Center cavity is still solid");
  require(spatial.side({1,10,10},1e-5)==SurfaceSide::Inside,"Wall material is missing");
  require(bytes(box)==sourceBytes,"Hollow modified the source");
  o.holes.push_back({{10,10,20},{0,0,-1},2,8});
  auto drained=hollow_mesh(box,o);auto report=inspect_mesh(*drained.mesh);
  require(report.volume_reliable && report.components==1 && report.signed_volume<shell.signed_volume,"Drill did not connect cavity to outside");
  MeshSpatial open(*drained.mesh);
  require(open.side({10,10,19},1e-5)==SurfaceSide::Outside,"Escape hole channel is blocked");
  require(open.side({13,10,19},1e-5)==SurfaceSide::Inside,"Drill removed material beyond its radius");
  if(argc>1){std::filesystem::create_directories(argv[1]);
    auto save=[&](const char* name,const Mesh& mesh){std::ofstream f(std::filesystem::path(argv[1])/name,std::ios::binary);write_binary_stl(f,{&mesh});};
    save("source.stl",box);save("sealed.stl",*result.mesh);save("drained.stl",*drained.mesh);
  }
  auto rejects=[&](HollowOptions options){bool rejected=false;try{hollow_mesh(box,options);}catch(const std::exception&){rejected=true;}require(rejected,"Invalid hollow operation was accepted");};
  o.holes[0].depth=1;rejects(o);
  o.holes.clear();o.wall_thickness=.01;rejects(o);
  o.wall_thickness=-1;rejects(o);
  o.wall_thickness=2;o.maximum_field_samples=1;rejects(o);
  o.maximum_field_samples=4000000;o.cancelled=[] {return true;};rejects(o);
  unsigned checks=0;o.cancelled=[&]{return ++checks>40;};rejects(o);
  require(checks>40,"Cancellation was not tested after work began");
  o.cancelled={};auto damaged=copy_mesh(box,{0});bool openRejected=false;
  try{hollow_mesh(*damaged,o);}catch(const std::invalid_argument&){openRejected=true;}
  require(openRejected,"Open input was accepted as a closed hollow shell");
  require(bytes(box)==sourceBytes,"Failed hollow operation changed source");
  std::cout<<"Hollow cavity/material classification, nominal box volume, escape channel, unchanged source, invalid hole, resolution, budget and cancellation checks passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

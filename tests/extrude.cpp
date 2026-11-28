#include "extrude.hpp"
#include "inspection.hpp"
#include "mesh_fixtures.hpp"
#include "mesh_io.hpp"
#include "stl.hpp"
#include <fstream>
#include <filesystem>
#include <sstream>
#include <iostream>
#include <cmath>
#include <stdexcept>
using namespace meshmixer::recovered;
static void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
static std::string bytes(const Mesh& m){std::ostringstream s(std::ios::binary);write_binary_stl(s,{&m});return s.str();}
int main(int argc,char** argv){try{
  require(argc==3,"Expected fixture and artifact directories");std::filesystem::create_directories(argv[2]);auto save=[&](const char* name,const Mesh& m){std::ofstream s(std::filesystem::path(argv[2])/name,std::ios::binary);write_binary_stl(s,{&m});};
  auto cube=fixtures::cube(-1,-1,-1,2);for(unsigned v=0;v<8;++v){auto& r=cube->vertex_pool().record(v);r.flags=17;r.auxiliary={.1f,.2f,.3f,1};r.unknown32.fill(std::byte{0x34});}const auto original=bytes(*cube);ExtrudeOptions o;o.distance=.5;o.direction=ExtrudeDirection::Z;
  auto top=extrude_region(*cube,{2,3},o);auto r=inspect_mesh(*top.mesh);require(r.volume_reliable && std::abs(r.signed_volume-10)<1e-6 && r.maximum[2]==1.5 && top.cap_faces.size()==2 && top.boundary_edges==4,"Hard face extrusion dimensions, volume or selected cap differ");save("cube-top.stl",*top.mesh);
  for(unsigned v=0;v<top.mesh->vertex_pool().extent();++v){const auto& r=top.mesh->vertex_pool().record(v);require(r.flags==17 && r.auxiliary[1]==.2f && r.unknown32[0]==std::byte{0x34},"Extrusion lost inherited vertex attributes");}
  o.direction=ExtrudeDirection::Constant;auto constant=extrude_region(*cube,{2,3},o);require(bytes(*constant.mesh)==bytes(*top.mesh),"Constant normal and aligned axis differ on planar face");
  o.end=ExtrudeEnd::Flat;auto flat=extrude_region(*cube,{2,3},o);require(std::abs(inspect_mesh(*flat.mesh).signed_volume-10)<1e-6,"Flat end plane differs on planar face");
  bool rejected=false;o.direction=ExtrudeDirection::X;try{extrude_region(*cube,{2,3},o);}catch(const std::exception&){rejected=true;}require(rejected,"Tangential degenerate walls were accepted");
  o.end=ExtrudeEnd::Offset;FaceSelection all;for(unsigned i=0;i<12;++i)all.insert(i);rejected=false;try{extrude_region(*cube,all,o);}catch(const std::exception&){rejected=true;}require(rejected,"Original zero-volume whole-axis pathology returned success");
  o.direction=ExtrudeDirection::Normal;auto shell=extrude_region(*cube,all,o);require(inspect_mesh(*shell.mesh).volume_reliable && inspect_mesh(*shell.mesh).signed_volume>0,"Whole normal extrusion did not enclose a shell");save("whole-shell.stl",*shell.mesh);
  Mesh patch;for(auto p:std::vector<std::array<float,3>>{{0,0,0},{1,0,0},{1,1,0},{0,1,0}})patch.append_vertex(p.data());patch.append_triangle(0,1,2);patch.append_triangle(0,2,3);o.direction=ExtrudeDirection::Z;o.distance=.25;auto solid=extrude_region(patch,{0,1},o);require(inspect_mesh(*solid.mesh).volume_reliable && std::abs(inspect_mesh(*solid.mesh).signed_volume-.25)<1e-8,"Whole open patch did not form a solid");save("open-patch-solid.stl",*solid.mesh);
  o.maximum_triangles=1;rejected=false;try{extrude_region(*cube,{2,3},o);}catch(const std::exception&){rejected=true;}require(rejected && bytes(*cube)==original,"Budget failure changed source");o.maximum_triangles=1000000;
  Mesh ring;for(int z=0;z<2;++z)for(float radius:{2.f,1.f})for(auto p:std::vector<std::array<float,2>>{{-radius,-radius},{radius,-radius},{radius,radius},{-radius,radius}}){float v[]={p[0],p[1],float(z)};ring.append_vertex(v);}FaceSelection ringTop;
  auto quad=[&](unsigned a,unsigned b,unsigned c,unsigned d,bool selected=false){auto x=ring.append_triangle(a,b,c),y=ring.append_triangle(a,c,d);if(selected){ringTop.insert(x);ringTop.insert(y);}};
  for(unsigned i=0;i<4;++i){unsigned j=(i+1)%4;quad(i,j,j+8,i+8);quad(j+4,i+4,i+12,j+12);quad(i+8,j+8,j+12,i+12,true);quad(j,i,i+4,j+4);}
  o.direction=ExtrudeDirection::Constant;o.distance=.5;auto annulus=extrude_region(ring,ringTop,o);require(annulus.boundary_edges==8 && inspect_mesh(*annulus.mesh).volume_reliable && std::abs(inspect_mesh(*annulus.mesh).signed_volume-18)<1e-8,"Extrusion capped or inverted a region hole");save("annular-cap.stl",*annulus.mesh);
  unsigned checks=0;o.cancelled=[&]{return ++checks>15;};rejected=false;try{extrude_region(*cube,{2,3},o);}catch(const std::exception&){rejected=true;}require(rejected && checks>15 && bytes(*cube)==original,"In-progress cancellation changed source");o.cancelled={};
  const auto root=std::filesystem::path(argv[1]);auto imported=read_mesh_file((root/"dense-cube.obj").string());require(imported.size()==1,"Reference source split unexpectedly");
  std::ifstream selectionFile(root/"selected-faces.json");std::string data((std::istreambuf_iterator<char>(selectionFile)),{});for(char& c:data)if(c=='[' || c==']' || c==',')c=' ';std::istringstream ids(data);FaceSelection selected;unsigned id;while(ids>>id)selected.insert(id);
  require(selected.size()==37,"Reference selected-face count differs");o.distance=.2;o.direction=ExtrudeDirection::Constant;auto reference=extrude_region(*imported[0].mesh,selected,o);auto report=inspect_mesh(*reference.mesh);
  require(report.volume_reliable && reference.boundary_edges==19 && reference.cap_faces.size()==37 && reference.mesh->triangle_pool().state().live_count==12402 && std::abs(report.signed_volume-8.014453125)<1e-6,"Reference hard patch extrusion differs");save("reference.stl",*reference.mesh);save("reference-source.stl",*imported[0].mesh);o.distance=-.1;auto recess=extrude_region(*imported[0].mesh,selected,o);require(inspect_mesh(*recess.mesh).volume_reliable && std::abs(inspect_mesh(*recess.mesh).signed_volume-7.9927734375)<1e-6,"Interior patch recess volume differs");save("recess.stl",*recess.mesh);
  std::cout<<"Extrude region topology, planar volume, flat/normal/axis directions, whole shell/open patch, degenerate rejection, budgets, cancellation and original patch replay passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

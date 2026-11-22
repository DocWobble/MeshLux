#include "thickness.hpp"
#include "mesh_fixtures.hpp"
#include "stl.hpp"
#include <cmath>
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace meshmixer::recovered;
void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
int main(){try{
  auto thin=fixtures::cube(0,0,0,10),thick=fixtures::cube(15,0,0,10);
  for(unsigned v=0;v<8;++v){thin->vertex_pool().record(v).position[2]*=.1f;thick->vertex_pool().record(v).position[2]*=.3f;}
  auto mesh=combine_meshes({thin.get(),thick.get()});
  auto bytes=[](const Mesh& m){std::ostringstream out(std::ios::binary);write_binary_stl(out,{&m});return out.str();};const auto before=bytes(*mesh);
  ThicknessOptions o;o.threshold=2;o.sample_spacing=2;
  const auto report=measure_wall_thickness(*mesh,o);
  require(report.unresolved_samples==0,"Analytic box measurements were unresolved");
  require(std::abs(report.minimum-1)<1e-10,"Thin slab minimum normal chord differs");
  require(report.thin_faces==FaceSelection{0,1,2,3},"Thin-region classification included side faces or the thick slab");
  require(std::abs(report.faces[12].minimum-3)<1e-10,"Thick slab measurement differs");
  require(bytes(*mesh)==before,"Thickness analysis modified source geometry");
  o.threshold=1;auto boundary=measure_wall_thickness(*mesh,o);
  require(boundary.thin_faces.empty(),"Faces exactly at the threshold were classified thin");o.threshold=2;
  o.transform[0]=-2;o.transform[5]=.5;o.transform[10]=3;o.transform[12]=1000000;
  auto transformed=measure_wall_thickness(*mesh,o);
  require(std::abs(transformed.minimum-3)<1e-8 && transformed.thin_faces.empty(),"World nonuniform scale/reflection/translation was ignored");
  o.transform=identity_inspection_transform;o.sample_spacing=1;
  auto finer=measure_wall_thickness(*mesh,o);
  require(finer.samples>report.samples && finer.thin_faces==report.thin_faces,"Spacing did not refine sampling consistently");
  o.maximum_samples=1;bool rejected=false;try{measure_wall_thickness(*mesh,o);}catch(const std::runtime_error&){rejected=true;}
  require(rejected,"Sample budget returned a partial successful report");
  o.maximum_samples=1000000;unsigned checks=0;o.cancelled=[&]{return ++checks>50;};rejected=false;
  try{measure_wall_thickness(*mesh,o);}catch(const std::runtime_error&){rejected=true;}
  require(rejected && checks>50 && bytes(*mesh)==before,"Cancellation did not preserve source integrity");
  o.cancelled={};auto open=copy_mesh(*mesh,{0});rejected=false;
  try{measure_wall_thickness(*open,o);}catch(const std::invalid_argument&){rejected=true;}
  require(rejected,"Open geometry was accepted as material thickness");
  auto outer=fixtures::cube(0,0,0,10),nested=fixtures::cube(3,3,3,4);
  auto ambiguous=combine_meshes({outer.get(),nested.get()});o.sample_spacing=2;
  auto unresolved=measure_wall_thickness(*ambiguous,o);
  require(unresolved.unresolved_samples>0 && !unresolved.unresolved_faces.empty(),"An entering nested boundary was reported as a resolved material exit");
  auto ray=MeshSpatial(*thin).ray_first({20,5,.5},{-2,0,0});
  require(ray && std::abs(ray->distance-10)<1e-12 && ray->normal[0]==1,"Nearest ray distance/normal differs");
  auto tiny=fixtures::cube(0,0,0,1e-6f);
  ray=MeshSpatial(*tiny).ray_first({2e-6,3e-7,4e-7},{-1,0,0});
  require(ray && std::abs(ray->distance-1e-6)<1e-12,"Ray intersection is not scale-relative");
  std::cout<<"Analytic thin/thick regions, sample refinement, world transforms, source integrity, budget/cancellation, open rejection and ray scale checks passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

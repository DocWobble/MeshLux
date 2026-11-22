#include "sculpt.hpp"
#include "inspection.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace meshmixer::recovered;
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
int main(){try{
  Mesh grid;
  for(int layer=0;layer<2;++layer) {
    const unsigned base=grid.vertex_pool().extent();
    for(int y=0;y<11;++y)for(int x=0;x<11;++x){float p[]={float(x),float(y),layer*.05f};grid.append_vertex(p);}
    for(unsigned y=0;y<10;++y)for(unsigned x=0;x<10;++x){auto a=base+y*11+x;grid.append_triangle(a,a+1,a+12);grid.append_triangle(a,a+12,a+11);}
  }
  grid.vertex_pool().record(60).flags=17;
  SculptOptions o;o.seed_face=110;o.center={5,5,0};o.radius=2;o.strength=.5;
  auto inflated=sculpt_stamp(grid,o);
  require(inflated.moved_vertices>0,"Inflate moved no vertices");
  require(std::abs(inflated.mesh->vertex_pool().record(60).position[2]-.1)<1e-6,"Inflate center amplitude differs");
  require(grid.vertex_pool().record(60).position[2]==0,"Source mesh was modified");
  require(inflated.mesh->vertex_pool().record(60).flags==17,"Vertex attributes were lost");
  for(unsigned v=0;v<242;++v){
    const auto& p=grid.vertex_pool().record(v).position;
    if(v>=121 || std::hypot(p[0]-5,p[1]-5)>=2)
      require(inflated.mesh->vertex_pool().record(v).position==p,"Brush changed a disconnected or outside-radius vertex");
  }
  auto report=inspect_mesh(*inflated.mesh);
  require(report.components==2 && report.nonmanifold_edges==0 && report.degenerate_faces==0,"Inflate damaged topology");
  o.invert=true;auto deflated=sculpt_stamp(grid,o);
  require(std::abs(deflated.mesh->vertex_pool().record(60).position[2]+.1)<1e-6,"Ctrl inversion is not symmetric on a flat surface");
  o.invert=false;o.brush=SculptBrush::Smooth;o.center[2]=.1f;
  auto smoothed=sculpt_stamp(*inflated.mesh,o);
  require(smoothed.mesh->vertex_pool().record(60).position[2]<.1,"Smooth did not lower the raised region");
  o.center[2]=0;o.brush=SculptBrush::Drag;o.drag={.1f,0,0};
  auto dragged=sculpt_stamp(grid,o);
  require(std::abs(dragged.mesh->vertex_pool().record(60).position[0]-5.05)<1e-6,"Drag displacement differs");
  o.selection={110};auto masked=sculpt_stamp(grid,o);
  require(masked.moved_vertices==0,"Selection boundary moved unselected faces");
  o.selection.clear();
  for(unsigned y=3;y<7;++y)for(unsigned x=3;x<7;++x){o.selection.insert(2*(y*10+x));o.selection.insert(2*(y*10+x)+1);}
  masked=sculpt_stamp(grid,o);
  require(masked.moved_vertices>0,"A brush could not edit inside a selected region");
  for(unsigned f=0;f<grid.triangle_pool().extent();++f)if(!o.selection.count(f))
    for(auto v:grid.triangle_pool().record(f).vertices)
      require(masked.mesh->vertex_pool().record(v).position==grid.vertex_pool().record(v).position,"Selected-region sculpt moved an unselected face");
  o.selection.clear();o.drag={100,0,0};bool rejected=false;
  try{sculpt_stamp(grid,o);}catch(const std::runtime_error&){rejected=true;}
  require(rejected && grid.vertex_pool().record(60).position[0]==5,"Inverting drag was accepted or mutated its source");
  o.drag={0,0,0};o.strength=0;require(sculpt_stamp(grid,o).moved_vertices==0,"Zero strength changed geometry");
  o.radius=-1;rejected=false;try{sculpt_stamp(grid,o);}catch(const std::invalid_argument&){rejected=true;}
  require(rejected,"Negative radius was accepted");
  std::cout<<"Inflate/invert, smooth, drag, surface connectivity, radius, selection lock, attributes, source preservation and failed-stroke integrity passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

#include "spatial.hpp"
#include "mesh_fixtures.hpp"
#include "mesh_io.hpp"
#include "inspection.hpp"
#include <iostream>
#include <filesystem>
#include <fstream>
#include <algorithm>
using namespace meshmixer::recovered;
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
using T=std::array<SpatialPoint,3>;
SelfIntersectionReport pair(T a,T b){return MeshSpatial({a,b},{7,19}).self_intersections();}
int main(int argc,char** argv){try{
 const T flat{{{0,0,0},{2,0,0},{0,2,0}}};
 auto cross=pair(flat,T{{{.5,.5,-1},{.5,.5,1},{1,.5,0}}});
 require(cross.complete && cross.pairs.size()==1 && cross.faces==FaceSelection{7,19} && cross.pairs[0].kind==SelfIntersectionKind::Crossing,"Interior crossing missed");
 require(pair(flat,T{{{0,0,0},{0,-1,1},{-1,0,1}}}).pairs.empty(),"Shared vertex mistaken for crossing");
 require(!pair(flat,T{{{0,0,0},{1,1,-1},{1,1,1}}}).pairs.empty(),"Crossing beyond a shared vertex missed");
 require(pair(flat,T{{{2,0,0},{0,0,0},{0,0,1}}}).pairs.empty(),"Ordinary folded shared edge marked");
 require(pair(flat,T{{{2,0,0},{0,0,0},{0,-1,0}}}).pairs.empty(),"Ordinary coplanar shared edge marked");
 auto folded=pair(flat,T{{{2,0,0},{0,0,0},{.5,.5,0}}});
 require(folded.pairs.size()==1 && folded.pairs[0].kind==SelfIntersectionKind::CoplanarOverlap,"Adjacent coplanar fold-over missed");
 require(pair(flat,flat).pairs.size()==1,"Duplicate face overlap missed");
 T incidentA{{{15.384575843811035,15.670480728149414,12.77440071105957},{16.068862915039062,16.01566505432129,12.530884742736816},{15.508872032165527,16.32032012939453,12.066560745239258}}};
 T incidentB{{{15.508872032165527,16.32032012939453,12.066560745239258},{16.052562713623047,16.028409957885742,12.512988090515137},{15.958378791809082,16.10045051574707,12.408424377441406}}};
 for(unsigned i=0;i<3;++i){for(unsigned j=0;j<3;++j){require(pair(incidentA,incidentB).pairs.empty()&&pair(incidentB,incidentA).pairs.empty(),"Rounded plane distance invented a crossing at a shared vertex");std::rotate(incidentB.begin(),incidentB.begin()+1,incidentB.end());}std::rotate(incidentA.begin(),incidentA.begin()+1,incidentA.end());}

 require(pair(flat,T{{{2,2,0},{3,2,0},{2,3,0}}}).pairs.empty(),"Disjoint coplanar faces marked");
 auto touch=pair(flat,T{{{1,0,0},{1,-1,0},{2,-1,0}}});
 require(touch.pairs.size()==1 && touch.pairs[0].kind==SelfIntersectionKind::Contact,"Non-adjacent T contact missed");
 for(double scale:{1e-6,1.,1e6})for(double offset:{0.,1e6}){
   auto a=flat,b=T{{{.5,.5,-1},{.5,.5,1},{1,.5,0}}};
   for(auto t:{&a,&b})for(auto& p:*t)for(auto& x:p)x=x*scale+offset;
   require(pair(a,b).pairs.size()==1,"Scale/translation crossing failed");
 }
 auto cube=fixtures::cube();require(MeshSpatial(*cube).self_intersections().pairs.empty(),"Closed cube marked");
 // // Independent coordinate-identical corner records are ordinary geometric adjacency.
 Mesh loose;for(unsigned f=0;f<12;++f){auto face=cube->triangle_pool().record(f);unsigned base=loose.vertex_pool().extent();for(auto v:face.vertices)loose.append_vertex(cube->vertex_pool().record(v).position.data());loose.append_triangle(base,base+1,base+2);}
 require(MeshSpatial(loose).self_intersections().pairs.empty(),"Unwelded STL-style cube marked");
 auto other=fixtures::cube(.5f,.25f,.375f);auto combined=combine_meshes({cube.get(),other.get()});
 auto report=MeshSpatial(*combined).self_intersections();require(report.complete && report.pairs.size()>4,"Intersecting closed shells missed");
 require(inspect_mesh(*combined).volume_reliable,"Fixture no longer demonstrates topology-only limitation");
 SelfIntersectionOptions limit;limit.maximum_pairs=1;auto partial=MeshSpatial(*combined).self_intersections(limit);
 require(!partial.complete && partial.pairs.size()==1,"Pair budget misreported completion");
 limit.maximum_pairs=10000;limit.maximum_triangle_tests=1;
 require(!MeshSpatial(*combined).self_intersections(limit).complete,"Test budget misreported completion");
 limit.cancelled=[] {return true;};bool cancelled=false;try{MeshSpatial(*combined).self_intersections(limit);}catch(const std::runtime_error&){cancelled=true;}require(cancelled,"Cancellation ignored");
 if(argc>1){std::filesystem::create_directories(argv[1]);std::ofstream a(std::string(argv[1])+"/crossing.obj"),b(std::string(argv[1])+"/clean-soup.obj");write_obj(a,{{"crossing",combined.get()}});write_obj(b,{{"clean",&loose}});}
 if(argc>2){auto imported=read_mesh_file(argv[2]);require(imported.size()==1,"Asset probe requires one mesh");auto& asset=*imported[0].mesh;auto before=asset.triangle_pool().state().live_count;
   auto scan=MeshSpatial(asset).self_intersections();require(scan.complete,"Real-asset intersection scan exhausted its budget");require(asset.triangle_pool().state().live_count==before,"Analysis changed real asset");
   std::ofstream out(std::string(argv[1])+"/asset-report.json");out<<"{\"input\":\""<<std::filesystem::path(argv[2]).filename().string()<<"\",\"triangles\":"<<before<<",\"complete\":true,\"triangle_tests\":"<<scan.triangle_tests<<",\"reported_pairs\":"<<scan.pairs.size()<<",\"pairs\":[";bool comma=false;for(auto p:scan.pairs){if(comma)out<<',';comma=true;out<<'['<<p.first<<','<<p.second<<']';}out<<"]}\n";
   std::cout<<"Real asset: "<<before<<" triangles; "<<scan.pairs.size()<<" reported pairs; "<<scan.triangle_tests<<" triangle tests\n";
 }
 std::cout<<"Crossings, adjacent fold-over, contact, STL adjacency, scale, budgets and cancellation passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

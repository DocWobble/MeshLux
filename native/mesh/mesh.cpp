#include "mesh.hpp"
#include <algorithm>
namespace meshmixer::recovered {
std::uint32_t Mesh::append_vertex(const float* position,const float* normal) {
    static constexpr float default_normal[]={0,0,1};
    std::array<std::byte,60> payload{};
    std::memcpy(payload.data(),position,12);
    std::memcpy(payload.data()+12,normal?normal:default_normal,12);
    auto id=static_cast<std::uint32_t>(vertices_.allocate(payload.data()));
    auto adj=std::make_unique<VertexAdjacency>();
    vertices_.record(id).adjacency=adj.get();
    vertices_.record(id).auxiliary.fill(1.0f);
    vertices_.record(id).flags&=~2u;
    adjacency_.push_back(std::move(adj));
    return id;
}
void Mesh::append_incident(VertexAdjacency& adj,std::uint32_t id,bool edge) {
    auto& count=edge?adj.edge_count:adj.triangle_count;
    auto& inline_ids=edge?adj.edges:adj.triangles;
    auto& overflow=edge?adj.edge_overflow:adj.triangle_overflow;
    if(count<7)inline_ids[count]=id;
    else {
        auto node=std::make_unique<AdjacencyNode>();node->id=id;node->unknown4=0;node->next=nullptr;
        auto* raw=node.get();nodes_.push_back(std::move(node));
        if(!overflow)overflow=raw;
        else {auto* tail=overflow;while(tail->next)tail=tail->next;tail->next=raw;}
    }
    ++count;
}
void Mesh::connect_edge(std::uint32_t triangle,std::uint32_t a,std::uint32_t b) {
    if(b<a)std::swap(a,b);
    auto key=std::make_pair(a,b);auto found=edge_index_.find(key);
    if(found==edge_index_.end()) {
        const std::uint32_t payload[]={a,b,triangle,0xffffffffu};
        auto id=static_cast<std::uint32_t>(edges_.allocate(payload));
        edge_index_.emplace(key,id);
        append_incident(*vertices_.record(a).adjacency,id,true);
        append_incident(*vertices_.record(b).adjacency,id,true);
        nonmanifold_edges_.erase(id);
        extra_edge_triangles_.erase(id);
    } else {
        auto id=found->second;auto& record=edges_.record(id);
        if(record.triangles[1]!=0xffffffffu) {
            nonmanifold_edges_.insert(id);
            extra_edge_triangles_[id].push_back(record.triangles[1]);
        }
        record.triangles[1]=triangle;
    }
}
std::uint32_t Mesh::append_triangle(std::uint32_t a,std::uint32_t b,std::uint32_t c) {
    auto header=view();
    if(!vertex_slot_is_live(header,a)||!vertex_slot_is_live(header,b)||!vertex_slot_is_live(header,c))
        throw std::invalid_argument("triangle vertex is not live");
    if(a==b||a==c||b==c)throw std::invalid_argument("triangle repeats a vertex");
    const std::uint32_t payload[]={a,b,c,0,0,0xffffffffu};
    auto id=static_cast<std::uint32_t>(triangles_.allocate(payload));
    for(auto vertex:{a,b,c}) {
        auto& record=vertices_.record(vertex);++record.reference_count;
        append_incident(*record.adjacency,id,false);
    }
    connect_edge(id,a,b);connect_edge(id,b,c);connect_edge(id,c,a);
    return id;
}
VertexStorageHeader Mesh::view() const {
    VertexStorageHeader header{};
    const auto& v=vertices_.state();const auto& t=triangles_.state();
    header.block_size=v.block_size;header.last_vertex_block=v.last_block;header.blocks=v.begin;
    header.triangle_block_size=t.block_size;header.last_triangle_block=t.last_block;header.triangle_blocks=t.begin;
    return header;
}

std::vector<std::uint32_t> Mesh::boundary_edge_ids() const {
    std::vector<std::uint32_t> ids;
    for(std::uint32_t id=0;id<edges_.extent();++id) {
        const auto& edge=edges_.record(id);
        if(edge.reference_count>0 && edge.reference_count!=0x7fffffff && edge.triangles[1]==0xffffffffu)
            ids.push_back(id);
    }
    return ids;
}
std::uint32_t Mesh::import_problem_edge_count() const {
    return static_cast<std::uint32_t>(boundary_edge_ids().size()+nonmanifold_edges_.size());
}
std::vector<std::vector<std::uint32_t>> Mesh::boundary_loops() const {
    const auto boundary=boundary_edge_ids();std::set<std::uint32_t> remaining(boundary.begin(),boundary.end());
    std::vector<std::vector<std::uint32_t>> loops;
    while(!remaining.empty()) {
        auto seed=*remaining.begin();remaining.erase(seed);const auto& edge=edges_.record(seed);
        auto a=edge.vertices[0],b=edge.vertices[1];
        auto triangle=edge.triangles[0]!=0xffffffffu?edge.triangles[0]:edge.triangles[1];
        const auto& face=triangles_.record(triangle).vertices;bool forward=false;
        for(unsigned i=0;i<3;++i)if(face[i]==a && face[(i+1)%3]==b)forward=true;
        std::vector<std::uint32_t> loop=forward?std::vector<std::uint32_t>{a,b}:std::vector<std::uint32_t>{b,a};
        auto current=loop.back();bool emit=true;
        // The original guard emits stalled/open walks after exhausting its
        // retry limit. Avoid repeating identical failed searches here.
        for(unsigned steps=1;steps<=100000;++steps) {
            const auto& adj=*vertices_.record(current).adjacency;std::uint32_t candidate=0xffffffffu;
            auto* node=adj.edge_overflow;
            for(unsigned i=0;i<adj.edge_count;++i) {
                auto id=i<7?adj.edges[i]:node->id;
                if(i>=7)node=node->next;
                if(remaining.count(id)){candidate=id;break;}
            }
            if(candidate==0xffffffffu)break;
            const auto& next=edges_.record(candidate);current=next.vertices[0]==current?next.vertices[1]:next.vertices[0];
            if(current!=loop.front())loop.push_back(current);
            remaining.erase(candidate);
            if(current==loop.front()){emit=steps!=100000;break;}
        }
        if(emit)loops.push_back(std::move(loop));
    }
    return loops;
}
std::vector<std::vector<std::uint32_t>> Mesh::split_boundary_loops(
    const std::vector<std::vector<std::uint32_t>>& walks) const {
    std::vector<std::vector<std::uint32_t>> result;
    for(const auto& walk:walks) {
        auto start=result.size();result.push_back(walk);
        for(auto index=start;index<result.size();) {
            const auto& loop=result[index];std::size_t first=loop.size(),second=loop.size();
            for(std::size_t i=0;i<loop.size() && first==loop.size();++i)
                for(std::size_t j=i+1;j<loop.size();++j)
                    if(loop[i]==loop[j]){first=i;second=j;break;}
            if(first!=loop.size() && loop[first]!=0xffffffffu) {
                std::vector<std::uint32_t> outside(loop.begin(),loop.begin()+first);
                outside.insert(outside.end(),loop.begin()+second,loop.end());
                std::vector<std::uint32_t> inside(loop.begin()+first,loop.begin()+second);
                result[index]=std::move(outside);result.push_back(std::move(inside));
                continue;
            }
            auto& oriented=result[index];
            if(oriented.size()>=2) {
                auto a=oriented[0],b=oriented[1];auto key=std::minmax(a,b);
                auto found=edge_index_.find({key.first,key.second});
                if(found!=edge_index_.end()) {
                    const auto& edge=edges_.record(found->second);
                    auto tid=edge.triangles[0]!=0xffffffffu?edge.triangles[0]:edge.triangles[1];
                    if(tid!=0xffffffffu) {
                        const auto& face=triangles_.record(tid).vertices;
                        for(unsigned i=0;i<3;++i)if(face[i]==a) {
                            if(face[(i+2)%3]==b)std::reverse(oriented.begin(),oriented.end());
                            break;
                        }
                    }
                }
            }
            ++index;
        }
    }
    return result;
}

std::size_t Mesh::fill_triangular_boundary_loops() {
    auto loops=split_boundary_loops(boundary_loops());std::size_t count=0;
    for(const auto& loop:loops)if(loop.size()==3) {
        append_triangle(loop[2],loop[1],loop[0]);++count;
    }
    return count;
}

}

#include "vertex_access.hpp"
namespace meshmixer::recovered {
template<class Output>
static void read(const VertexStorageHeader& mesh, std::uint32_t id, Output* position, Output* normal) {
    const auto& record = mesh.blocks[id / mesh.block_size].records[id % mesh.block_size];
    for (unsigned axis = 0; axis != 3; ++axis) position[axis] = static_cast<Output>(record.position[axis]);
    if (normal)
        for (unsigned axis = 0; axis != 3; ++axis) normal[axis] = static_cast<Output>(record.normal[axis]);
}
void read_vertex(const VertexStorageHeader& mesh, std::uint32_t id, float* p, float* n) { read(mesh,id,p,n); }
void read_vertex(const VertexStorageHeader& mesh, std::uint32_t id, double* p, double* n) { read(mesh,id,p,n); }

std::uint64_t vertex_storage_extent(const VertexStorageHeader& mesh) {
    if (mesh.last_vertex_block == -1) return 0;
    const auto prefix = mesh.block_size * static_cast<std::uint32_t>(mesh.last_vertex_block);
    return static_cast<std::uint64_t>(prefix) + mesh.blocks[mesh.last_vertex_block].used;
}
std::uint64_t triangle_storage_extent(const VertexStorageHeader& mesh) {
    if (mesh.last_triangle_block == -1) return 0;
    const auto prefix = mesh.triangle_block_size * static_cast<std::uint32_t>(mesh.last_triangle_block);
    return static_cast<std::uint64_t>(prefix) + mesh.triangle_blocks[mesh.last_triangle_block].used;
}
const std::uint32_t* triangle_vertices(const VertexStorageHeader& mesh, std::uint32_t id) {
    return mesh.triangle_blocks[id / mesh.triangle_block_size].records[id % mesh.triangle_block_size].vertices.data();
}
void read_triangle(const VertexStorageHeader& mesh, std::uint32_t id, std::uint32_t* vertices) {
    const auto* source = triangle_vertices(mesh,id);
    for (unsigned i=0; i<3; ++i) vertices[i]=source[i];
}

bool vertex_slot_is_live(const VertexStorageHeader& mesh, std::uint32_t id) {
    if (id >= vertex_storage_extent(mesh)) return false;
    const auto ref = mesh.blocks[id / mesh.block_size].records[id % mesh.block_size].reference_count;
    return ref > 0 && ref != 0x7fffffff;
}
bool triangle_slot_is_live(const VertexStorageHeader& mesh, std::uint32_t id) {
    if (id >= triangle_storage_extent(mesh)) return false;
    const auto ref = mesh.triangle_blocks[id / mesh.triangle_block_size].records[id % mesh.triangle_block_size].reference_count;
    return ref > 0 && ref != 0x7fffffff;
}
}

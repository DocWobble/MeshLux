#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace meshmixer::recovered {
// Names are reconstructed. Vertex layout derives from VFTriangleMesh slots 1 and 2:
// 0x1405cb960 (double outputs), 0x1405cb900 (float outputs).
// Input image SHA256: 73a5b989e2b5dfae4577f85a15c2d95668249f4759179bf4717d82fdef69e03b
struct AdjacencyNode {
    std::uint32_t id;
    std::uint32_t unknown4;
    AdjacencyNode* next;
};
struct VertexAdjacency {
    std::array<std::uint32_t,7> triangles{};
    std::uint32_t triangle_count=0;
    AdjacencyNode* triangle_overflow=nullptr;
    std::array<std::uint32_t,7> edges{};
    std::uint32_t edge_count=0;
    AdjacencyNode* edge_overflow=nullptr;
};
static_assert(sizeof(VertexAdjacency)==0x50);
static_assert(offsetof(VertexAdjacency,edge_count)==0x44);
struct EdgeRecord {
    std::int32_t reference_count;
    std::array<std::uint32_t,2> vertices;
    std::array<std::uint32_t,2> triangles;
};
static_assert(sizeof(EdgeRecord)==0x14);
struct VertexRecord {
    std::int32_t reference_count;
    std::array<std::byte, 4> unknown_prefix;
    std::array<float, 3> position;
    std::array<float, 3> normal;
    std::array<std::byte,8> unknown32;
    std::array<float,4> auxiliary;
    VertexAdjacency* adjacency;
    std::uint32_t flags;
    std::array<std::byte,4> unknown68;
};
template<class Record> struct RecordBlock {
    const Record* records;
    std::uint64_t capacity;
    std::uint64_t used;
};
using VertexBlock = RecordBlock<VertexRecord>;
struct TriangleRecord {
    std::int32_t reference_count;
    std::array<std::uint32_t, 3> vertices;
    std::array<std::byte, 12> unknown_tail;
};
using TriangleBlock = RecordBlock<TriangleRecord>;
struct VertexStorageHeader {
    std::array<std::byte, 0xf0> unknown_prefix;
    std::uint32_t block_size;
    std::int32_t last_vertex_block;
    const VertexBlock* blocks;
    std::array<std::byte, 0x58> unknown_middle;
    std::uint32_t triangle_block_size;
    std::int32_t last_triangle_block;
    const TriangleBlock* triangle_blocks;
};
static_assert(sizeof(VertexRecord) == 0x48);
static_assert(offsetof(VertexRecord,adjacency)==0x38);
static_assert(offsetof(VertexRecord,flags)==0x40);
static_assert(offsetof(VertexRecord, position) == 8);
static_assert(offsetof(VertexRecord, normal) == 0x14);
static_assert(sizeof(VertexBlock) == 0x18);
static_assert(sizeof(TriangleRecord) == 0x1c);
static_assert(offsetof(TriangleRecord, vertices) == 4);
static_assert(offsetof(VertexBlock, used) == 0x10);
static_assert(offsetof(VertexStorageHeader, triangle_block_size) == 0x158);
static_assert(offsetof(VertexStorageHeader, triangle_blocks) == 0x160);
static_assert(offsetof(VertexStorageHeader, block_size) == 0xf0);
static_assert(offsetof(VertexStorageHeader, blocks) == 0xf8);

// Matches the original valid-input contract: nonzero block_size and an allocated
// record for id. These accessors do not check liveness. Full mesh ownership
// and allocation are not implemented here.
void read_vertex(const VertexStorageHeader&, std::uint32_t id, float* position, float* normal);
void read_vertex(const VertexStorageHeader&, std::uint32_t id, double* position, double* normal);
// High-water sizes, not live vertex/triangle counts. Recovered from 0x1400f0e50
// and 0x1400f0e20. Slots may include deleted records; validity is separate.
std::uint64_t vertex_storage_extent(const VertexStorageHeader&);
std::uint64_t triangle_storage_extent(const VertexStorageHeader&);
// Recovered from 0x1405cab10 and 0x1400f0e80. No index validation in original.
void read_triangle(const VertexStorageHeader&, std::uint32_t id, std::uint32_t* vertices);
const std::uint32_t* triangle_vertices(const VertexStorageHeader&, std::uint32_t id);
// Storage helpers 0x1405d90f0 / 0x1405d9070: a live slot has an in-range ID
// and a positive reference count other than INT32_MAX. These are the inner
// storage predicates, before the public wrappers' invalid-ID checks.
bool vertex_slot_is_live(const VertexStorageHeader&, std::uint32_t id);
bool triangle_slot_is_live(const VertexStorageHeader&, std::uint32_t id);
}

#pragma once
#include "vertex_access.hpp"
#include <cstring>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <vector>
namespace meshmixer::recovered {
// Original reference-pool subobject layout used by 0x1405d89c0 (vertex) and
// 0x1405d8870 (triangle). Native ownership is separate from this observable
// state.
template <class Record> struct PoolState {
  std::uint64_t unknown0 = 0, unknown8 = 0;
  std::uint32_t block_size = 0;
  std::int32_t last_block = -1;
  RecordBlock<Record> *begin = nullptr;
  RecordBlock<Record> *end = nullptr;
  RecordBlock<Record> *capacity = nullptr;
  std::uint64_t unknown30 = 0;
  std::uint64_t live_count = 0;
  std::uint32_t free_head = 0x7fffffff;
  std::uint32_t unknown44 = 0;
};
static_assert(sizeof(PoolState<VertexRecord>) == 0x48);
static_assert(offsetof(PoolState<VertexRecord>, block_size) == 0x10);
static_assert(offsetof(PoolState<VertexRecord>, live_count) == 0x38);
static_assert(offsetof(PoolState<VertexRecord>, free_head) == 0x40);

// Reconstructs allocation and unshared-slot release for valid payloads.
// Observer updates and full VFTriangleMesh ownership are separate operations.
template <class Record> class RecordPool {
  static constexpr bool vertex = std::is_same_v<Record, VertexRecord>;
  static_assert(vertex || std::is_same_v<Record, TriangleRecord> ||
                std::is_same_v<Record, EdgeRecord>);
  PoolState<Record> state_;
  std::vector<std::unique_ptr<Record[]>> storage_;
  std::vector<RecordBlock<Record>> blocks_;
  void sync() {
    state_.begin = blocks_.data();
    state_.end = state_.begin + blocks_.size();
    state_.capacity = state_.begin + blocks_.capacity();
  }
  Record &append_record() {
    if (state_.last_block == -1) {
      if (blocks_.empty())
        add_block();
      state_.last_block = 0;
      blocks_[0].used = 0;
    } else if (blocks_[state_.last_block].used ==
               blocks_[state_.last_block].capacity) {
      if (static_cast<std::size_t>(state_.last_block + 1) == blocks_.size())
        add_block();
      ++state_.last_block;
    }
    auto &block = blocks_[state_.last_block];
    return const_cast<Record *>(block.records)[block.used++];
  }
  void add_block() {
    const auto count = blocks_.size() + 1;
    if (count > blocks_.capacity()) {
      auto capacity = blocks_.capacity() + blocks_.capacity() / 2;
      blocks_.reserve(capacity < count ? count : capacity);
    }
    auto records = std::make_unique<Record[]>(state_.block_size);
    blocks_.push_back({records.get(), state_.block_size, 0});
    storage_.push_back(std::move(records));
    sync();
  }

public:
  static constexpr std::size_t payload_size = vertex ? 60 : sizeof(Record) - 4;
  static constexpr std::size_t payload_offset = vertex ? 8 : 4;
  explicit RecordPool(std::uint32_t block_size) {
    if (!block_size)
      throw std::invalid_argument("block size must be nonzero");
    state_.block_size = block_size;
  }
  RecordPool(const RecordPool &) = delete;
  PoolState<Record> &state() { return state_; }
  const PoolState<Record> &state() const { return state_; }
  Record &record(std::uint32_t id) {
    return const_cast<Record *>(
        blocks_[id / state_.block_size].records)[id % state_.block_size];
  }
  const Record &record(std::uint32_t id) const {
    return blocks_[id / state_.block_size].records[id % state_.block_size];
  }
  std::uint64_t extent() const {
    if (state_.last_block == -1)
      return 0;
    return static_cast<std::uint64_t>(
               state_.block_size *
               static_cast<std::uint32_t>(state_.last_block)) +
           blocks_[state_.last_block].used;
  }
  // Retire an unshared owned slot without moving any other records.
  void release(std::uint32_t id) {
    if (id >= extent() || record(id).reference_count != 1)
      throw std::logic_error(
          "Cannot release a referenced or invalid pool slot");
    record(id).reference_count = static_cast<std::int32_t>(~state_.free_head);
    state_.free_head = id;
    --state_.live_count;
  }
  std::uint64_t allocate(const void *payload) {
    ++state_.live_count;
    auto id = state_.free_head;
    Record *target;
    if (id == 0x7fffffff) {
      target = &append_record();
      const auto next = extent() - 1;
      id = static_cast<std::uint32_t>(next);
      target->reference_count = 1;
      std::memcpy(reinterpret_cast<std::byte *>(target) + payload_offset,
                  payload, payload_size);
      if constexpr (vertex)
        return id;
      else
        return next;
    }
    target = &record(id);
    std::uint32_t old;
    std::memcpy(&old, &target->reference_count, 4);
    if (old < 0x7fffffff)
      throw std::logic_error("free-list slot is live");
    target->reference_count = 1;
    std::memcpy(reinterpret_cast<std::byte *>(target) + payload_offset, payload,
                payload_size);
    state_.free_head = (old & 0x80000000u) ? ~old : old;
    return id;
  }
};
} // namespace meshmixer::recovered

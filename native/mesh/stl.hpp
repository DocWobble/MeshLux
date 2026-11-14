#pragma once
#include "mesh.hpp"
#include <ostream>
#include <istream>
namespace meshmixer::recovered {
// Reconstructed from 0x140581f30, preserving its double-precision operation order.
std::array<float,3> facet_normal(const float* a,const float* b,const float* c);
// Reconstructed identity-transform path of binary STL writer 0x1405ac6a0.
// Multiple objects use its one-header/multiple-counted-sections representation.
void write_binary_stl(std::ostream&,const std::vector<const Mesh*>& objects);
// Binary reader 0x1405a4500 with strategy field 0 (NoWeld), followed by the
// corresponding conversion branch in 0x14059a550. Other strategies remain separate.
std::vector<std::unique_ptr<Mesh>> read_binary_stl_unwelded(std::istream&);
}

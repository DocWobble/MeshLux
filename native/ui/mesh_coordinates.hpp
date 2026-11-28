#pragma once
#include <QMatrix4x4>
namespace mesh_coordinates {
// Exact signed permutations avoid cumulative quarter-turn cosine residues.
inline QMatrix4x4 importRotation(){return QMatrix4x4(1,0,0,0, 0,0,1,0, 0,-1,0,0, 0,0,0,1);}
inline QMatrix4x4 exportRotation(){return importRotation().transposed();}
}

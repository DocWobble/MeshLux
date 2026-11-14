#pragma once
#include "stl.hpp"
#include <QtWidgets>
#include <QVector3D>
#include <QMatrix4x4>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <memory>
#include <vector>
using meshmixer::recovered::Mesh;
struct Object {QString name;std::shared_ptr<Mesh> mesh;bool visible=true;};

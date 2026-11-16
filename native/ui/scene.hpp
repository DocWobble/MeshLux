#pragma once
#include "stl.hpp"
#include "mesh_io.hpp"
#include "editing.hpp"
#include <QtWidgets>
#include <QVector3D>
#include <QMatrix4x4>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <memory>
#include <vector>
using meshmixer::recovered::Mesh;
struct Object {
    QString name;
    std::shared_ptr<Mesh> mesh;
    bool visible = true;
    QUuid id = QUuid::createUuid();
    QMatrix4x4 transform;
    meshmixer::recovered::FaceSelection selectedFaces;
    QStringList importNotices;
};

struct SceneState {
    std::vector<Object> objects;
    int selected = -1;
    std::set<int> selectedObjects;
    float yaw = -28;
    float pitch = 22;
    float zoom = 1;
    QPointF pan;
    bool wire = false;
    bool grid = true;
    bool surfaceMode = false;
    QVector3D frameCenter;
    float frameExtent = 1;
};

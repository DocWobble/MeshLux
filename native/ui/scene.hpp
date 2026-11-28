#pragma once
#include "stl.hpp"
#include "mesh_io.hpp"
#include "editing.hpp"
#include "alignment.hpp"
#include <QtWidgets>
#include <QVector3D>
#include <QMatrix4x4>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <memory>
#include <optional>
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

// In-memory operation context, carried by history entries rather than project files.
struct PlaneCutSession {
    std::array<double,3> origin{}, normal{0,1,0};
    bool fill = true;
    int side = 0;
    QUuid object;
};
struct AlignSession {
    QUuid object;
    int source=2,destination=2,up=0,mode=1;
    bool flip=false;
    double roll=0;
    std::array<double,3> planePoint{},planeNormal{0,1,0};
    std::optional<alignment::Frame> pickedSource,pickedDestination;
};
struct ExtrudeSession {QUuid object;double distance=.1;int direction=1,end=0;unsigned segments=3;};
struct SceneState {
    bool flipZY=false;
    std::optional<PlaneCutSession> resumePlaneCut;
    std::optional<AlignSession> resumeAlign;
    std::optional<ExtrudeSession> resumeExtrude;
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

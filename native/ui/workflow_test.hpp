#pragma once
#include "window.hpp"

inline void exerciseSceneState(Window& window, const QString& directory,
                               const std::function<void(bool,const char*)>& require) {
    window.select(0);
    const auto identity = window.objects[0].id;
    const auto originalTransform = window.objects[0].transform;
    const auto historySize = window.history.size();
    auto editDialog = [](bool accept) {
        QTimer::singleShot(0, [accept] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!dialog) qFatal("Transform dialog did not open");
            auto controls = dialog->findChildren<QDoubleSpinBox*>();
            if(controls.size()!=7) qFatal("Transform dialog controls missing");
            controls[0]->setValue(12);
            controls[6]->setValue(2);
            if(accept) dialog->accept(); else dialog->reject();
        });
    };
    editDialog(false);
    window.transformAction->trigger();
    require(window.objects[0].transform==originalTransform,"Cancelled transform changed object");
    require(window.history.size()==historySize,"Cancelled transform changed history");
    editDialog(true);
    window.transformAction->trigger();
    auto editedTransform = window.objects[0].transform;
    require(editedTransform!=originalTransform,"Accepted transform had no effect");
    window.undoAction->trigger();
    require(window.objects[0].transform==originalTransform,"Undo did not restore transform");
    window.redoAction->trigger();
    require(window.objects[0].transform==editedTransform,"Redo did not restore transform");
    require(window.objects[0].id==identity,"Transform history changed object identity");
    require(window.save(directory+"/transformed.stl"),"Transformed export failed");
    std::ifstream exported((directory+"/transformed.stl").toStdString(),std::ios::binary);
    auto meshes=meshmixer::recovered::read_binary_stl_unwelded(exported);
    const auto& mesh=*window.objects[0].mesh;
    auto vertexId=mesh.triangle_pool().record(0).vertices[0];
    const auto& position=mesh.vertex_pool().record(vertexId).position;
    auto expected=editedTransform.map(QVector3D(position[0],position[1],position[2]));
    const auto& actual=meshes[0]->vertex_pool().record(0).position;
    require((expected-QVector3D(actual[0],actual[1],actual[2])).length()<.00001f,
            "Exported coordinates do not include scene transform");
    window.list->item(1)->setCheckState(Qt::Unchecked);
    window.list->item(0)->setText("Saved tetrahedron");
    window.viewport->yaw=42;
    window.viewport->pan=QPointF(17,-9);
    const auto saved=window.state();
    const auto path=directory+"/intermediate.meshlux";
    require(window.saveProject(path,false),"Project save failed");
    Window reopened;
    require(reopened.openProject(path,false),"Project reopen failed");
    require(reopened.objects.size()==2,"Project lost objects");
    if(reopened.objects.size()!=2) return;
    require(reopened.objects[0].id==identity,"Project lost object identity");
    require(reopened.objects[0].transform==editedTransform,"Project lost transform");
    require(reopened.objects[0].name=="Saved tetrahedron","Project lost object name");
    require(!reopened.objects[1].visible,"Project lost visibility");
    require(reopened.viewport->selected==0 && reopened.viewport->yaw==42 &&
            reopened.viewport->pan==saved.pan && reopened.viewport->frameCenter==saved.frameCenter &&
            reopened.viewport->frameExtent==saved.frameExtent,"Project lost selection or view state");
    require(scene_io::encodeMesh(*reopened.objects[0].mesh)==scene_io::encodeMesh(*window.objects[0].mesh),
            "Project changed mesh geometry or attributes");
    require(reopened.save(directory+"/reopened.stl"),"Reopened project export failed");
    QFile first(directory+"/transformed.stl"),second(directory+"/reopened.stl");
    first.open(QIODevice::ReadOnly);second.open(QIODevice::ReadOnly);
    require(first.readAll()==second.readAll(),"Save/reopen changed exported geometry");
    reopened.checkpoint();
    reopened.objects[0].transform.translate(5,0,0);
    require(reopened.saveProject(directory+"/variant.meshlux",false),"Variant project save failed");
    require(reopened.save(directory+"/variant.stl"),"Variant export failed");
    require(reopened.openProject(path,false),"Earlier project cannot be revisited");
    require(reopened.objects[0].transform==editedTransform,"Earlier project was overwritten by variant");
    QFile bad(directory+"/damaged.meshlux");bad.open(QIODevice::WriteOnly);bad.write("{\"format\":\"MeshLux\",\"version\":99}");bad.close();
    require(!reopened.openProject(bad.fileName(),false),"Unsupported project version accepted");
    require(reopened.objects[0].id==identity && reopened.objects[0].transform==editedTransform,
            "Failed project open changed existing scene");
}

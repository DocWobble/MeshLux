#pragma once
#include "window.hpp"
#include "hollow.hpp"
#include <atomic>
#include <future>
inline void Window::hollowDialog() {
    using namespace meshmixer::recovered;
    const int index=viewport->selected;
    if(activeToolDialog || index<0 || viewport->selectedObjects.size()!=1)return;
    const auto original=objects[index];
    QDialog dialog(this);dialog.setObjectName("hollowDialog");dialog.setWindowTitle("Hollow");
    auto layout=new QFormLayout(&dialog);
    auto thickness=new QDoubleSpinBox;thickness->setObjectName("hollowThickness");thickness->setDecimals(6);thickness->setRange(.000001,1e6);thickness->setValue(2);
    layout->addRow("Nominal wall thickness (world units)",thickness);
    auto accuracy=new QSpinBox;accuracy->setObjectName("hollowAccuracy");accuracy->setRange(8,256);accuracy->setValue(128);layout->addRow("Solid resolution",accuracy);
    auto density=new QSpinBox;density->setObjectName("hollowDensity");density->setRange(8,256);density->setValue(128);layout->addRow("Mesh resolution",density);
    auto radius=new QDoubleSpinBox;radius->setObjectName("holeRadius");radius->setDecimals(6);radius->setRange(.000001,1e6);radius->setValue(2);layout->addRow("Hole radius (all holes)",radius);
    auto depth=new QDoubleSpinBox;depth->setObjectName("holeDepth");depth->setDecimals(6);depth->setRange(.000001,1e6);depth->setValue(8);layout->addRow("Hole depth (all holes)",depth);
    auto place=new QCheckBox("Click surface to place escape holes");place->setObjectName("hollowPlaceHole");layout->addRow(place);
    auto remove=new QPushButton("Remove last hole");remove->setObjectName("hollowRemoveHole");layout->addRow(remove);
    auto holesLabel=new QLabel("0 escape holes");holesLabel->setObjectName("hollowHoles");layout->addRow(holesLabel);
    auto update=new QPushButton("Update preview");update->setObjectName("hollowUpdate");layout->addRow(update);
    auto message=new QLabel("Preserves the outer surface and removes an inward cavity. Nominal thickness depends on resolution; inspect the export before fabrication.");
    message->setObjectName("hollowStatus");message->setWordWrap(true);message->setTextFormat(Qt::PlainText);layout->addRow(message);
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);buttons->button(QDialogButtonBox::Ok)->setText("Accept");buttons->button(QDialogButtonBox::Ok)->setEnabled(false);layout->addRow(buttons);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    std::vector<EscapeHole> holes;
    std::shared_ptr<Mesh> edited;
    std::future<HollowResult> task;
    auto cancelled=std::make_shared<std::atomic<bool>>(false);
    QTimer poll;
    auto restore=[&]{objects[index]=original;viewport->update();};
    auto markers=[&]{viewport->surfaceMarkers.clear();for(const auto& hole:holes)viewport->surfaceMarkers.push_back({QVector3D(hole.center[0],hole.center[1],hole.center[2]),float(radius->value())});viewport->update();};
    auto invalidate=[&]{restore();edited.reset();buttons->button(QDialogButtonBox::Ok)->setEnabled(false);markers();};
    auto controls=[&](bool enabled){
        for(auto control:std::vector<QWidget*>{thickness,accuracy,density,radius,depth,place,remove,update})control->setEnabled(enabled);
        viewport->placementMode=enabled && place->isChecked();
    };
    connect(place,&QCheckBox::toggled,&dialog,[&](bool on){viewport->placementMode=on;viewport->update();});
    connect(remove,&QPushButton::clicked,&dialog,[&]{if(!holes.empty())holes.pop_back();holesLabel->setText(QString("%1 escape holes").arg(holes.size()));invalidate();});
    for(auto control:{thickness,radius,depth})connect(control,qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&](double){invalidate();});
    for(auto control:{accuracy,density})connect(control,qOverload<int>(&QSpinBox::valueChanged),&dialog,[&](int){invalidate();});
    viewport->surfacePointPicked=[&](Viewport::SurfaceHit hit){
        if(hit.object!=index || holes.size()>=64)return;
        const auto& object=objects[index];const auto& face=object.mesh->triangle_pool().record(hit.triangle);
        QVector3D p[3];for(int k=0;k<3;++k){auto& v=object.mesh->vertex_pool().record(face.vertices[k]).position;p[k]=object.transform.map(QVector3D(v[0],v[1],v[2]));}
        auto normal=QVector3D::crossProduct(p[1]-p[0],p[2]-p[0]).normalized();
        if(object.transform.determinant()<0)normal=-normal;
        auto point=object.transform.map(hit.point);
        holes.push_back({{point.x(),point.y(),point.z()},{-normal.x(),-normal.y(),-normal.z()},radius->value(),depth->value()});
        holesLabel->setText(QString("%1 escape holes").arg(holes.size()));invalidate();
    };
    connect(update,&QPushButton::clicked,&dialog,[&]{
        if(task.valid())return;
        invalidate();controls(false);message->setText("Computing cavity and escape channels…");cancelled->store(false);
        HollowOptions options;options.wall_thickness=thickness->value();options.solid_accuracy=accuracy->value();options.mesh_density=density->value();options.holes=holes;
        for(auto& hole:options.holes){hole.radius=radius->value();hole.depth=depth->value();}
        options.cancelled=[cancelled]{return cancelled->load();};
        try{task=std::async(std::launch::async,[original,options]{auto source=scene_io::transformedMesh(original);return hollow_mesh(*source,options);});poll.start(20);}
        catch(const std::exception& error){controls(true);message->setText(error.what());}
    });
    connect(&poll,&QTimer::timeout,&dialog,[&]{
        if(!task.valid() || task.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
        poll.stop();
        try{
            auto result=task.get();edited=std::shared_ptr<Mesh>(std::move(result.mesh));
            objects[index].mesh=edited;objects[index].transform.setToIdentity();objects[index].selectedFaces.clear();
            message->setText(QString("Cavity volume: %1. %2 triangles. %3 escape holes. Inspect nominal wall thickness independently.").arg(result.cavity_volume).arg(edited->triangle_pool().state().live_count).arg(holes.size()));
            buttons->button(QDialogButtonBox::Ok)->setEnabled(true);
        }catch(const std::exception& error){restore();edited.reset();message->setText(error.what());}
        controls(true);viewport->update();
    });
    const bool accepted=runToolDialog(dialog)==QDialog::Accepted;
    cancelled->store(true);poll.stop();
    if(task.valid()){try{task.get();}catch(const std::exception&){}}
    viewport->placementMode=false;viewport->surfacePointPicked={};viewport->surfaceMarkers.clear();restore();
    if(accepted && edited){checkpoint();Object result;result.name=original.name+" (hollow)";result.mesh=edited;objects[index].visible=false;objects.push_back(std::move(result));refresh(int(objects.size())-1);}
    updateProperties();viewport->update();
}

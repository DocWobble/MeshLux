#pragma once
#include "window.hpp"
#include "plane_cut.hpp"
#include <atomic>
#include <future>
inline void Window::planeCutDialog(const PlaneCutSession* resumed){
    using namespace meshmixer::recovered;
    const int index=viewport->selected;if(activeToolDialog || index<0 || viewport->selectedObjects.size()!=1)return;
    const auto original=objects[index];const auto scene=objects;
    if(resumed && resumed->object!=original.id)return;
    const auto oldProperties=properties->text(),oldCounts=counts->text();
    InspectionTransform transform;for(int k=0;k<16;++k)transform[k]=original.transform.constData()[k];const auto bounds=inspect_mesh(*original.mesh,transform);
    QDialog dialog(this);dialog.setWindowTitle("Plane Cut");dialog.setObjectName("planeCutDialog");auto layout=new QFormLayout(&dialog);
    dialog.setProperty("resumedPlaneCut",resumed!=nullptr);
    if(resumed)for(const auto& key:{QKeySequence("Ctrl+Y"),QKeySequence("Ctrl+Shift+Z")}){
        auto shortcut=new QShortcut(key,&dialog);
        connect(shortcut,&QShortcut::activated,&dialog,[this]{redoAction->trigger();});
    }
    auto side=new QComboBox;side->setObjectName("cutSide");side->addItems({"Keep positive side","Keep negative side","Keep both halves"});layout->addRow("Cut",side);
    auto fill=new QCheckBox("Fill cut surfaces (closed inputs)");fill->setObjectName("cutFill");fill->setChecked(true);layout->addRow(fill);
    std::array<QDoubleSpinBox*,3> origin,normal;
    for(int k=0;k<3;++k){origin[k]=new QDoubleSpinBox;origin[k]->setObjectName(QString("cutOrigin%1").arg(k));origin[k]->setDecimals(6);origin[k]->setRange(-1e30,1e30);origin[k]->setValue((bounds.minimum[k]+bounds.maximum[k])*.5);layout->addRow(QString("Plane origin %1 (world)").arg(QString("XYZ")[k]),origin[k]);}
    for(int k=0;k<3;++k){normal[k]=new QDoubleSpinBox;normal[k]->setObjectName(QString("cutNormal%1").arg(k));normal[k]->setDecimals(6);normal[k]->setRange(-1e6,1e6);normal[k]->setValue(k==1?1:0);layout->addRow(QString("Plane normal %1").arg(QString("XYZ")[k]),normal[k]);}
    auto presets=new QWidget;auto row=new QHBoxLayout(presets);row->setContentsMargins(0,0,0,0);
    for(int axis=0;axis<3;++axis){auto button=new QPushButton(QString("%1 axis").arg(QString("XYZ")[axis]));row->addWidget(button);connect(button,&QPushButton::clicked,&dialog,[&,axis]{for(int k=0;k<3;++k)normal[k]->setValue(k==axis?1:0);});}
    auto reverse=new QPushButton("Flip normal");reverse->setObjectName("cutFlip");row->addWidget(reverse);connect(reverse,&QPushButton::clicked,&dialog,[&]{for(auto value:normal)value->setValue(-value->value());});layout->addRow(presets);
    auto update=new QPushButton("Update preview");update->setObjectName("cutUpdate");layout->addRow(update);
    auto message=new QLabel("Positive means in the normal's direction. No Fill also supports open surfaces. Keep Both creates two editable objects.");message->setObjectName("cutStatus");message->setWordWrap(true);message->setTextFormat(Qt::PlainText);layout->addRow(message);
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);buttons->button(QDialogButtonBox::Ok)->setText("Accept");buttons->button(QDialogButtonBox::Ok)->setEnabled(false);layout->addRow(buttons);
    if(resumed){side->setCurrentIndex(resumed->side);fill->setChecked(resumed->fill);for(int k=0;k<3;++k){origin[k]->setValue(resumed->origin[k]);normal[k]->setValue(resumed->normal[k]);}}
    connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    std::future<PlaneCutResult> task;auto cancelled=std::make_shared<std::atomic<bool>>(false);QTimer poll;std::vector<Object> edited;
    auto restore=[&]{objects=scene;viewport->selected=index;viewport->selectedObjects={index};properties->setText(oldProperties);counts->setText(oldCounts);viewport->update();};
    auto guide=[&]{viewport->guideSegments.clear();QVector3D point(origin[0]->value(),origin[1]->value(),origin[2]->value()),n(normal[0]->value(),normal[1]->value(),normal[2]->value());
        if(n.lengthSquared()>0){n.normalize();auto u=QVector3D::crossProduct(n,std::abs(n.x())<.8?QVector3D(1,0,0):QVector3D(0,1,0)).normalized();auto v=QVector3D::crossProduct(n,u);
            double diagonal=0;for(int k=0;k<3;++k)diagonal+=std::pow(bounds.maximum[k]-bounds.minimum[k],2);const float radius=std::sqrt(diagonal)*.6;
            const std::array<QVector3D,4> points{point+(u+v)*radius,point+(u-v)*radius,point-(u+v)*radius,point+(-u+v)*radius};
            for(int k=0;k<4;++k)viewport->guideSegments.push_back({points[k],points[(k+1)%4]});viewport->guideSegments.push_back({point,point+n*radius*.5f});}viewport->update();};
    auto invalidate=[&]{restore();edited.clear();buttons->button(QDialogButtonBox::Ok)->setEnabled(false);guide();};
    auto controls=[&](bool enabled){side->setEnabled(enabled);fill->setEnabled(enabled);presets->setEnabled(enabled);update->setEnabled(enabled);for(auto control:origin)control->setEnabled(enabled);for(auto control:normal)control->setEnabled(enabled);};
    for(auto control:origin)connect(control,qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&](double){invalidate();});
    for(auto control:normal)connect(control,qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&](double){invalidate();});
    connect(side,qOverload<int>(&QComboBox::currentIndexChanged),&dialog,[&](int){invalidate();});connect(fill,&QCheckBox::toggled,&dialog,[&](bool){invalidate();});
    connect(update,&QPushButton::clicked,&dialog,[&]{if(task.valid())return;invalidate();controls(false);cancelled->store(false);message->setText("Cutting plane and constructing output surfaces…");
        PlaneCutOptions options;for(int k=0;k<3;++k){options.origin[k]=origin[k]->value();options.normal[k]=normal[k]->value();}options.fill=fill->isChecked();options.cancelled=[cancelled]{return cancelled->load();};
        try{task=std::async(std::launch::async,[original,options]{auto source=scene_io::transformedMesh(original);return plane_cut(*source,options);});poll.start(20);}
        catch(const std::exception& error){controls(true);message->setText(error.what());}
    });
    connect(&poll,&QTimer::timeout,&dialog,[&]{if(!task.valid() || task.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;poll.stop();
        try{auto result=task.get();std::vector<std::pair<std::shared_ptr<Mesh>,QString>> halves;
            if(side->currentIndex()!=1 && result.positive->triangle_pool().state().live_count)halves.push_back({std::shared_ptr<Mesh>(std::move(result.positive)),"positive"});
            if(side->currentIndex()!=0 && result.negative->triangle_pool().state().live_count)halves.push_back({std::shared_ptr<Mesh>(std::move(result.negative)),"negative"});
            if(halves.empty())throw std::runtime_error("The chosen side contains no surface geometry. Move or flip the plane.");
            edited=scene;for(unsigned k=0;k<halves.size();++k){Object object=original;object.mesh=halves[k].first;object.transform.setToIdentity();object.selectedFaces.clear();
                if(side->currentIndex()==2)object.name=original.name+" ("+halves[k].second+")";
                if(k==0)edited[index]=object;else{object.id=QUuid::createUuid();edited.push_back(std::move(object));}}
            objects=edited;viewport->update();buttons->button(QDialogButtonBox::Ok)->setEnabled(true);
            std::size_t triangles=0;for(const auto& half:halves)triangles+=half.first->triangle_pool().state().live_count;
            std::size_t sceneVertices=0,sceneTriangles=0;for(const auto& object:objects){sceneVertices+=object.mesh->vertex_pool().state().live_count;sceneTriangles+=object.mesh->triangle_pool().state().live_count;}
            counts->setText(QString("  %1 objects   |   %2 vertices   |   %3 triangles").arg(objects.size()).arg(sceneVertices).arg(sceneTriangles));
            properties->setText(QString("%1\n\nPlane Cut preview\n%2 result objects\n%3 output triangles").arg(original.name).arg(halves.size()).arg(triangles));
            message->setText(QString("%1 editable result object(s), %2 triangles. %3").arg(halves.size()).arg(triangles).arg(fill->isChecked()?"Cut surfaces are filled.":"Cut boundaries remain open."));
        }catch(const std::exception& error){restore();edited.clear();message->setText(error.what());}controls(true);
    });
    guide();if(resumed)QTimer::singleShot(0,&dialog,[update]{update->click();});
    const bool accepted=runToolDialog(dialog)==QDialog::Accepted;cancelled->store(true);poll.stop();if(task.valid()){try{task.get();}catch(const std::exception&){}}
    const bool redoRequested=dialog.property("redoCutRequested").toBool();
    if(resumed && !accepted && !redoRequested)future.clear();
    restore();viewport->guideSegments.clear();if(accepted && !edited.empty()){
        PlaneCutSession session;session.object=original.id;session.side=side->currentIndex();session.fill=fill->isChecked();
        for(int k=0;k<3;++k){session.origin[k]=origin[k]->value();session.normal[k]=normal[k]->value();}
        checkpoint();history.back().resumePlaneCut=session;objects=std::move(edited);refresh(index);
    }updateProperties();viewport->update();
    if(redoRequested)redoAction->trigger();
}

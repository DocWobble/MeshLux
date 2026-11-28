#pragma once
#include "window.hpp"
#include "extrude.hpp"
#include <atomic>
#include <future>
inline void Window::extrudeDialog(const ExtrudeSession* resumed){
    using namespace meshmixer::recovered;const int index=viewport->selected;
    if(activeToolDialog || index<0 || viewport->selectedObjects.size()!=1 || objects[index].selectedFaces.empty())return;
    const auto scene=objects;const auto original=objects[index];if(resumed && resumed->object!=original.id)return;
    const auto oldProperties=properties->text(),oldCounts=counts->text();
    QDialog dialog(this);dialog.setObjectName("extrudeDialog");dialog.setWindowTitle("Extrude region");dialog.setProperty("resumedExtrude",resumed!=nullptr);auto layout=new QFormLayout(&dialog);
    if(resumed)for(const auto& key:{QKeySequence("Ctrl+Y"),QKeySequence("Ctrl+Shift+Z")}){auto shortcut=new QShortcut(key,&dialog);connect(shortcut,&QShortcut::activated,&dialog,[this]{redoAction->trigger();});}
    auto distance=new QDoubleSpinBox;distance->setObjectName("extrudeDistance");distance->setDecimals(6);distance->setRange(-1e6,1e6);distance->setValue(resumed?resumed->distance:.1);layout->addRow("Offset (world units)",distance);
    auto direction=new QComboBox;direction->setObjectName("extrudeDirection");direction->addItems({"Normal (selected region)","Constant normal","X axis","Y axis","Z axis"});direction->setCurrentIndex(resumed?resumed->direction:1);layout->addRow("Direction",direction);
    auto end=new QComboBox;end->setObjectName("extrudeEnd");end->addItems({"Offset","Flat"});end->setCurrentIndex(resumed?resumed->end:0);layout->addRow("End type",end);
    auto segments=new QSpinBox;segments->setObjectName("extrudeSegments");segments->setRange(1,128);segments->setValue(resumed?resumed->segments:3);layout->addRow("Wall segments",segments);
    auto update=new QPushButton("Update preview");update->setObjectName("extrudeUpdate");layout->addRow(update);
    auto status=new QLabel("Hard-boundary extrusion. Deep or concave extrusions can intersect existing surfaces; inspect the result before fabrication.");status->setObjectName("extrudeStatus");status->setTextFormat(Qt::PlainText);status->setWordWrap(true);layout->addRow(status);
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);buttons->button(QDialogButtonBox::Ok)->setText("Accept");buttons->button(QDialogButtonBox::Ok)->setEnabled(false);layout->addRow(buttons);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    std::future<ExtrudeResult> task;auto cancelled=std::make_shared<std::atomic<bool>>(false);std::shared_ptr<Mesh> edited;FaceSelection capFaces;QTimer poll;
    auto restore=[&]{objects=scene;viewport->selected=index;viewport->selectedObjects={index};properties->setText(oldProperties);counts->setText(oldCounts);viewport->update();};
    auto invalidate=[&]{restore();edited.reset();capFaces.clear();buttons->button(QDialogButtonBox::Ok)->setEnabled(false);};
    auto controls=[&](bool enabled){for(auto c:std::vector<QWidget*>{distance,direction,end,segments,update})c->setEnabled(enabled);};
    connect(distance,qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&](double){invalidate();});connect(segments,qOverload<int>(&QSpinBox::valueChanged),&dialog,[&](int){invalidate();});for(auto c:{direction,end})connect(c,qOverload<int>(&QComboBox::currentIndexChanged),&dialog,[&](int){invalidate();});
    connect(update,&QPushButton::clicked,&dialog,[&]{if(task.valid())return;invalidate();controls(false);cancelled->store(false);status->setText("Constructing cap and boundary walls…");ExtrudeOptions options;options.distance=distance->value();options.direction=ExtrudeDirection(direction->currentIndex());options.end=ExtrudeEnd(end->currentIndex());options.wall_segments=segments->value();options.cancelled=[cancelled]{return cancelled->load();};
        try{task=std::async(std::launch::async,[original,options]{auto source=scene_io::transformedMesh(original);FaceSelection selected;unsigned next=0;for(unsigned id=0;id<original.mesh->triangle_pool().extent();++id)if(scene_io::live(original.mesh->triangle_pool().record(id).reference_count)){if(original.selectedFaces.count(id))selected.insert(next);++next;}return extrude_region(*source,selected,options);});poll.start(15);}catch(const std::exception& e){controls(true);status->setText(e.what());}
    });
    connect(&poll,&QTimer::timeout,&dialog,[&]{if(!task.valid() || task.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;poll.stop();try{auto result=task.get();edited=std::shared_ptr<Mesh>(std::move(result.mesh));capFaces=result.cap_faces;objects[index].mesh=edited;objects[index].transform.setToIdentity();objects[index].selectedFaces=capFaces;
        status->setText(QString("%1 selected cap faces; %2 boundary edges; %3 output triangles. Self-intersections are not certified.").arg(capFaces.size()).arg(result.boundary_edges).arg(edited->triangle_pool().state().live_count));buttons->button(QDialogButtonBox::Ok)->setEnabled(true);
        std::size_t vertices=0,faces=0;for(const auto& object:objects){vertices+=object.mesh->vertex_pool().state().live_count;faces+=object.mesh->triangle_pool().state().live_count;}counts->setText(QString("  %1 objects   |   %2 vertices   |   %3 triangles").arg(objects.size()).arg(vertices).arg(faces));
        properties->setText(original.name+"\n\nExtrude preview\n"+QString::number(capFaces.size())+" selected cap faces");viewport->update();
      }catch(const std::exception& e){restore();edited.reset();status->setText(e.what());}controls(true);
    });
    if(resumed)QTimer::singleShot(0,&dialog,[update]{update->click();});const bool accepted=runToolDialog(dialog)==QDialog::Accepted;cancelled->store(true);poll.stop();if(task.valid())try{task.get();}catch(const std::exception&){}
    const bool redo=dialog.property("redoExtrudeRequested").toBool();if(resumed && !accepted && !redo)future.clear();restore();
    if(accepted && edited){ExtrudeSession session;session.object=original.id;session.distance=distance->value();session.direction=direction->currentIndex();session.end=end->currentIndex();session.segments=segments->value();checkpoint();history.back().resumeExtrude=session;objects[index].mesh=edited;objects[index].transform.setToIdentity();objects[index].selectedFaces=capFaces;refresh(index);}updateProperties();viewport->update();if(redo)redoAction->trigger();
}

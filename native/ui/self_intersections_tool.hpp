#pragma once
#include "window.hpp"
#include "spatial.hpp"
#include <QCryptographicHash>
#include <atomic>
#include <future>
inline QString selfIntersectionName(meshmixer::recovered::SelfIntersectionKind kind){
 using K=meshmixer::recovered::SelfIntersectionKind;return kind==K::Crossing?"crossing":kind==K::CoplanarOverlap?"coplanar overlap":"non-adjacent contact";
}
inline meshmixer::recovered::SelfIntersectionReport analyzeSelfIntersections(const Object& object,const meshmixer::recovered::SelfIntersectionOptions& options){
 using namespace meshmixer::recovered;
 if(options.cancelled && options.cancelled())throw std::runtime_error("Self-intersection analysis cancelled");
 std::vector<std::array<SpatialPoint,3>> triangles;std::vector<unsigned> ids;
 for(unsigned f=0;f<object.mesh->triangle_pool().extent();++f){
   if(options.cancelled && options.cancelled())throw std::runtime_error("Self-intersection analysis cancelled");
   const auto& face=object.mesh->triangle_pool().record(f);if(!scene_io::live(face.reference_count))continue;
   std::array<SpatialPoint,3> t;
   for(unsigned k=0;k<3;++k){const auto& p=object.mesh->vertex_pool().record(face.vertices[k]).position;
     for(unsigned a=0;a<3;++a)t[k][a]=double(object.transform(a,0))*p[0]+double(object.transform(a,1))*p[1]+double(object.transform(a,2))*p[2]+object.transform(a,3);}
   triangles.push_back(t);ids.push_back(f);
 }
 return MeshSpatial(std::move(triangles),std::move(ids)).self_intersections(options);
}
inline QJsonObject selfIntersectionJson(const Object& object,const meshmixer::recovered::SelfIntersectionOptions& options,const meshmixer::recovered::SelfIntersectionReport& report){
 QJsonArray pairs,matrix,selected;std::map<unsigned,unsigned> exportIds;unsigned next=0;
 for(unsigned f=0;f<object.mesh->triangle_pool().extent();++f)if(scene_io::live(object.mesh->triangle_pool().record(f).reference_count))exportIds[f]=next++;
 for(auto p:report.pairs)pairs.append(QJsonObject{{"first",double(p.first)},{"second",double(p.second)},{"first_export_face",int(exportIds.at(p.first))},{"second_export_face",int(exportIds.at(p.second))},{"kind",selfIntersectionName(p.kind)}});
 for(auto f:report.faces)selected.append(double(f));for(unsigned i=0;i<16;++i)matrix.append(object.transform.constData()[i]);
 auto hash=QCryptographicHash::hash(QJsonDocument(scene_io::encodeMesh(*object.mesh)).toJson(QJsonDocument::Compact),QCryptographicHash::Sha256).toHex();
 return {{"schema",1},{"method","double precision BVH triangle contacts beyond exact shared vertices or edges"},{"object",object.name},{"object_id",object.id.toString()},
   {"geometry_sha256",QString::fromLatin1(hash)},{"transform",matrix},{"complete",report.complete},{"fabrication_certified",false},
   {"maximum_pairs",double(options.maximum_pairs)},{"maximum_triangle_tests",double(options.maximum_triangle_tests)},{"triangle_tests",double(report.triangle_tests)},{"pairs",pairs},{"faces",selected}};
}
inline void Window::selfIntersectionsDialog(){
 using namespace meshmixer::recovered;const int index=viewport->selected;
 if(activeToolDialog || index<0 || viewport->selectedObjects.size()!=1)return;
 const auto original=objects[index];const auto oldProperties=properties->text();const bool oldMode=viewport->surfaceMode;
 QDialog dialog(this);dialog.setObjectName("selfIntersectionsDialog");dialog.setWindowTitle("Surface intersections");auto layout=new QVBoxLayout(&dialog);
 auto form=new QFormLayout;layout->addLayout(form);
 auto limit=new QSpinBox;limit->setObjectName("intersectionLimit");limit->setRange(1,100000);limit->setValue(10000);form->addRow("Maximum recorded pairs",limit);
 auto run=new QPushButton("Analyze");run->setObjectName("intersectionRun");layout->addWidget(run);
 auto status=new QLabel("Checks this object's world-space surface for crossings, coplanar overlaps and non-adjacent contacts. Exact shared vertices/edges are ordinary adjacency. Double precision; no clearance or fabrication certification.");status->setObjectName("intersectionStatus");status->setWordWrap(true);status->setTextFormat(Qt::PlainText);layout->addWidget(status);
 auto findings=new QListWidget;findings->setObjectName("intersectionFindings");layout->addWidget(findings);
 auto selectAll=new QPushButton("Select all reported faces");selectAll->setObjectName("intersectionSelectAll");layout->addWidget(selectAll);
 auto save=new QPushButton("Save intersection report…");save->setObjectName("intersectionSave");layout->addWidget(save);
 auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);buttons->button(QDialogButtonBox::Ok)->setText("Keep selection");buttons->button(QDialogButtonBox::Cancel)->setText("Close");layout->addWidget(buttons);
 connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
 std::future<SelfIntersectionReport> task;std::optional<SelfIntersectionReport> report;SelfIntersectionOptions options;
 auto cancelled=std::make_shared<std::atomic<bool>>(false);QTimer poll;bool chosen=false;
 auto restore=[&]{objects[index].selectedFaces=original.selectedFaces;viewport->surfaceMode=oldMode;viewport->diagnosticColors.clear();viewport->diagnosticObject={};properties->setText(oldProperties);viewport->update();};
 auto invalidate=[&]{restore();report.reset();findings->clear();chosen=false;selectAll->setEnabled(false);save->setEnabled(false);buttons->button(QDialogButtonBox::Ok)->setEnabled(false);};
 auto select=[&](const FaceSelection& faces){objects[index].selectedFaces=faces;chosen=true;viewport->surfaceMode=true;buttons->button(QDialogButtonBox::Ok)->setEnabled(true);
   properties->setText(QString("%1\n\n%2 faces selected by intersection analysis.").arg(original.name).arg(faces.size()));
   if(!faces.empty()){
     QVector3D lo(1e30,1e30,1e30),hi(-1e30,-1e30,-1e30);
     for(auto f:faces)for(auto v:original.mesh->triangle_pool().record(f).vertices){const auto& p=original.mesh->vertex_pool().record(v).position;auto w=original.transform.map(QVector3D(p[0],p[1],p[2]));for(unsigned k=0;k<3;++k){lo[k]=std::min(lo[k],w[k]);hi[k]=std::max(hi[k],w[k]);}}
     viewport->frameCenter=(lo+hi)*.5f;viewport->frameExtent=std::max((hi-lo).length()*1.5f,.001f);viewport->zoom=1;viewport->pan={};
   }viewport->update();};
 invalidate();connect(limit,qOverload<int>(&QSpinBox::valueChanged),&dialog,[&](int){invalidate();status->setText("Settings changed. Analyze again to update findings.");});
 connect(selectAll,&QPushButton::clicked,&dialog,[&]{if(report)select(report->faces);});
 connect(findings,&QListWidget::currentRowChanged,&dialog,[&](int row){if(report && row>=0 && row<int(report->pairs.size())){auto p=report->pairs[row];select({p.first,p.second});}});
 connect(save,&QPushButton::clicked,&dialog,[&]{if(!report)return;auto path=QFileDialog::getSaveFileName(&dialog,"Save intersection report",{},"JSON report (*.json)");if(path.isEmpty())return;
   QSaveFile file(path);auto data=QJsonDocument(selfIntersectionJson(original,options,*report)).toJson();if(!file.open(QIODevice::WriteOnly)||file.write(data)!=data.size()||!file.commit())status->setText("Could not save intersection report.");});
 connect(run,&QPushButton::clicked,&dialog,[&]{if(task.valid())return;invalidate();run->setEnabled(false);limit->setEnabled(false);cancelled->store(false);options.maximum_pairs=limit->value();options.cancelled=[cancelled]{return cancelled->load();};status->setText("Checking triangle pairs…");
   try{task=std::async(std::launch::async,[original,options]{return analyzeSelfIntersections(original,options);});poll.start(20);}catch(const std::exception& e){status->setText(e.what());run->setEnabled(true);limit->setEnabled(true);}});
 connect(&poll,&QTimer::timeout,&dialog,[&]{if(!task.valid()||task.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;poll.stop();
   try{report=task.get();viewport->diagnosticObject=original.id;for(auto f:report->faces)viewport->diagnosticColors[f]=QColor("#ef795b");
     status->setText(QString("%1 recorded pairs; %2 faces; %3 triangle tests. %4 Double precision; no fabrication certification.").arg(report->pairs.size()).arg(report->faces.size()).arg(report->triangle_tests).arg(report->complete?"Traversal complete.":"INCOMPLETE: a limit was reached; additional intersections may remain."));
     const auto shown=std::min<std::size_t>(report->pairs.size(),200);for(unsigned i=0;i<shown;++i){auto p=report->pairs[i];findings->addItem(QString("Faces %1 / %2: %3").arg(p.first).arg(p.second).arg(selfIntersectionName(p.kind)));}
     if(shown<report->pairs.size())status->setText(status->text()+" Showing first 200 pairs; JSON and Select All include every recorded pair.");
     selectAll->setEnabled(true);save->setEnabled(true);viewport->update();
   }catch(const std::exception& e){invalidate();status->setText(e.what());}run->setEnabled(true);limit->setEnabled(true);
 });
 const bool accepted=runToolDialog(dialog)==QDialog::Accepted;cancelled->store(true);poll.stop();if(task.valid())try{task.get();}catch(const std::exception&){}
 const auto selection=objects[index].selectedFaces;restore();if(accepted && chosen && (selection!=original.selectedFaces || !oldMode)){checkpoint();objects[index].selectedFaces=selection;surfaceAction->setChecked(true);viewport->surfaceMode=true;}
 updateProperties();viewport->update();
}

#include "../native/ui/window.hpp"
#include "mesh_fixtures.hpp"
#include <iostream>
using namespace meshmixer::recovered;
void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
int main(int argc,char** argv){
 QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);QApplication app(argc,argv);app.setStyle("Fusion");
 try{
  if(argc<2)return 2;bool reopen=QString(argv[1])=="--reopen";QString directory=QString::fromLocal8Bit(argv[reopen?2:1]);QDir().mkpath(directory);Window window;
  if(reopen){require(window.openProject(directory+"/analyzed.meshlux",false),"Reopen failed");require(window.objects.size()==2&&!window.objects[1].visible&&!window.objects[0].selectedFaces.empty(),"Diagnostic selection or unrelated object lost");
    require(window.save(directory+"/fresh.stl"),"Reopened export failed");QFile a(directory+"/source.stl"),b(directory+"/fresh.stl");require(a.open(QIODevice::ReadOnly)&&b.open(QIODevice::ReadOnly)&&a.readAll()==b.readAll(),"Analysis changed exported geometry");return 0;}
  auto a=fixtures::cube(),b=fixtures::cube(.5,.25,.375);auto mesh=combine_meshes({a.get(),b.get()});
  // Dead slots exercise stable logical IDs through analysis and project encoding.
  float p[3]={5,5,5};auto v=mesh->append_vertex(p);mesh->remove_isolated_vertex(v);
  window.objects.push_back({"Intersecting closed shells",std::shared_ptr<Mesh>(std::move(mesh))});window.objects[0].transform.translate(13,-7,3);window.objects[0].transform.rotate(23,0,1,0);window.objects[0].transform.scale(1.2,.8,1.5);
  window.insertSphere();window.objects[1].visible=false;auto unrelated=window.objects[1].mesh;window.refresh(0);window.setFaceSelection({0});window.viewport->home();window.show();app.processEvents();
  auto source=scene_io::encodeMesh(*window.objects[0].mesh);auto identity=window.objects[0].id;auto transform=window.objects[0].transform;auto selection=window.objects[0].selectedFaces;auto history=window.history.size();
  require(window.save(directory+"/source.stl"),"Source export failed");FaceSelection expected;
  auto run=[&](bool accept,bool immediateCancel,bool limited){QString failure;QTimer poll;unsigned ticks=0,phase=0;
    QTimer::singleShot(0,&window,[&]{auto d=window.activeToolDialog;if(!d){failure="Missing dialog";return;}d->findChild<QSpinBox*>("intersectionLimit")->setValue(limited?1:10000);d->findChild<QPushButton*>("intersectionRun")->click();if(immediateCancel)d->reject();else poll.start(10);});
    QObject::connect(&poll,&QTimer::timeout,[&]{try{auto d=window.activeToolDialog;if(++ticks>6000)throw std::runtime_error("Analysis timeout");auto all=d->findChild<QPushButton*>("intersectionSelectAll");if(!all->isEnabled())return;
      auto status=d->findChild<QLabel*>("intersectionStatus");require(status->text().contains(limited?"INCOMPLETE":"Traversal complete"),"Completion scope misreported");
      auto list=d->findChild<QListWidget*>("intersectionFindings");require(list->count()>0,"No selectable findings");list->setCurrentRow(0);require(window.objects[0].selectedFaces.size()==2,"Finding did not select pair");
      all->click();expected=window.objects[0].selectedFaces;require(expected.size()>=2 && !window.viewport->diagnosticColors.empty(),"Missing report colors/selection");
      require(!window.eraseFacesAction->isEnabled() && !window.list->isEnabled(),"Analysis allowed conflicting edits");
      if(!limited && phase==0){++phase;d->findChild<QSpinBox*>("intersectionLimit")->setValue(9999);require(!all->isEnabled() && window.viewport->diagnosticColors.empty() && window.objects[0].selectedFaces==selection,"Parameter change kept stale analysis");d->findChild<QPushButton*>("intersectionRun")->click();return;}
      if(!limited){QString path=QDir(directory).absoluteFilePath("intersections.json");QFile::remove(path);QTimer::singleShot(0,[&,path]{for(auto w:QApplication::topLevelWidgets())if(auto picker=qobject_cast<QFileDialog*>(w)){picker->selectFile(path);QMetaObject::invokeMethod(picker,"accept",Qt::DirectConnection);return;}});d->findChild<QPushButton*>("intersectionSave")->click();QFile f(path);require(f.open(QIODevice::ReadOnly),"Report save failed");auto json=QJsonDocument::fromJson(f.readAll()).object();require(json["complete"].toBool()&&!json["fabrication_certified"].toBool()&&json["faces"].toArray().size()==int(expected.size()),"Report lost completion/face mapping");window.grab().save(directory+"/workspace.png");d->grab().save(directory+"/controls.png");}
      poll.stop();if(accept)d->accept();else d->reject();
    }catch(const std::exception& e){failure=e.what();poll.stop();if(window.activeToolDialog)window.activeToolDialog->reject();}});
    window.selfIntersectionsAction->trigger();poll.stop();require(failure.isEmpty(),qPrintable(failure));require(scene_io::encodeMesh(*window.objects[0].mesh)==source&&window.objects[0].id==identity&&window.objects[0].transform==transform&&window.objects[1].mesh==unrelated&&!window.objects[1].visible,"Analysis changed geometry/identity/unrelated object");require(window.viewport->diagnosticColors.empty(),"Analysis colors leaked");};
  run(false,true,false);require(window.history.size()==history && window.objects[0].selectedFaces==selection,"Cancelled computation changed selection/history");
  run(false,false,true);require(window.history.size()==history && window.objects[0].selectedFaces==selection,"Closed partial report changed state");
  run(false,false,false);require(window.history.size()==history && window.objects[0].selectedFaces==selection,"Closed report changed state");
  run(true,false,false);require(window.history.size()==history+1 && window.objects[0].selectedFaces==expected,"Kept selection missing history");
  window.undoAction->trigger();require(window.objects[0].selectedFaces==selection,"Selection Undo failed");window.redoAction->trigger();require(window.objects[0].selectedFaces==expected,"Selection Redo failed");
  require(window.saveProject(directory+"/analyzed.meshlux",false),"Project save failed");
  // Use the diagnosed shells in a real repair path, then inspect and cut output.
  window.separateShellsAction->trigger();require(window.objects.size()==3,"Shell separation failed");window.selectObjects({0,1},0);
  QString failure;QTimer poll;unsigned ticks=0;QTimer::singleShot(0,&window,[&]{window.activeToolDialog->findChild<QPushButton*>("booleanPreview")->click();poll.start(10);});
  QObject::connect(&poll,&QTimer::timeout,[&]{auto d=window.activeToolDialog;auto ok=d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);if(ok->isEnabled()){poll.stop();d->accept();}else if(++ticks>6000){failure="Repair Boolean timed out";poll.stop();d->reject();}});
  window.unionAction->trigger();require(failure.isEmpty(),qPrintable(failure));require(window.objects.size()==2,"Repair union failed");window.refresh(0);
  auto repaired=analyzeSelfIntersections(window.objects[0],{});require(repaired.complete&&repaired.pairs.empty(),"Repaired union still has self-intersections");require(window.save(directory+"/repaired.stl"),"Repair export failed");
  auto world=scene_io::transformedMesh(window.objects[0]);PlaneCutOptions cut;cut.origin={13.5,-6.6,3.5};cut.normal={0,1,0};auto halves=plane_cut(*world,cut);require(halves.positive&&halves.negative,"Downstream cut failed");
  Object part=window.objects[0];part.transform.setToIdentity();part.mesh=std::shared_ptr<Mesh>(std::move(halves.positive));window.objects[0]=part;window.refresh(0);require(window.save(directory+"/cut-positive.stl"),"Cut export failed");part.mesh=std::shared_ptr<Mesh>(std::move(halves.negative));window.objects[0]=part;window.refresh(0);require(window.save(directory+"/cut-negative.stl"),"Cut export failed");
  std::cout<<"Analysis cancellation, limits, face selection, history, persistence, repair and downstream cut passed\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

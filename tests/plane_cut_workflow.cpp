#include "../native/ui/window.hpp"
#include "mesh_fixtures.hpp"
#include <iostream>
#include <stdexcept>
static void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
int main(int argc,char** argv){QApplication app(argc,argv);app.setStyle("Fusion");try{
  if(argc<2)return 2;const bool reopen=QString::fromLocal8Bit(argv[1])=="--reopen";if(reopen && argc<3)return 2;
  const QString directory=QString::fromLocal8Bit(argv[reopen?2:1]);QDir().mkpath(directory);Window window;
  if(reopen){require(window.openProject(directory+"/cut.meshlux",false),"Plane Cut project fresh-process reopen failed");
    require(window.objects.size()==3 && !window.objects[1].visible,"Reopen lost cut object relationships");
    for(auto entry:{std::pair<int,QString>{0,"positive"},{2,"negative"}}){window.select(entry.first);require(window.save(directory+"/fresh-"+entry.second+".stl"),"Fresh half export failed");
      QFile a(directory+"/"+entry.second+".stl"),b(directory+"/fresh-"+entry.second+".stl");require(a.open(QIODevice::ReadOnly) && b.open(QIODevice::ReadOnly) && a.readAll()==b.readAll(),"Fresh-process cut export differed");}return 0;}
  const bool asset=argc>2;
  if(asset){require(window.load(QString::fromLocal8Bit(argv[2]),false),"Hollow asset import failed");window.weldAction->trigger();}
  else{window.objects.push_back({"Cube",std::shared_ptr<Mesh>(fixtures::cube(-1,-1,-1,2))});window.objects[0].transform.translate(13,-7,3);window.objects[0].transform.rotate(23,0,1,0);window.objects[0].transform.scale(2);}
  const auto source=scene_io::encodeMesh(*window.objects[0].mesh);const auto identity=window.objects[0].id.toString();const auto transform=window.objects[0].transform;
  window.insertSphere();window.objects[1].visible=false;const auto unrelated=window.objects[1].mesh;window.refresh(0);window.viewport->home();window.show();app.processEvents();
  require(window.save(directory+"/source.stl"),"Plane source export failed");auto history=window.history.size();
  auto sourceWorld=scene_io::transformedMesh(window.objects[0]);const auto initialBounds=meshmixer::recovered::inspect_mesh(*sourceWorld);
  const double defaultY=(initialBounds.minimum[1]+initialBounds.maximum[1])*.5;
  double planeX=0;QString failure;
  auto run=[&](bool accept,bool immediateCancel,bool revise,bool filled,int keep,bool useDefault=false){
    failure.clear();QTimer poll;unsigned ticks=0,phase=0;
    QTimer::singleShot(0,&window,[&]{auto dialog=window.activeToolDialog;if(!dialog){failure="Plane Cut dialog missing";return;}
      if(dialog->findChild<QDoubleSpinBox*>("cutNormal1")->value()!=1 || dialog->findChild<QDoubleSpinBox*>("cutNormal0")->value()!=0){failure="Default plane differs from the original positive world-Y orientation";dialog->reject();return;}
      if(!useDefault)for(int k=0;k<3;++k)dialog->findChild<QDoubleSpinBox*>(QString("cutNormal%1").arg(k))->setValue(k==0?1:0);
      dialog->findChild<QComboBox*>("cutSide")->setCurrentIndex(keep);dialog->findChild<QCheckBox*>("cutFill")->setChecked(filled);
      planeX=dialog->findChild<QDoubleSpinBox*>("cutOrigin0")->value();dialog->findChild<QPushButton*>("cutUpdate")->click();if(immediateCancel)dialog->reject();else poll.start(10);});
    QObject::connect(&poll,&QTimer::timeout,[&]{try{
      auto dialog=window.activeToolDialog;auto update=dialog->findChild<QPushButton*>("cutUpdate");auto ok=dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      if(++ticks>6000)throw std::runtime_error("Plane Cut timed out");
      if(ok->isEnabled()){
        if(revise && phase==0){phase=1;auto normal=dialog->findChild<QDoubleSpinBox*>("cutNormal0");normal->setValue(0);require(!ok->isEnabled(),"Changed plane left stale preview acceptable");update->click();return;}
        if(revise && phase==1)throw std::runtime_error("Zero normal unexpectedly produced a successful preview");
        require(!window.transformAction->isEnabled() && !window.list->isEnabled(),"Cut preview enabled conflicting edits");
        if(!filled){auto r=meshmixer::recovered::inspect_mesh(*window.objects[0].mesh);require(r.boundary_count>0 && !r.volume_reliable,"No Fill preview incorrectly closed the cut");}
        require(window.grab().save(directory+"/cut-preview.png") && dialog->grab().save(directory+"/cut-controls.png"),"Cut screenshots failed");poll.stop();if(accept)dialog->accept();else dialog->reject();
      }else if(update->isEnabled()){
        if(revise && phase==1){phase=2;require(scene_io::encodeMesh(*window.objects[0].mesh)==source,"Failed plane left partial geometry");dialog->findChild<QDoubleSpinBox*>("cutNormal0")->setValue(1);update->click();return;}
        throw std::runtime_error(dialog->findChild<QLabel*>("cutStatus")->text().toStdString());
      }
    }catch(const std::exception& e){failure=e.what();poll.stop();if(window.activeToolDialog)window.activeToolDialog->reject();}});
    window.planeCutAction->trigger();require(failure.isEmpty(),failure.toLocal8Bit().constData());
  };
  auto undoCut=[&](bool redo=false){bool reopened=false;
    QTimer::singleShot(0,&window,[&]{auto dialog=window.activeToolDialog;if(dialog && dialog->objectName()=="planeCutDialog"){reopened=true;if(redo){if(scene_io::encodeMesh(*window.objects[0].mesh)!=source || window.objects[0].transform!=transform)failure="Cut undo lost source";window.redoAction->trigger();}else dialog->reject();}});
    window.undoAction->trigger();require(reopened,"Cut Undo did not reopen the active tool");};
  run(true,false,false,true,0,true);
  const auto defaultBounds=meshmixer::recovered::inspect_mesh(*window.objects[0].mesh);
  require(defaultBounds.volume_reliable && defaultBounds.minimum[1]>=defaultY-1e-5,"Default dialog accepted the wrong half-space");
  undoCut();
  require(scene_io::encodeMesh(*window.objects[0].mesh)==source && window.objects[0].transform==transform,"Default cut Undo lost source");
  run(false,true,false,true,2);
  run(false,false,true,true,2);
  run(false,false,false,false,0);
  run(false,false,false,true,1);
  require(window.objects.size()==2 && window.history.size()==history && scene_io::encodeMesh(*window.objects[0].mesh)==source && window.objects[0].transform==transform && window.viewport->guideSegments.empty(),"Cancel changed source, history or guides");
  run(true,false,false,true,2);
  require(window.objects.size()==3 && window.history.size()==history+1 && window.objects[0].id.toString()==identity && window.objects[2].id!=window.objects[0].id && window.objects[1].mesh==unrelated,"Keep Both lost object identity, history or unrelated geometry");
  const auto positive=window.objects[0].mesh,negative=window.objects[2].mesh;
  const auto a=meshmixer::recovered::inspect_mesh(*positive),b=meshmixer::recovered::inspect_mesh(*negative);
  require(a.volume_reliable && b.volume_reliable && a.minimum[0]>=planeX-1e-4 && b.maximum[0]<=planeX+1e-4,"Filled half topology/side classification failed");
  undoCut(true);require(failure.isEmpty(),"Cut undo lost source");
  require(window.objects.size()==3 && window.objects[0].mesh==positive && window.objects[2].mesh==negative,"Cut redo lost halves");
  window.select(0);require(window.save(directory+"/positive.stl"),"Positive export failed");window.select(2);require(window.save(directory+"/negative.stl"),"Negative export failed");
  window.select(0);require(window.saveProject(directory+"/cut.meshlux",false),"Cut project save failed");
  // Continue using the actual exported positive half as a Boolean input.
  auto reopened=meshmixer::recovered::read_mesh_file((directory+"/positive.stl").toStdString());auto welded=meshmixer::recovered::weld_exact(*reopened[0].mesh);
  auto importedNegative=meshmixer::recovered::read_mesh_file((directory+"/negative.stl").toStdString());auto weldedNegative=meshmixer::recovered::weld_exact(*importedNegative[0].mesh);
  meshmixer::recovered::BooleanOptions boolean;auto rejoined=meshmixer::recovered::mesh_boolean(*welded,*weldedNegative,meshmixer::recovered::BooleanOperation::Union,boolean);
  const auto joined=meshmixer::recovered::inspect_mesh(*rejoined);require(joined.volume_reliable && std::abs(joined.signed_volume-(a.signed_volume+b.signed_volume))<std::max(1e-5,joined.signed_volume*1e-5),"Cut halves could not be rejoined");
  require(meshmixer::recovered::inspect_mesh(*welded).volume_reliable,"Exported cut was not independently usable as native input");
  std::ofstream out((directory+"/rejoined.stl").toStdString(),std::ios::binary);meshmixer::recovered::write_binary_stl(out,{rejoined.get()});out.close();
  QFile receipt(directory+"/workflow.json");require(receipt.open(QIODevice::WriteOnly),"Cut receipt write failed");receipt.write(QJsonDocument(QJsonObject{{"passed",true},{"plane_x",planeX},{"positive_volume",a.signed_volume},{"negative_volume",b.signed_volume},{"rejoined_volume",joined.signed_volume}}).toJson());
  std::cout<<"Actual Plane Cut side/fill previews, invalid normal, cancellation, Keep Both, source/unrelated state, Undo/Redo, project export and Boolean reunion passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

#include "../native/ui/window.hpp"
#include <iostream>
#include <stdexcept>
static void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
int main(int argc,char** argv){QApplication app(argc,argv);app.setStyle("Fusion");try{
  if(argc<2)return 2;
  const bool reopen=QString::fromLocal8Bit(argv[1])=="--reopen";
  if(reopen && argc<3)return 2;
  const QString directory=QString::fromLocal8Bit(argv[reopen?2:1]);QDir().mkpath(directory);
  Window window;
  if(reopen){
    require(window.openProject(directory+"/hollow.meshlux",false),"Fresh process project reopen failed");
    require(window.objects.size()==3 && !window.objects[0].visible && !window.objects[1].visible && window.viewport->selected==2,"Fresh process lost hollow scene relationships");
    require(window.save(directory+"/fresh-process.stl"),"Fresh process hollow export failed");
    QFile a(directory+"/hollow.stl"),b(directory+"/fresh-process.stl");
    require(a.open(QIODevice::ReadOnly) && b.open(QIODevice::ReadOnly) && a.readAll()==b.readAll(),"Fresh process changed hollow export");return 0;
  }
  if(argc>2){
    require(window.load(QString::fromLocal8Bit(argv[2]),false),"Bunny import failed");
    window.inspectAction->trigger();int row=-1;
    for(unsigned i=0;i<window.inspector->report.findings.size();++i)if(window.inspector->report.findings[i].kind==meshmixer::recovered::FindingKind::Boundary){row=i;break;}
    require(row>=0,"Bunny opening missing");window.inspector->findings->setCurrentRow(row);
    QTimer::singleShot(0,&window,[&]{if(window.activeToolDialog)window.activeToolDialog->accept();});window.inspector->fillButton->click();
    require(window.inspector->report.volume_reliable,"Bunny repair failed");window.clearFacesAction->trigger();window.surfaceAction->setChecked(false);
  }else window.insertSphere();
  const auto source=scene_io::encodeMesh(*window.objects[0].mesh);const auto id=window.objects[0].id;
  window.objects[0].transform.translate(13,-7,3);window.objects[0].transform.scale(.8);
  const auto transform=window.objects[0].transform;
  window.insertSphere();window.objects[1].visible=false;const auto unrelated=window.objects[1].mesh;
  window.refresh(0);window.viewport->home();window.show();app.processEvents();
  require(window.save(directory+"/source.stl"),"Source export failed");
  const auto history=window.history.size();
  auto run=[&](bool accept,bool immediateCancel,bool revise){
    QString failure;QTimer polling;unsigned ticks=0,phase=0;
    QTimer::singleShot(0,&window,[&]{try{
      auto* dialog=window.activeToolDialog;require(dialog,"Hollow dialog missing");
      dialog->findChild<QDoubleSpinBox*>("hollowThickness")->setValue(4);
      dialog->findChild<QSpinBox*>("hollowAccuracy")->setValue(64);dialog->findChild<QSpinBox*>("hollowDensity")->setValue(64);
      dialog->findChild<QDoubleSpinBox*>("holeRadius")->setValue(2);
      dialog->findChild<QDoubleSpinBox*>("holeDepth")->setValue(12);
      dialog->findChild<QCheckBox*>("hollowPlaceHole")->setChecked(true);window.viewport->repaint();
      QPointF point;double nearest=1e30;
      for(int y=50;y<window.viewport->height()-50;y+=2)for(int x=50;x<window.viewport->width()-50;x+=2){
        const auto hit=window.viewport->surfaceHit({double(x),double(y)});
        if(!hit || hit->object!=0)continue;
        const double d=std::hypot(x-window.viewport->width()*.5,y-window.viewport->height()*.5);
        if(d<nearest){nearest=d;point={double(x),double(y)};}
      }
      require(nearest<1e29,"No visible escape-hole target");
      QMouseEvent press(QEvent::MouseButtonPress,point,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier), release(QEvent::MouseButtonRelease,point,Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
      QApplication::sendEvent(window.viewport,&press);QApplication::sendEvent(window.viewport,&release);
      require(dialog->findChild<QLabel*>("hollowHoles")->text().startsWith("1 "),"Mouse did not place an escape hole");
      dialog->findChild<QCheckBox*>("hollowPlaceHole")->setChecked(false);
      dialog->findChild<QPushButton*>("hollowUpdate")->click();
      if(immediateCancel)dialog->reject();else polling.start(10);
    }catch(const std::exception& e){failure=e.what();if(window.activeToolDialog)window.activeToolDialog->reject();}});
    QObject::connect(&polling,&QTimer::timeout,[&]{try{
      auto* dialog=window.activeToolDialog;auto* update=dialog->findChild<QPushButton*>("hollowUpdate");
      auto* ok=dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      if(++ticks>6000)throw std::runtime_error("Hollow preview timed out");
      if(ok->isEnabled()){
        auto report=meshmixer::recovered::inspect_mesh(*window.objects[0].mesh);
        require(report.volume_reliable && report.components==1,"Escape hole did not connect cavity surfaces");
        if(revise && phase==0){phase=1;dialog->findChild<QSpinBox*>("hollowDensity")->setValue(72);require(!ok->isEnabled(),"Parameter change left stale preview acceptable");update->click();return;}
        if(revise && phase==1){phase=2;dialog->findChild<QDoubleSpinBox*>("holeDepth")->setValue(.1);update->click();return;}
        require(window.grab().save(directory+"/hollow-preview.png") && dialog->grab().save(directory+"/hollow-controls.png"),"Hollow screenshots failed");
        polling.stop();if(accept)dialog->accept();else dialog->reject();
      }else if(update->isEnabled()){
        if(revise && phase==2){
          require(scene_io::encodeMesh(*window.objects[0].mesh)==source,"Failed hole left partial geometry");
          phase=3;dialog->findChild<QDoubleSpinBox*>("holeDepth")->setValue(12);update->click();return;
        }
        throw std::runtime_error(dialog->findChild<QLabel*>("hollowStatus")->text().toStdString());
      }
    }catch(const std::exception& e){failure=e.what();polling.stop();if(window.activeToolDialog)window.activeToolDialog->reject();}});
    window.hollowAction->trigger();require(failure.isEmpty(),failure.toLocal8Bit().constData());
  };
  run(false,true,false);
  require(window.objects.size()==2 && window.history.size()==history && scene_io::encodeMesh(*window.objects[0].mesh)==source,"Computation Cancel changed source or history");
  run(false,false,true);
  require(window.objects.size()==2 && window.history.size()==history && scene_io::encodeMesh(*window.objects[0].mesh)==source && !window.viewport->placementMode,"Preview Cancel changed source or interaction state");
  run(true,false,false);
  require(window.objects.size()==3 && window.history.size()==history+1 && !window.objects[0].visible && window.objects[0].id==id && window.objects[0].transform==transform &&
          scene_io::encodeMesh(*window.objects[0].mesh)==source && window.objects[1].mesh==unrelated,"Hollow Accept lost source, transform, history or unrelated object");
  auto result=window.objects[2].mesh;
  window.undoAction->trigger();require(window.objects.size()==2 && window.objects[0].visible,"Hollow undo failed");
  window.redoAction->trigger();require(window.objects.size()==3 && window.objects[2].mesh==result && window.viewport->selected==2,"Hollow redo failed");
  require(window.saveProject(directory+"/hollow.meshlux",false) && window.save(directory+"/hollow.stl"),"Hollow project/export save failed");
  const auto report=meshmixer::recovered::inspect_mesh(*result);
  QFile receipt(directory+"/workflow.json");require(receipt.open(QIODevice::WriteOnly),"Workflow receipt write failed");
  receipt.write(QJsonDocument(QJsonObject{{"passed",true},{"source_preserved",true},{"cancel_preserves_history",true},{"preview_failure_restores_source",true},
      {"volume",report.signed_volume},{"faces",int(result->triangle_pool().state().live_count)}}).toJson());
  std::cout<<"Mouse hole placement, asynchronous Hollow, parameter invalidation, rejected short hole, Cancel/Accept, source preservation, Undo/Redo and saved exports passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

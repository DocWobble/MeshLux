#include "../native/ui/window.hpp"
#include "mesh_fixtures.hpp"
#include <iostream>
#include <stdexcept>

static void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
int main(int argc,char** argv){QApplication app(argc,argv);try{
  Window window;
  require(argc>1,"Missing history artifact directory");const QString directory=QString::fromLocal8Bit(argv[1]);QDir().mkpath(directory);
  auto save=[&](const QString& name){require(window.save(directory+"/"+name),"History artifact export failed");};
  window.objects.push_back({"Editable cube",std::shared_ptr<Mesh>(fixtures::cube(-1,-1,-1,2))});
  window.objects[0].transform.translate(3,4,5);window.objects[0].transform.scale(2);
  window.insertSphere();window.objects[1].visible=false;window.refresh(0);window.show();app.processEvents();
  const auto source=scene_io::encodeMesh(*window.objects[0].mesh),other=scene_io::encodeMesh(*window.objects[1].mesh);
  const auto identity=window.objects[0].id,otherIdentity=window.objects[1].id;const auto transform=window.objects[0].transform;
  const auto initialHistory=window.history.size();
  auto sourceRestored=[&]{require(window.objects.size()==2 && window.objects[0].id==identity && window.objects[0].transform==transform && scene_io::encodeMesh(*window.objects[0].mesh)==source,"Cut cancellation/Undo did not restore its exact source");
    require(window.objects[1].id==otherIdentity && !window.objects[1].visible && scene_io::encodeMesh(*window.objects[1].mesh)==other,"History altered an unrelated object");};
  auto control=[](QDialog* d,const char* name){auto c=d->findChild<QDoubleSpinBox*>(name);require(c,"Missing plane control");return c;};
  // Each drive uses actual actions and asynchronous preview completion. Exceptions never escape Qt callbacks.
  auto drive=[&](QAction* action,const std::function<void(QDialog*)>& configure,bool accept,bool immediate=false){
    QString failure;bool opened=false;unsigned ticks=0;QTimer poll;
    auto fail=[&](const std::exception& e){failure=e.what();poll.stop();if(window.activeToolDialog)window.activeToolDialog->reject();};
    QTimer::singleShot(0,&window,[&]{try{auto d=window.activeToolDialog;require(d && d->objectName()=="planeCutDialog","History did not reopen Plane Cut");opened=true;configure(d);if(immediate)d->reject();else poll.start(5);}catch(const std::exception& e){fail(e);}});
    QObject::connect(&poll,&QTimer::timeout,[&]{try{auto d=window.activeToolDialog;require(d,"Preview dialog disappeared");require(++ticks<2000,"History preview timed out");
      auto ok=d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      if(ok->isEnabled()){poll.stop();require(!window.undoAction->isEnabled() && window.redoAction->isEnabled()==d->property("resumedPlaneCut").toBool(),"Active tool allowed conflicting scene history");
        if(d->property("resumedPlaneCut").toBool())require(d->grab().save(directory+"/reopened-controls.png"),"History controls screenshot failed");
        if(accept)d->accept();else d->reject();}
      else if(d->findChild<QPushButton*>("cutUpdate")->isEnabled())throw std::runtime_error(d->findChild<QLabel*>("cutStatus")->text().toStdString());
    }catch(const std::exception& e){fail(e);}});
    action->trigger();require(failure.isEmpty(),failure.toLocal8Bit().constData());require(opened,"Cut action did not enter its tool");require(!window.activeToolDialog && window.viewport->guideSegments.empty(),"Tool cleanup left active controls or guides");
  };
  auto originalSettings=[&](QDialog* d){
    require(control(d,"cutOrigin0")->value()==3.4 && control(d,"cutOrigin1")->value()==4 && control(d,"cutOrigin2")->value()==5,"Undo lost plane position");
    require(control(d,"cutNormal0")->value()==1 && control(d,"cutNormal1")->value()==0 && control(d,"cutNormal2")->value()==0,"Undo lost plane orientation");
    require(d->findChild<QCheckBox*>("cutFill")->isChecked() && d->findChild<QComboBox*>("cutSide")->currentIndex()==2,"Undo lost fill/Keep Both choices");
  };
  auto makeCut=[&]{drive(window.planeCutAction,[&](QDialog* d){control(d,"cutOrigin0")->setValue(3.4);control(d,"cutNormal2")->setValue(0);control(d,"cutNormal1")->setValue(0);control(d,"cutNormal0")->setValue(1);d->findChild<QComboBox*>("cutSide")->setCurrentIndex(2);d->findChild<QPushButton*>("cutUpdate")->click();},true);};
  makeCut();
  require(window.objects.size()==3 && window.history.size()==initialHistory+1,"Accepted cut did not commit once");
  const auto positive=window.objects[0].mesh,negative=window.objects[2].mesh;const auto negativeIdentity=window.objects[2].id;
  save("before-redo.stl");
  // Ordinary non-tool history above a cut must not reopen that tool early.
  window.insertSphere();window.undoAction->trigger();require(!window.activeToolDialog && window.objects.size()==3,"Unrelated edit inherited cut context");
  drive(window.undoAction,[&](QDialog* d){sourceRestored();originalSettings(d);require(window.redoAction->isEnabled(),"Resumed cut did not allow Redo");
    QApplication::setActiveWindow(d);d->activateWindow();d->setFocus();app.processEvents();
    QKeyEvent redoKey(QEvent::KeyPress,Qt::Key_Y,Qt::ControlModifier);QApplication::sendEvent(d,&redoKey);
    require(d->property("redoCutRequested").toBool(),"Ctrl+Y did not reach the reopened cut");
  },false,true);
  require(window.objects.size()==3 && window.objects[0].mesh==positive && window.objects[2].mesh==negative && window.objects[2].id==negativeIdentity,"Active Redo did not recover original halves/identities");
  save("after-redo.stl");
  window.redoAction->trigger();require(window.objects.size()==4,"Redo lost the later unrelated edit");window.undoAction->trigger();
  // Resume again after Redo: operation metadata must survive the round trip.
  drive(window.undoAction,[&](QDialog* d){sourceRestored();originalSettings(d);},false);
  sourceRestored();require(window.future.empty() && !window.redoAction->isEnabled(),"Cancel did not discard the abandoned cut branch");
  save("source-after-cancel.stl");
  makeCut();
  // Revising an undone cut replaces its abandoned future and remains undoable itself.
  drive(window.undoAction,[&](QDialog* d){sourceRestored();originalSettings(d);control(d,"cutOrigin0")->setValue(2.5);d->findChild<QCheckBox*>("cutFill")->setChecked(false);d->findChild<QComboBox*>("cutSide")->setCurrentIndex(1);},true);
  require(window.future.empty() && window.objects.size()==2 && window.history.size()==initialHistory+1,"Revised cut did not replace the abandoned branch");
  auto revised=window.objects[0].mesh;const auto bounds=meshmixer::recovered::inspect_mesh(*revised);require(!bounds.volume_reliable && bounds.boundary_count==1 && bounds.maximum[0]<=2.5+1e-5,"Revised side/position/No Fill were not applied");
  save("revised.stl");
  drive(window.undoAction,[&](QDialog* d){sourceRestored();require(control(d,"cutOrigin0")->value()==2.5 && !d->findChild<QCheckBox*>("cutFill")->isChecked() && d->findChild<QComboBox*>("cutSide")->currentIndex()==1,"Revised settings were not recorded");QApplication::setActiveWindow(d);d->activateWindow();d->setFocus();app.processEvents();QKeyEvent redoKey(QEvent::KeyPress,Qt::Key_Z,Qt::ControlModifier|Qt::ShiftModifier);QApplication::sendEvent(d,&redoKey);require(d->property("redoCutRequested").toBool(),"Ctrl+Shift+Z did not reach the reopened cut");},false,true);
  require(window.objects[0].mesh==revised,"Revised active Redo differs");
  // Context is not copied into an unrelated checkpoint after a cut.
  window.duplicateAction->trigger();window.undoAction->trigger();require(!window.activeToolDialog && window.objects.size()==2,"Duplicate Undo reopened an earlier cut");
  std::cout<<"Undo reopens prior cut controls, cancellation restores source and discards the branch, revised cuts branch correctly, unrelated edits and repeated Redo retain operation identity\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

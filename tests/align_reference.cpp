#include "../native/ui/window.hpp"
#include <iostream>
#include <stdexcept>
static void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
int main(int argc,char** argv){QApplication app(argc,argv);try{
  require(argc==3,"Expected fixture root and export directory");const QString fixtures=QString::fromLocal8Bit(argv[1]),out=QString::fromLocal8Bit(argv[2]);QDir().mkpath(out);
  for(int kind=0;kind<4;++kind){Window w;const bool box=kind>1;require(w.load(fixtures+(box?"/align-original/offset-import.obj":"/plane-cut-original/original-import.obj"),false),"Original source fixture import failed");
    QString failure;QTimer::singleShot(0,&w,[&]{auto d=w.activeToolDialog;try{require(d,"Reference replay dialog missing");d->findChild<QComboBox*>("alignSourceUp")->setCurrentIndex(box?0:1);d->findChild<QComboBox*>("alignSource")->setCurrentIndex(kind==0?1:0);d->findChild<QComboBox*>("alignDestination")->setCurrentIndex(box?0:2);
      if(kind==3){d->findChild<QComboBox*>("alignDestination")->setCurrentIndex(3);d->findChild<QDoubleSpinBox*>("alignPlaneNormal0")->setValue(-1);d->findChild<QDoubleSpinBox*>("alignPlaneNormal1")->setValue(0);d->findChild<QDoubleSpinBox*>("alignRoll")->setValue(90);}
      require(d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->isEnabled(),"Reference preview failed");d->accept();
    }catch(const std::exception& e){failure=e.what();if(d)d->reject();}});w.alignAction->trigger();require(failure.isEmpty(),failure.toLocal8Bit().constData());
    const QString name=kind==0?"center-x":kind==1?"base-x":kind==2?"offset-base-y":"offset-ground-frame";require(w.save(out+"/"+name+".stl"),"Reference replay export failed");
  }
  std::cout<<"Original cube and offset-box alignment fixture replays exported\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

#include "../native/ui/window.hpp"
#include "mesh_fixtures.hpp"
#include <iostream>
#include <stdexcept>
static void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
int main(int argc,char** argv){
  QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);QApplication app(argc,argv);app.setStyle("Fusion");
  try{
    if(argc<2)return 2;
    const bool reopen=QString::fromLocal8Bit(argv[1])=="--reopen";
    if(reopen && argc<3)return 2;
    const QString directory=QString::fromLocal8Bit(argv[reopen?2:1]);QDir().mkpath(directory);
    Window window;
    if(reopen){
      require(window.openProject(directory+"/analyzed.meshlux",false),"Analysis project fresh-process reopen failed");
      require(window.objects.size()==2 && window.viewport->selected==0 && !window.objects[1].visible && !window.objects[0].selectedFaces.empty(),"Saved diagnostic selection was lost");
      require(window.save(directory+"/fresh-process.stl"),"Fresh-process geometry export failed");
      QFile a(directory+"/source.stl"),b(directory+"/fresh-process.stl");
      require(a.open(QIODevice::ReadOnly) && b.open(QIODevice::ReadOnly) && a.readAll()==b.readAll(),"Analysis/save/reopen changed geometry");return 0;
    }
    const bool asset=argc>2;
    if(asset){require(window.load(QString::fromLocal8Bit(argv[2]),false),"Hollow asset import failed");window.weldAction->trigger();}
    else{
      auto a=fixtures::cube(0,0,0,10),b=fixtures::cube(15,0,0,10);
      for(unsigned v=0;v<8;++v){a->vertex_pool().record(v).position[2]*=.1f;b->vertex_pool().record(v).position[2]*=.3f;}
      window.objects.push_back({"Two slabs",std::shared_ptr<Mesh>(meshmixer::recovered::combine_meshes({a.get(),b.get()}))});
      window.objects[0].transform.translate(13,-7,3);window.objects[0].transform.scale(1.2,.8,1.5);
    }
    const auto source=scene_io::encodeMesh(*window.objects[0].mesh);const auto identity=window.objects[0].id;
    const auto transform=window.objects[0].transform;
    window.insertSphere();window.objects[1].visible=false;const auto unrelated=window.objects[1].mesh;
    window.refresh(0);window.setFaceSelection({6});const auto selection=window.objects[0].selectedFaces;
    window.viewport->home();window.show();app.processEvents();
    require(window.save(directory+"/source.stl"),"Analysis source export failed");
    auto history=window.history.size();meshmixer::recovered::FaceSelection expected;
    auto run=[&](bool accept,bool immediateCancel,bool revise){
      QString failure;QTimer poll;unsigned ticks=0,phase=0;
      QTimer::singleShot(0,&window,[&]{
        auto dialog=window.activeToolDialog;if(!dialog){failure="Analysis dialog missing";return;}
        dialog->findChild<QDoubleSpinBox*>("thicknessThreshold")->setValue(asset?4.5:2.5);
        dialog->findChild<QDoubleSpinBox*>("thicknessSpacing")->setValue(asset?1.5:1);
        dialog->findChild<QPushButton*>("thicknessRun")->click();
        if(immediateCancel)dialog->reject();else poll.start(10);
      });
      QObject::connect(&poll,&QTimer::timeout,[&]{try{
        auto dialog=window.activeToolDialog;auto thin=dialog->findChild<QPushButton*>("thicknessSelectThin");
        auto analyze=dialog->findChild<QPushButton*>("thicknessRun");auto keep=dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
        if(++ticks>6000)throw std::runtime_error("Thickness preview timed out");
        if(thin->isEnabled()){
          require(window.viewport->diagnosticColors.size()==window.objects[0].mesh->triangle_pool().state().live_count,"Heatmap omitted faces");
          if(revise && phase==0){phase=1;dialog->findChild<QDoubleSpinBox*>("thicknessThreshold")->setValue(asset?4.4:2.4);
            require(!thin->isEnabled() && !keep->isEnabled() && window.viewport->diagnosticColors.empty(),"Parameter change retained stale findings");analyze->click();return;}
          thin->click();expected=window.objects[0].selectedFaces;
          require(!expected.empty(),"No thin region could be selected");
          require(window.properties->text().contains(QString("%1 faces selected").arg(expected.size())),"Sidebar selection count was stale during analysis");
          if(!asset)require(expected==meshmixer::recovered::FaceSelection{0,1,2,3},"Heatmap selected wrong slab faces");
          auto findings=dialog->findChild<QListWidget*>("thicknessFindings");
          require(findings->count()>0,"Thin regions were not associated with findings");
          findings->setCurrentRow(0);
          require(!window.objects[0].selectedFaces.empty() && std::includes(expected.begin(),expected.end(),window.objects[0].selectedFaces.begin(),window.objects[0].selectedFaces.end()),"Finding selected faces outside the measured thin region");
          thin->click();
          require(keep->isEnabled() && !window.eraseFacesAction->isEnabled() && !window.list->isEnabled(),"Diagnostic selection enabled conflicting edits");
          const auto path=QDir(directory).absoluteFilePath("measurements.json");QFile::remove(path);
          QTimer::singleShot(0,[&,path]{for(auto widget:QApplication::topLevelWidgets())if(auto picker=qobject_cast<QFileDialog*>(widget)){
            picker->selectFile(path);QMetaObject::invokeMethod(picker,"accept",Qt::DirectConnection);return;}});
          dialog->findChild<QPushButton*>("thicknessSave")->click();
          QFile report(path);require(report.open(QIODevice::ReadOnly),"Measurement report save failed");auto json=QJsonDocument::fromJson(report.readAll()).object();
          require(json["thin_faces"].toInt()==int(expected.size()) && !json["continuous_minimum_certified"].toBool(true) && json["samples"].toDouble()>0,"Saved report omitted findings or overstated certification");
          require(window.grab().save(directory+"/thickness-preview.png") && dialog->grab().save(directory+"/thickness-controls.png"),"Analysis screenshots failed");
          poll.stop();if(accept)dialog->accept();else dialog->reject();
        }else if(analyze->isEnabled())throw std::runtime_error(dialog->findChild<QLabel*>("thicknessStatus")->text().toStdString());
      }catch(const std::exception& e){failure=e.what();poll.stop();if(window.activeToolDialog)window.activeToolDialog->reject();}});
      window.thicknessAction->trigger();require(failure.isEmpty(),failure.toLocal8Bit().constData());
    };
    run(false,true,false);
    require(window.objects[0].selectedFaces==selection && window.history.size()==history,"Computation cancel changed selection/history");
    run(false,false,true);
    require(window.objects[0].selectedFaces==selection && window.history.size()==history && window.viewport->diagnosticColors.empty(),"Close left preview selection/colors/history behind");
    run(true,false,false);
    require(window.objects[0].selectedFaces==expected && window.history.size()==history+1 && window.viewport->diagnosticColors.empty(),"Keep selection did not commit exactly one history entry");
    require(scene_io::encodeMesh(*window.objects[0].mesh)==source && window.objects[0].id==identity && window.objects[0].transform==transform && window.objects[1].mesh==unrelated,"Analysis changed source or unrelated object");
    window.undoAction->trigger();require(window.objects[0].selectedFaces==selection,"Analysis selection undo failed");
    window.redoAction->trigger();require(window.objects[0].selectedFaces==expected,"Analysis selection redo failed");
    require(window.saveProject(directory+"/analyzed.meshlux",false),"Diagnostic selection project save failed");
    std::cout<<"Actual asynchronous analysis, heatmap/selection, report Save dialog, stale-result invalidation, Cancel/Keep selection, source integrity and Undo/Redo passed\n";
  }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

#include "../native/ui/window.hpp"
#include <QProcess>
#include <QTemporaryDir>
#include <iostream>
#include <stdexcept>
static void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
static QByteArray read(const QString& path){QFile f(path);require(f.open(QIODevice::ReadOnly),"Cannot read workflow artifact");return f.readAll();}
static void write(const QString& path,const QByteArray& bytes){QFile f(path);require(f.open(QIODevice::WriteOnly) && f.write(bytes)==bytes.size(),"Cannot write test artifact");}
int main(int argc,char** argv){QApplication app(argc,argv);try{
  if(argc==4 && QString::fromLocal8Bit(argv[1])=="--preferences"){
    QSettings::setDefaultFormat(QSettings::IniFormat);QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,QString::fromLocal8Bit(argv[2]));
    Window w;w.enableUserPreferences();require(w.flipZYAction->isChecked()==(QString::fromLocal8Bit(argv[3])=="1"),"Preference did not persist across processes");return 0;
  }
  if(argc==4 && QString::fromLocal8Bit(argv[1])=="--asset"){
    const QString out=QString::fromLocal8Bit(argv[3]);QDir().mkpath(out);Window w;w.flipZYAction->setChecked(true);
    require(w.load(QString::fromLocal8Bit(argv[2]),false),"Converted real asset import failed");w.weldAction->trigger();require(w.save(out+"/roundtrip.stl"),"Real asset roundtrip export failed");
    w.flipZYAction->setChecked(false);require(w.save(out+"/imported-world.stl"),"Real asset world export failed");w.flipZYAction->setChecked(true);
    QString failure;QTimer::singleShot(0,&w,[&]{auto d=w.activeToolDialog;try{require(d,"Real asset Align missing");d->findChild<QComboBox*>("alignSource")->setCurrentIndex(0);d->findChild<QComboBox*>("alignDestination")->setCurrentIndex(0);require(d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->isEnabled(),"Real asset Align preview failed");d->accept();}catch(const std::exception& e){failure=e.what();if(d)d->reject();}});w.alignAction->trigger();
    require(failure.isEmpty() && w.save(out+"/export-on.obj") && w.save(out+"/aligned.stl") && w.saveProject(out+"/converted.meshlux",false),"Converted real asset Align/persistence failed");return 0;
  }
  require(argc>=3,"Expected fixture root and output directory");const bool reopen=QString::fromLocal8Bit(argv[1])=="--reopen";
  const QString directory=QString::fromLocal8Bit(argv[2]);QDir().mkpath(directory);
  if(reopen){Window w;require(w.openProject(directory+"/converted.meshlux",false) && w.flipZYAction->isChecked(),"Project did not restore mesh coordinate mode");require(w.save(directory+"/fresh-export.obj") && read(directory+"/fresh-export.obj")==read(directory+"/export-on.obj"),"Fresh-process converted export differs");return 0;}
  const QString fixture=QString::fromLocal8Bit(argv[1])+"/align-original/offset-base-y.obj";
  QTemporaryDir preferences;require(preferences.isValid(),"Temporary settings path failed");QSettings::setDefaultFormat(QSettings::IniFormat);QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,preferences.path());
  auto checkPreference=[&](bool enabled){QProcess child;child.start(QString::fromLocal8Bit(argv[0]),{"--preferences",preferences.path(),enabled?"1":"0"});require(child.waitForFinished(10000) && child.exitStatus()==QProcess::NormalExit && child.exitCode()==0,"Fresh preference process failed");};
  Window w;w.enableUserPreferences();require(!w.flipZYAction->isChecked(),"New preference changed legacy native default");require(w.load(fixture,false),"No-conversion fixture import failed");
  const auto source=w.objects[0];const auto history=w.history.size();const auto encoded=scene_io::encodeMesh(*source.mesh);const auto selection=w.viewport->selectedObjects;
  require(w.save(directory+"/export-off.obj"),"Unconverted export failed");
  w.flipZYAction->trigger();require(w.flipZYAction->isChecked() && w.objects[0].transform==source.transform && scene_io::encodeMesh(*w.objects[0].mesh)==encoded && w.objects[0].id==source.id && w.viewport->selectedObjects==selection && w.history.size()==history,"Changing file coordinates moved or replaced scene geometry/history");
  checkPreference(true);
  require(w.save(directory+"/export-on.obj") && w.save(directory+"/export-on.stl") && w.save(directory+"/export-on-ascii.stl",true) && w.saveProject(directory+"/converted.meshlux",false),"Converted exports/project failed");
  auto root=QJsonDocument::fromJson(read(directory+"/converted.meshlux")).object();require(root["version"].toInt()==2 && root["flipZY"].toBool(),"Coordinate intent not stored in versioned project");
  w.flipZYAction->setChecked(false);checkPreference(false);Window restored;restored.enableUserPreferences();require(restored.openProject(directory+"/converted.meshlux",false) && restored.flipZYAction->isChecked(),"Project coordinate override ignored");checkPreference(false);
  auto legacy=root;legacy["version"]=1;legacy.remove("flipZY");write(directory+"/legacy.meshlux",QJsonDocument(legacy).toJson());
  require(restored.openProject(directory+"/legacy.meshlux",false) && !restored.flipZYAction->isChecked() && restored.save(directory+"/legacy-export.obj") && read(directory+"/legacy-export.obj")==read(directory+"/export-off.obj"),"Legacy project acquired a new coordinate convention");
  auto corrupt=root;corrupt["flipZY"]="true";write(directory+"/bad-setting.meshlux",QJsonDocument(corrupt).toJson());const auto identity=restored.objects[0].id;
  require(!restored.openProject(directory+"/bad-setting.meshlux",false) && restored.objects[0].id==identity && !restored.flipZYAction->isChecked(),"Invalid coordinate metadata changed the current scene");
  restored.flipZYAction->setChecked(true);require(restored.openProject(QString::fromLocal8Bit(argv[1])+"/legacy-native/align-v1.meshlux",false) && !restored.flipZYAction->isChecked() && restored.save(directory+"/archived-v1.stl") && read(directory+"/archived-v1.stl")==read(QString::fromLocal8Bit(argv[1])+"/legacy-native/align-v1.stl"),"Archived version-1 project changed its export");checkPreference(true);
  Window imported;imported.flipZYAction->setChecked(true);require(imported.load(fixture,false),"Converted import failed");require(imported.objects[0].transform.isIdentity(),"Import conversion leaked into object-local tool axes");require(imported.save(directory+"/roundtrip.obj") && imported.save(directory+"/roundtrip.stl"),"Converted roundtrip export failed");
  const auto world=scene_io::transformedMesh(imported.objects[0]);std::ofstream inside((directory+"/imported-world.stl").toStdString(),std::ios::binary);meshmixer::recovered::write_binary_stl(inside,{world.get()});inside.close();
  Window raw;raw.flipZYAction->setChecked(true);require(raw.load(QString::fromLocal8Bit(argv[1])+"/align-original/offset-import.obj",false),"Raw box converted import failed");raw.flipZYAction->setChecked(false);require(raw.save(directory+"/raw-imported-world.obj"),"Raw imported world export failed");
  raw.flipZYAction->setChecked(true);QString alignFailure;QTimer::singleShot(0,&raw,[&]{auto d=raw.activeToolDialog;try{require(d,"Converted Align dialog missing");require(d->findChild<QComboBox*>("alignSourceUp")->currentIndex()==0,"Align source default is not scene Y");d->findChild<QComboBox*>("alignSource")->setCurrentIndex(0);require(d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->isEnabled(),"Converted base Align failed");d->accept();}catch(const std::exception& e){alignFailure=e.what();if(d)d->reject();}});raw.alignAction->trigger();require(alignFailure.isEmpty() && raw.save(directory+"/converted-base-align.obj"),"Converted import/Align/export chain failed");
  require(imported.load(fixture,false),"Converted append failed");QMatrix4x4 translate;translate.translate(10,20,30);imported.objects[1].transform=translate*imported.objects[1].transform;imported.selectObjects({0,1},0);
  require(imported.save(directory+"/multiple.obj") && imported.save(directory+"/multiple.stl"),"Multiple-object conversion failed");
  // File-coordinate preference is not geometry history: Undo must not toggle it.
  imported.flipZYAction->setChecked(false);imported.undoAction->trigger();require(!imported.flipZYAction->isChecked() && imported.objects.size()==1,"Geometry Undo changed the file preference");
  // Match original: existing world geometry, enable conversion, default world-Y cut.
  w.flipZYAction->setChecked(true);QString failure;QTimer poll;unsigned ticks=0;
  QTimer::singleShot(0,&w,[&]{auto d=w.activeToolDialog;try{require(d,"Plane Cut dialog missing");require(d->findChild<QDoubleSpinBox*>("cutNormal1")->value()==1 && d->findChild<QDoubleSpinBox*>("cutNormal2")->value()==0,"Default cut is not original world Y");d->findChild<QPushButton*>("cutUpdate")->click();poll.start(5);}catch(const std::exception& e){failure=e.what();if(d)d->reject();}});
  QObject::connect(&poll,&QTimer::timeout,[&]{auto d=w.activeToolDialog;auto ok=d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);if(ok->isEnabled()){poll.stop();d->accept();}else if(++ticks>2000){failure="Converted cut timed out";poll.stop();d->reject();}});
  w.planeCutAction->trigger();require(failure.isEmpty(),failure.toLocal8Bit().constData());require(w.save(directory+"/default-cut.obj"),"Converted cut export failed");
  bool reopened=false;QTimer::singleShot(0,&w,[&]{auto d=w.activeToolDialog;if(d){reopened=true;d->reject();}});w.undoAction->trigger();require(reopened && w.flipZYAction->isChecked() && w.objects[0].id==source.id && w.objects[0].transform==source.transform && scene_io::encodeMesh(*w.objects[0].mesh)==encoded,"Converted cut Undo lost source or mode");
  require(w.save(directory+"/undo-export.obj") && read(directory+"/undo-export.obj")==read(directory+"/export-on.obj"),"Converted Undo export differs");
  std::cout<<"File-coordinate conversion, source preservation, OBJ/STL/multiple objects, persistent preference, project/legacy recovery, default cut and Undo passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

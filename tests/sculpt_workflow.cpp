#include "../native/ui/window.hpp"
#include <iostream>
#include <stdexcept>
static void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
int main(int argc,char** argv) {
    QApplication app(argc,argv);app.setStyle("Fusion");
    try {
        if(argc<2)return 2;
        if(QString::fromLocal8Bit(argv[1])=="--reopen") {
            if(argc<3)return 2;
            const QString path=QString::fromLocal8Bit(argv[2]);
            Window reopened;
            require(reopened.openProject(path+"/sculpt.meshlux",false),"Fresh process could not open sculpt project");
            require(reopened.objects.size()==2 && reopened.viewport->selected==0 && !reopened.objects[1].visible,"Fresh process lost scene relationships");
            require(reopened.save(path+"/fresh-process.stl"),"Fresh process export failed");
            QFile a(path+"/sculpt.stl"),b(path+"/fresh-process.stl");
            require(a.open(QIODevice::ReadOnly) && b.open(QIODevice::ReadOnly) && a.readAll()==b.readAll(),"Fresh process changed exported geometry");
            std::cout<<"Fresh-process sculpt project reopening and byte-identical export passed\n";return 0;
        }
        const QString directory=QString::fromLocal8Bit(argv[1]);QDir().mkpath(directory);
        Window window;
        if(argc>2) require(window.load(QString::fromLocal8Bit(argv[2]),false),"Source import failed");
        else window.insertSphere();
        const auto source=scene_io::encodeMesh(*window.objects[0].mesh);
        const auto identity=window.objects[0].id;
        window.objects[0].transform.translate(13,-7,3);
        window.objects[0].transform.rotate(23,0,1,0);window.objects[0].transform.scale(1.3);
        const auto transform=window.objects[0].transform;
        window.insertSphere();window.objects[1].transform.translate(250,0,0);window.objects[1].visible=false;
        const auto other=window.objects[1].mesh;
        window.refresh(0);window.viewport->home();window.show();app.processEvents();
        require(window.save(directory+"/source.stl"),"Source export failed");
        window.allFacesAction->trigger();
        const auto selectedFaces=window.objects[0].selectedFaces;
        auto point=[&]{
            window.viewport->repaint();
            QPointF best;double distance=1e30;
            for(int y=40;y<window.viewport->height()-40;y+=3)for(int x=40;x<window.viewport->width()-40;x+=3) {
                int face=window.viewport->depthBuffer.faceAt({double(x),double(y)});
                if(face<0 || window.viewport->faces[face].object!=0)continue;
                double d=std::hypot(x-window.viewport->width()*.5,y-window.viewport->height()*.5);
                if(d<distance){distance=d;best={double(x),double(y)};}
            }
            require(distance<1e29,"No visible sculpt target");return best;
        };
        auto stroke=[&](QPointF start,QPointF delta,Qt::KeyboardModifiers modifiers=Qt::NoModifier){
            QMouseEvent press(QEvent::MouseButtonPress,start,Qt::LeftButton,Qt::LeftButton,modifiers);
            QApplication::sendEvent(window.viewport,&press);
            if(!delta.isNull()) {
                QMouseEvent move(QEvent::MouseMove,start+delta,Qt::NoButton,Qt::LeftButton,modifiers);
                QApplication::sendEvent(window.viewport,&move);
            }
            QMouseEvent release(QEvent::MouseButtonRelease,start+delta,Qt::LeftButton,Qt::NoButton,modifiers);
            QApplication::sendEvent(window.viewport,&release);window.viewport->repaint();
        };
        QString failure;
        auto exercise=[&](bool accept){
            QTimer::singleShot(0,&window,[&,accept]{
                try {
                    auto* dialog=window.activeToolDialog;require(dialog,"Sculpt dialog missing");
                    auto* radius=dialog->findChild<QDoubleSpinBox*>("sculptRadius");
                    auto* strength=dialog->findChild<QDoubleSpinBox*>("sculptStrength");
                    auto* brush=dialog->findChild<QComboBox*>("sculptBrush");
                    auto* undo=dialog->findChild<QPushButton*>("sculptUndo");
                    require(radius && strength && brush && undo,"Sculpt controls missing");
                    radius->setValue(radius->value()*2);strength->setValue(.35);
                    const auto before=scene_io::encodeMesh(*window.objects[0].mesh);
                    stroke(point(),{});
                    require(scene_io::encodeMesh(*window.objects[0].mesh)!=before,"Inflate mouse stroke had no effect");
                    require(undo->isEnabled(),"Undo stroke was unavailable");undo->click();
                    require(scene_io::encodeMesh(*window.objects[0].mesh)==before,"Undo stroke did not restore geometry and normals");
                    stroke(point(),{});
                    const auto inflated=scene_io::encodeMesh(*window.objects[0].mesh);
                    stroke(point(),{},Qt::ShiftModifier);
                    require(scene_io::encodeMesh(*window.objects[0].mesh)!=inflated,"Shift smooth stroke had no effect");
                    brush->setCurrentIndex(2);const auto smooth=scene_io::encodeMesh(*window.objects[0].mesh);
                    stroke(point(),{8,0});require(scene_io::encodeMesh(*window.objects[0].mesh)!=smooth,"Drag mouse stroke had no effect");
                    const auto sculpted=scene_io::encodeMesh(*window.objects[0].mesh);
                    stroke(point(),{10,2},Qt::AltModifier);
                    require(scene_io::encodeMesh(*window.objects[0].mesh)==sculpted,"Alt navigation sculpted geometry");
                    require(window.objects[0].id==identity && window.objects[0].transform==transform && window.objects[1].mesh==other,
                            "Sculpt changed identity, transform or unrelated geometry");
                    require(window.grab().save(directory+"/sculpt-preview.png"),"Preview screenshot failed");
                    require(dialog->grab().save(directory+"/sculpt-controls.png"),"Brush controls screenshot failed");
                    if(accept)dialog->accept();else dialog->reject();
                }catch(const std::exception& e){failure=e.what();if(window.activeToolDialog)window.activeToolDialog->reject();}
            });
            window.sculptAction->trigger();require(failure.isEmpty(),failure.toLocal8Bit().constData());
        };
        auto history=window.history.size();
        exercise(false);
        require(scene_io::encodeMesh(*window.objects[0].mesh)==source && window.history.size()==history && window.objects[0].selectedFaces==selectedFaces,
                "Cancel changed source geometry or history");
        require(!window.viewport->sculptMode && !window.viewport->previewNavigation,"Cancel left sculpt interaction active");
        exercise(true);
        auto edited=scene_io::encodeMesh(*window.objects[0].mesh);
        require(edited!=source && window.history.size()==history+1,"Accept did not create one geometry history entry");
        window.undoAction->trigger();require(scene_io::encodeMesh(*window.objects[0].mesh)==source,"Geometry undo failed");
        window.redoAction->trigger();require(scene_io::encodeMesh(*window.objects[0].mesh)==edited,"Geometry redo failed");
        auto beforeReport=meshmixer::recovered::inspect_mesh(*scene_io::decodeMesh(source));
        auto afterReport=meshmixer::recovered::inspect_mesh(*window.objects[0].mesh);
        require(afterReport.boundary_count==beforeReport.boundary_count && afterReport.components==beforeReport.components &&
                !afterReport.degenerate_faces && !afterReport.nonmanifold_edges && !afterReport.winding_edges,"Sculpt damaged geometry");
        require(window.saveProject(directory+"/sculpt.meshlux",false) && window.save(directory+"/sculpt.stl"),"Sculpt persistence/export failed");
        Window reopened;require(reopened.openProject(directory+"/sculpt.meshlux",false),"Sculpt project reopen failed");
        require(scene_io::encodeMesh(*reopened.objects[0].mesh)==edited && reopened.objects[0].id==identity &&
                reopened.objects[0].transform==transform && reopened.objects[0].selectedFaces==selectedFaces &&
                reopened.viewport->surfaceMode && !reopened.objects[1].visible,"Reopen lost sculpt scene state");
        require(reopened.save(directory+"/reopened.stl"),"Reopened sculpt export failed");
        QFile first(directory+"/sculpt.stl"),second(directory+"/reopened.stl");
        require(first.open(QIODevice::ReadOnly) && second.open(QIODevice::ReadOnly) && first.readAll()==second.readAll(),"Reopen changed exported sculpt geometry");
        // Continue editing the sculpted mesh through actual Inspector repair.
        if(afterReport.boundary_count==1) {
            window.inspectAction->trigger();
            int row=-1;
            for(unsigned i=0;i<window.inspector->report.findings.size();++i)
                if(window.inspector->report.findings[i].kind==meshmixer::recovered::FindingKind::Boundary){row=i;break;}
            require(row>=0,"Sculpted opening was not diagnosed");window.inspector->findings->setCurrentRow(row);
            require(window.inspector->fillButton->isEnabled(),"Sculpted opening could not be repaired");
            QTimer::singleShot(0,&window,[&]{if(window.activeToolDialog)window.activeToolDialog->accept();});
            window.inspector->fillButton->click();
        }
        const auto repaired=meshmixer::recovered::inspect_mesh(*window.objects[0].mesh);
        require(repaired.volume_reliable && !repaired.boundary_count,"Sculpt-to-repair continuation did not produce a closed mesh");
        window.select(0);
        require(window.save(directory+"/repaired.stl") && window.saveProject(directory+"/repaired.meshlux",false),"Repaired sculpt output save failed");
        // An interchange consumer loads the actual exported geometry for a cut.
        auto imported=meshmixer::recovered::read_mesh_file((directory+"/repaired.stl").toStdString());
        auto welded=meshmixer::recovered::weld_exact(*imported[0].mesh);
        auto bounds=meshmixer::recovered::inspect_mesh(*welded);
        Mesh cutter;float lo[3],hi[3];
        for(int k=0;k<3;++k){float margin=float(bounds.maximum[k]-bounds.minimum[k]);lo[k]=bounds.minimum[k]-margin;hi[k]=bounds.maximum[k]+margin;}
        lo[0]=float((bounds.minimum[0]+bounds.maximum[0])*.5);
        for(auto p:std::vector<std::array<float,3>>{{lo[0],lo[1],lo[2]},{hi[0],lo[1],lo[2]},{hi[0],hi[1],lo[2]},{lo[0],hi[1],lo[2]},
                                                  {lo[0],lo[1],hi[2]},{hi[0],lo[1],hi[2]},{hi[0],hi[1],hi[2]},{lo[0],hi[1],hi[2]}})cutter.append_vertex(p.data());
        for(auto f:std::vector<std::array<unsigned,3>>{{0,2,1},{0,3,2},{4,5,6},{4,6,7},{0,1,5},{0,5,4},{1,2,6},{1,6,5},{2,3,7},{2,7,6},{3,0,4},{3,4,7}})
            cutter.append_triangle(f[0],f[1],f[2]);
        meshmixer::recovered::BooleanOptions boolean;
        auto cut=meshmixer::recovered::mesh_boolean(*welded,cutter,meshmixer::recovered::BooleanOperation::Difference,boolean);
        const auto cutReport=meshmixer::recovered::inspect_mesh(*cut);
        require(cutReport.volume_reliable && cutReport.signed_volume>0 && cutReport.signed_volume<bounds.signed_volume && cutReport.maximum[0]<=lo[0]+1e-3,
                "Exported sculpt/repair could not continue through a valid Boolean cut");
        std::ofstream cutFile((directory+"/continued-cut.stl").toStdString(),std::ios::binary);
        meshmixer::recovered::write_binary_stl(cutFile,{cut.get()});cutFile.close();
        QFile receipt(directory+"/workflow.json");require(receipt.open(QIODevice::WriteOnly),"Receipt could not be written");
        receipt.write(QJsonDocument(QJsonObject{{"passed",true},{"sculpt_faces",int(reopened.objects[0].mesh->triangle_pool().state().live_count)},
              {"cancel_preserves_source",true},{"stroke_undo",true},{"geometry_undo_redo",true},{"reopened_export_identical",true},
              {"repaired_volume",bounds.signed_volume},{"continued_cut_volume",cutReport.signed_volume}}).toJson());
        std::cout<<"Actual Inflate/Smooth/Drag mouse strokes, Alt navigation, stroke undo, Cancel/Accept, geometry history, transformed object identity, unrelated source preservation and project/export reopening passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

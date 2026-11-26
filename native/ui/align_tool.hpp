#pragma once
#include "window.hpp"
#include "alignment.hpp"
inline void Window::alignDialog(const AlignSession* resumed){
    using namespace meshmixer::recovered;
    const int index=viewport->selected;if(activeToolDialog || index<0 || viewport->selectedObjects.size()!=1)return;
    const auto scene=objects;const auto original=objects[index];const auto oldHint=viewport->placementHint;
    if(resumed && resumed->object!=original.id)return;
    const auto bounds=inspect_mesh(*original.mesh);QVector3D center;
    for(int k=0;k<3;++k)center[k]=(bounds.minimum[k]+bounds.maximum[k])*.5;
    QDialog dialog(this);dialog.setObjectName("alignDialog");dialog.setWindowTitle("Align");auto layout=new QFormLayout(&dialog);
    dialog.setProperty("resumedAlign",resumed!=nullptr);
    if(resumed)for(const auto& key:{QKeySequence("Ctrl+Y"),QKeySequence("Ctrl+Shift+Z")}){auto shortcut=new QShortcut(key,&dialog);connect(shortcut,&QShortcut::activated,&dialog,[this]{redoAction->trigger();});}
    auto source=new QComboBox;source->setObjectName("alignSource");source->addItems({"Base Point","Center Point","Surface Point"});source->setCurrentIndex(2);layout->addRow("Source",source);
    auto up=new QComboBox;up->setObjectName("alignSourceUp");up->addItems({"Y","Z","X"});layout->addRow("Source up axis (base / center)",up);
    auto destination=new QComboBox;destination->setObjectName("alignDestination");destination->addItems({"World Origin / Y-up","World Origin / Z-up","World Origin / X-up","Plane","Surface Point"});destination->setCurrentIndex(2);layout->addRow("Destination",destination);
    auto mode=new QComboBox;mode->setObjectName("alignTransformation");mode->addItems({"Translate Only","Translate and Rotate"});mode->setCurrentIndex(1);layout->addRow("Transformation",mode);
    auto flip=new QCheckBox("Flip");flip->setObjectName("alignFlip");layout->addRow(flip);
    auto planeControls=new QWidget;auto planeLayout=new QFormLayout(planeControls);planeLayout->setContentsMargins(0,0,0,0);
    std::array<QDoubleSpinBox*,3> planePoint,planeNormal;
    for(int k=0;k<3;++k)for(int normal=0;normal<2;++normal){auto c=new QDoubleSpinBox;c->setDecimals(6);c->setRange(-1e20,1e20);c->setObjectName(QString(normal?"alignPlaneNormal%1":"alignPlanePoint%1").arg(k));c->setValue(normal && k==1?1:0);(normal?planeNormal:planePoint)[k]=c;planeLayout->addRow(QString(normal?"Plane normal %1":"Plane origin %1").arg(QString("XYZ")[k]),c);}layout->addRow(planeControls);
    auto roll=new QDoubleSpinBox;roll->setObjectName("alignRoll");roll->setRange(-360,360);roll->setDecimals(3);layout->addRow("Roll about destination normal (degrees)",roll);
    auto message=new QLabel;message->setObjectName("alignStatus");message->setTextFormat(Qt::PlainText);message->setWordWrap(true);layout->addRow(message);
    auto reset=new QPushButton("Clear picked points");reset->setObjectName("alignReset");layout->addRow(reset);
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);buttons->button(QDialogButtonBox::Ok)->setText("Accept");layout->addRow(buttons);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    std::optional<alignment::Frame> pickedSource,pickedDestination;QMatrix4x4 edited;bool valid=false;
    if(resumed){source->setCurrentIndex(resumed->source);destination->setCurrentIndex(resumed->destination);up->setCurrentIndex(resumed->up);mode->setCurrentIndex(resumed->mode);flip->setChecked(resumed->flip);roll->setValue(resumed->roll);pickedSource=resumed->pickedSource;pickedDestination=resumed->pickedDestination;for(int k=0;k<3;++k){planePoint[k]->setValue(resumed->planePoint[k]);planeNormal[k]->setValue(resumed->planeNormal[k]);}}
    auto preview=[&]{objects=scene;valid=false;viewport->guideSegments.clear();buttons->button(QDialogButtonBox::Ok)->setEnabled(false);flip->setEnabled(mode->currentIndex()==1);roll->setEnabled(mode->currentIndex()==1);planeControls->setVisible(destination->currentIndex()==3);up->setEnabled(source->currentIndex()!=2);
        try{
            alignment::Frame from;
            if(source->currentIndex()==2){if(!pickedSource)throw std::invalid_argument("Click a point on the selected source mesh. Shift-click a different object to choose a surface destination.");from=*pickedSource;}
            else{const int axis=up->currentIndex()==0?1:up->currentIndex()==1?2:0;auto p=center;QVector3D n;n[axis]=1;if(source->currentIndex()==0)p[axis]=bounds.minimum[axis];from={original.transform.map(p),original.transform.mapVector(n)};}
            alignment::Frame to;
            if(destination->currentIndex()==4){if(!pickedDestination)throw std::invalid_argument("Shift-click a point on another object for the destination.");to=*pickedDestination;}
            else if(destination->currentIndex()==3)for(int k=0;k<3;++k){to.point[k]=planePoint[k]->value();to.normal[k]=planeNormal[k]->value();}
            else{to.point={};to.normal=destination->currentIndex()==0?QVector3D(0,1,0):destination->currentIndex()==1?QVector3D(0,0,1):QVector3D(1,0,0);}
            edited=alignment::transform(original.transform,from,to,mode->currentIndex()==1,flip->isChecked(),roll->value());objects[index].transform=edited;
            const float radius=std::max(.001, std::sqrt(std::pow(bounds.maximum[0]-bounds.minimum[0],2)+std::pow(bounds.maximum[1]-bounds.minimum[1],2)+std::pow(bounds.maximum[2]-bounds.minimum[2],2))*.15);
            viewport->guideSegments.push_back({to.point,to.point+to.normal.normalized()*radius});
            message->setText("Alignment preview. Click source / Shift-click destination surface. Drag to orbit; Alt-drag also orbits. Accept commits the object transform.");valid=true;buttons->button(QDialogButtonBox::Ok)->setEnabled(true);
        }catch(const std::exception& e){message->setText(e.what());}viewport->update();
    };
    for(auto combo:{source,up,mode})connect(combo,qOverload<int>(&QComboBox::currentIndexChanged),&dialog,[&](int){preview();});
    connect(destination,qOverload<int>(&QComboBox::currentIndexChanged),&dialog,[&](int){preview();});
    for(auto controls:{planePoint,planeNormal})for(auto c:controls)connect(c,qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&](double){preview();});
    connect(roll,qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&](double){preview();});
    connect(flip,&QCheckBox::toggled,&dialog,[&](bool){preview();});connect(reset,&QPushButton::clicked,&dialog,[&]{pickedSource.reset();pickedDestination.reset();preview();});
    viewport->placementMode=true;viewport->placementHint="Click source surface  ·  Shift-click destination surface  ·  Drag to orbit  ·  Middle-drag to pan";
    viewport->surfacePointPicked=[&](Viewport::SurfaceHit hit){
        const bool target=hit.modifiers&Qt::ShiftModifier;if((target && hit.object==index) || (!target && hit.object!=index))return;
        const auto& object=scene[hit.object];const auto& face=object.mesh->triangle_pool().record(hit.triangle);QVector3D p[3];
        for(int k=0;k<3;++k){auto& v=object.mesh->vertex_pool().record(face.vertices[k]).position;p[k]=object.transform.map({v[0],v[1],v[2]});}
        auto normal=QVector3D::crossProduct(p[1]-p[0],p[2]-p[0]).normalized();if(object.transform.determinant()<0)normal=-normal;
        alignment::Frame frame{object.transform.map(hit.point),normal};
        if(target){pickedDestination=frame;destination->setCurrentIndex(4);}else{pickedSource=frame;source->setCurrentIndex(2);}preview();
    };
    preview();const bool accepted=runToolDialog(dialog)==QDialog::Accepted && valid;
    const bool redoRequested=dialog.property("redoAlignRequested").toBool();
    if(resumed && !redoRequested)future.clear();
    viewport->placementMode=false;viewport->placementHint=oldHint;viewport->surfacePointPicked={};viewport->guideSegments.clear();objects=scene;
    if(accepted && edited!=original.transform){
        AlignSession session;session.object=original.id;session.source=source->currentIndex();session.destination=destination->currentIndex();session.up=up->currentIndex();session.mode=mode->currentIndex();session.flip=flip->isChecked();session.roll=roll->value();session.pickedSource=pickedSource;session.pickedDestination=pickedDestination;for(int k=0;k<3;++k){session.planePoint[k]=planePoint[k]->value();session.planeNormal[k]=planeNormal[k]->value();}
        checkpoint();history.back().resumeAlign=session;objects[index].transform=edited;refresh(index);
    }updateProperties();viewport->update();if(redoRequested)redoAction->trigger();
}

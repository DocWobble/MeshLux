#pragma once
#include "window.hpp"
#include "sculpt.hpp"
inline void Window::sculptDialog() {
    const int index=viewport->selected;
    if(activeToolDialog || index<0 || viewport->selectedObjects.size()!=1 || !objects[index].visible) return;
    const auto original=objects[index].mesh;
    const auto selection=objects[index].selectedFaces;
    const auto inspection=meshmixer::recovered::inspect_mesh(*original);
    if(inspection.nonmanifold_edges || inspection.nonmanifold_vertices || inspection.nonfinite_faces ||
       inspection.degenerate_faces || inspection.winding_edges || inspection.duplicate_faces) {
        statusBar()->showMessage("Repair nonmanifold, degenerate or inconsistently wound geometry before sculpting.",10000);return;
    }
    QDialog dialog(this);dialog.setWindowTitle("Sculpt");dialog.setObjectName("sculptDialog");
    auto layout=new QFormLayout(&dialog);
    auto brush=new QComboBox;brush->setObjectName("sculptBrush");
    brush->addItems({"Inflate","Smooth","Drag"});layout->addRow("Brush",brush);
    auto radius=new QDoubleSpinBox;radius->setObjectName("sculptRadius");
    radius->setDecimals(6);radius->setRange(.000001,1e9);
    double diagonal=0;for(int k=0;k<3;++k)diagonal+=std::pow(inspection.maximum[k]-inspection.minimum[k],2);
    radius->setValue(std::max(.000001,std::sqrt(diagonal)*.08));
    layout->addRow("Radius (object units)",radius);
    auto strength=new QDoubleSpinBox;strength->setObjectName("sculptStrength");
    strength->setRange(0,1);strength->setSingleStep(.05);strength->setValue(.25);
    layout->addRow("Strength",strength);
    auto boundary=new QCheckBox("Keep open boundaries fixed");boundary->setChecked(true);
    boundary->setObjectName("sculptBoundary");layout->addRow(boundary);
    auto message=new QLabel(selection.empty()?"Drag on the selected object. Shift smooths; Ctrl inverts Inflate.":"Only selected faces can move. Shared selection boundaries stay fixed.");
    message->setWordWrap(true);message->setTextFormat(Qt::PlainText);message->setObjectName("sculptMessage");layout->addRow(message);
    auto instructions=new QLabel("Alt + drag or right-drag orbits; middle-drag pans. Scroll zooms. Weld imported STL seams before sculpting; Remesh provides finer detail.");
    instructions->setWordWrap(true);layout->addRow(instructions);
    auto undo=new QPushButton("Undo stroke");undo->setObjectName("sculptUndo");undo->setEnabled(false);layout->addRow(undo);
    auto reset=new QPushButton("Reset strokes");reset->setObjectName("sculptReset");layout->addRow(reset);
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText("Accept");layout->addRow(buttons);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    using Snapshot=std::pair<std::shared_ptr<Mesh>,meshmixer::recovered::FaceSelection>;
    std::vector<Snapshot> strokes;
    Snapshot before;
    bool strokeActive=false;
    viewport->sculptMode=true;viewport->brushRadius=radius->value();
    connect(radius,qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&](double value){viewport->brushRadius=value;viewport->update();});
    viewport->sculptStarted=[&]{before={objects[index].mesh,objects[index].selectedFaces};strokeActive=true;};
    viewport->sculptSample=[&](int object,unsigned face,QVector3D center,QVector3D delta,Qt::KeyboardModifiers modifiers){
        if(object!=index || !strokeActive) return;
        meshmixer::recovered::SculptOptions options;
        options.brush=modifiers&Qt::ShiftModifier ? meshmixer::recovered::SculptBrush::Smooth :
            static_cast<meshmixer::recovered::SculptBrush>(brush->currentIndex());
        options.seed_face=face;options.center={center.x(),center.y(),center.z()};
        options.drag={delta.x(),delta.y(),delta.z()};options.radius=radius->value();options.strength=strength->value();
        options.invert=modifiers&Qt::ControlModifier;options.hold_boundary=boundary->isChecked();
        options.selection=objects[index].selectedFaces;
        try {
            auto edited=meshmixer::recovered::sculpt_stamp(*objects[index].mesh,options);
            if(edited.moved_vertices) {
                objects[index].mesh=std::shared_ptr<Mesh>(std::move(edited.mesh));objects[index].selectedFaces=std::move(edited.selection);
                message->setText(QString("%1 vertices moved. Accept to keep all strokes; Cancel restores the source.").arg(edited.moved_vertices));
            } else message->setText("No vertices moved. Increase radius, weld seams or refine this region with Remesh.");
        }catch(const std::exception& error){message->setText(error.what());}
        viewport->update();
    };
    viewport->sculptFinished=[&]{
        if(strokeActive && objects[index].mesh!=before.first) strokes.push_back(before);
        strokeActive=false;undo->setEnabled(!strokes.empty());
    };
    connect(undo,&QPushButton::clicked,&dialog,[&]{
        if(strokes.empty()) return;
        objects[index].mesh=strokes.back().first;objects[index].selectedFaces=strokes.back().second;
        strokes.pop_back();undo->setEnabled(!strokes.empty());viewport->update();
    });
    connect(reset,&QPushButton::clicked,&dialog,[&]{
        objects[index].mesh=original;objects[index].selectedFaces=selection;strokes.clear();
        undo->setEnabled(false);viewport->update();
    });
    const bool accepted=runToolDialog(dialog)==QDialog::Accepted;
    viewport->sculptMode=viewport->sculptStroke=false;
    viewport->sculptSample={};viewport->sculptStarted={};viewport->sculptFinished={};
    auto edited=objects[index].mesh;auto editedSelection=objects[index].selectedFaces;
    objects[index].mesh=original;objects[index].selectedFaces=selection;
    if(accepted && edited!=original){checkpoint();objects[index].mesh=edited;objects[index].selectedFaces=std::move(editedSelection);}
    updateProperties();viewport->update();
}

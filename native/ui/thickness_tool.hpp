#pragma once
#include "window.hpp"
#include "thickness_report_json.hpp"
#include <atomic>
#include <future>
inline void Window::thicknessDialog(){
    using namespace meshmixer::recovered;
    const int index=viewport->selected;if(activeToolDialog || index<0 || viewport->selectedObjects.size()!=1)return;
    const auto original=objects[index];const bool originalMode=viewport->surfaceMode;const auto originalProperties=properties->text();
    QDialog dialog(this);dialog.setWindowTitle("Sampled wall thickness");dialog.setObjectName("thicknessDialog");
    auto layout=new QVBoxLayout(&dialog);auto form=new QFormLayout;layout->addLayout(form);
    auto threshold=new QDoubleSpinBox;threshold->setObjectName("thicknessThreshold");threshold->setDecimals(6);threshold->setRange(.000001,1e9);threshold->setValue(1);form->addRow("Thin threshold (world units)",threshold);
    auto spacing=new QDoubleSpinBox;spacing->setObjectName("thicknessSpacing");spacing->setDecimals(6);spacing->setRange(.000001,1e9);
    auto bounds=inspect_mesh(*original.mesh);double extent=0;for(int k=0;k<3;++k)extent=std::max(extent,bounds.maximum[k]-bounds.minimum[k]);
    spacing->setValue(std::max(.000001,extent*original.transform.mapVector(QVector3D(1,0,0)).length()/32));form->addRow("Sample spacing (world units)",spacing);
    auto run=new QPushButton("Analyze");run->setObjectName("thicknessRun");layout->addWidget(run);
    auto summary=new QLabel("Sampled inward normal chords: red is below threshold; blue is measured above it; yellow is unresolved. This does not certify a continuous minimum thickness.");summary->setObjectName("thicknessStatus");summary->setWordWrap(true);summary->setTextFormat(Qt::PlainText);layout->addWidget(summary);
    auto findings=new QListWidget;findings->setObjectName("thicknessFindings");layout->addWidget(findings);
    auto thin=new QPushButton("Select all sampled thin faces");thin->setObjectName("thicknessSelectThin");layout->addWidget(thin);
    auto unresolved=new QPushButton("Select unresolved faces");unresolved->setObjectName("thicknessSelectUnresolved");layout->addWidget(unresolved);
    auto save=new QPushButton("Save measurement report…");save->setObjectName("thicknessSave");layout->addWidget(save);
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);buttons->button(QDialogButtonBox::Ok)->setText("Keep selection");buttons->button(QDialogButtonBox::Cancel)->setText("Close");layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    std::future<ThicknessReport> task;std::optional<ThicknessReport> report;ThicknessOptions options;
    auto cancelled=std::make_shared<std::atomic<bool>>(false);QTimer poll;
    std::vector<FaceSelection> regions;bool selectionChosen=false;
    auto controls=[&](bool enabled){run->setEnabled(enabled);threshold->setEnabled(enabled);spacing->setEnabled(enabled);};
    auto previewCount=[&]{properties->setText(QString("%1\n\n%2 faces selected by thickness analysis.\n\nKeep selection to continue editing this region.").arg(original.name).arg(objects[index].selectedFaces.size()));};
    auto restore=[&]{objects[index].selectedFaces=original.selectedFaces;viewport->surfaceMode=originalMode;viewport->diagnosticColors.clear();viewport->diagnosticObject={};properties->setText(originalProperties);viewport->update();};
    auto invalidate=[&]{restore();report.reset();findings->clear();regions.clear();selectionChosen=false;thin->setEnabled(false);unresolved->setEnabled(false);save->setEnabled(false);buttons->button(QDialogButtonBox::Ok)->setEnabled(false);};
    auto select=[&](const FaceSelection& faces){
        objects[index].selectedFaces=faces;viewport->surfaceMode=true;selectionChosen=true;buttons->button(QDialogButtonBox::Ok)->setEnabled(true);previewCount();
        if(!faces.empty()){
            QVector3D lo(1e30,1e30,1e30),hi(-1e30,-1e30,-1e30);
            for(auto f:faces)for(auto v:original.mesh->triangle_pool().record(f).vertices){const auto& p=original.mesh->vertex_pool().record(v).position;
                auto world=original.transform.map(QVector3D(p[0],p[1],p[2]));for(int k=0;k<3;++k){lo[k]=std::min(lo[k],world[k]);hi[k]=std::max(hi[k],world[k]);}}
            viewport->frameCenter=(lo+hi)*.5f;viewport->frameExtent=std::max((hi-lo).length()*1.5f,.001f);viewport->zoom=1;viewport->pan={};
        }
        viewport->update();
    };
    invalidate();
    connect(threshold,qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&](double){invalidate();});
    connect(spacing,qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&](double){invalidate();});
    connect(thin,&QPushButton::clicked,&dialog,[&]{if(report)select(report->thin_faces);});
    connect(unresolved,&QPushButton::clicked,&dialog,[&]{if(report)select(report->unresolved_faces);});
    connect(findings,&QListWidget::currentRowChanged,&dialog,[&](int row){if(row>=0 && row<int(regions.size()))select(regions[row]);});
    connect(save,&QPushButton::clicked,&dialog,[&]{
        if(!report)return;const auto path=QFileDialog::getSaveFileName(&dialog,"Save thickness measurements",{},"JSON report (*.json)");if(path.isEmpty())return;
        QSaveFile file(path);const auto data=QJsonDocument(thicknessReportJson(original,options,*report)).toJson();
        if(!file.open(QIODevice::WriteOnly) || file.write(data)!=data.size() || !file.commit())summary->setText("Could not save the measurement report.");
    });
    connect(run,&QPushButton::clicked,&dialog,[&]{
        if(task.valid())return;invalidate();controls(false);summary->setText("Measuring inward chords…");cancelled->store(false);
        options.threshold=threshold->value();options.sample_spacing=spacing->value();
        for(int k=0;k<16;++k)options.transform[k]=original.transform.constData()[k];
        options.cancelled=[cancelled]{return cancelled->load();};
        try{task=std::async(std::launch::async,[original,options]{return measure_wall_thickness(*original.mesh,options);});poll.start(20);}
        catch(const std::exception& error){controls(true);summary->setText(error.what());}
    });
    connect(&poll,&QTimer::timeout,&dialog,[&]{
        if(!task.valid() || task.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
        poll.stop();try{
            report=task.get();objects[index].selectedFaces.clear();viewport->surfaceMode=true;viewport->diagnosticObject=original.id;previewCount();
            for(const auto& face:report->faces)viewport->diagnosticColors[face.face]=report->thin_faces.count(face.face)?QColor("#e66b4c"):report->unresolved_faces.count(face.face)?QColor("#efd35c"):QColor("#71abc9");
            QString minimum=std::isfinite(report->minimum)?QString::number(report->minimum,'g',7):"unresolved";
            summary->setText(QString("%1 rays; minimum measured chord %2 world units. %3 sampled thin faces; %4 unresolved faces. Red: thin, blue: measured above threshold, yellow: unresolved. Sampled analysis only.").arg(report->samples).arg(minimum).arg(report->thin_faces.size()).arg(report->unresolved_faces.size()));
            if(!report->thin_faces.empty()){
                FaceSelection omitted;for(const auto& face:report->faces)if(!report->thin_faces.count(face.face))omitted.insert(face.face);
                regions=face_components(*original.mesh,omitted);
                const auto total=regions.size();if(regions.size()>200)regions.resize(200);
                for(unsigned i=0;i<regions.size();++i)findings->addItem(QString("Thin region %1 · %2 faces").arg(i+1).arg(regions[i].size()));
                if(total>200)summary->setText(summary->text()+QString(" Showing 200 of %1 regions; Select All and JSON include every face.").arg(total));
            }
            thin->setEnabled(true);unresolved->setEnabled(true);save->setEnabled(true);
        }catch(const std::exception& error){invalidate();summary->setText(error.what());}
        controls(true);viewport->update();
    });
    const bool accepted=runToolDialog(dialog)==QDialog::Accepted;cancelled->store(true);poll.stop();
    if(task.valid()){try{task.get();}catch(const std::exception&){}}
    const auto selection=objects[index].selectedFaces;restore();
    if(accepted && selectionChosen && (selection!=original.selectedFaces || !originalMode)){checkpoint();objects[index].selectedFaces=selection;surfaceAction->setChecked(true);viewport->surfaceMode=true;}
    updateProperties();viewport->update();
}

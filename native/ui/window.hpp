#pragma once
#include "viewport.hpp"
#include "scene_io.hpp"
#include "inspector_panel.hpp"
#include "boolean.hpp"
#include "mesh_coordinates.hpp"
#include <sstream>
class Window:public QMainWindow {
public:
    std::vector<Object> objects;
    std::vector<SceneState> history, future;
    QString projectPath;
    bool dirty = false;
    QAction* flipZYAction;
    bool rememberIOPreference=false;
    void enableUserPreferences(){QSettings settings(QSettings::IniFormat,QSettings::UserScope,"MeshLux","MeshLux");settings.setFallbacksEnabled(false);QSignalBlocker block(flipZYAction);flipZYAction->setChecked(settings.value("meshIO/flipZY",false).toBool());rememberIOPreference=true;}
    QAction *redoAction, *transformAction, *saveProjectAction;
    QAction *combineAction, *remeshAction, *solidAction;
    QAction *unionAction,*intersectionAction,*differenceAction;
    QAction *duplicateAction, *separateAction, *separateShellsAction;
    QAction *surfaceAction, *smoothAction, *eraseFacesAction, *weldAction;
    QAction *sculptAction;
    void sculptDialog();
    QAction *hollowAction;
    void hollowDialog();
    QAction *selfIntersectionsAction;
    void selfIntersectionsDialog();
    QAction *thicknessAction;
    void thicknessDialog();
    QAction *planeCutAction;
    QAction *alignAction;
    void alignDialog(const AlignSession* resumed=nullptr);
    QAction *extrudeAction;
    void extrudeDialog(const ExtrudeSession* resumed=nullptr);
    void planeCutDialog(const PlaneCutSession* resumed=nullptr);
    QAction *allFacesAction, *clearFacesAction, *growFacesAction, *shrinkFacesAction, *invertFacesAction;
    SceneState strokeBefore;
    InspectorPanel* inspector=nullptr;
    QAction* inspectAction;
    QDialog* activeToolDialog=nullptr;
    Viewport* viewport;QListWidget* list;QLabel* properties;QLabel* counts;QLabel* importNotice=nullptr;QAction *exportAction,*deleteAction,*undoAction,*sphereAction,*wireAction,*gridAction,*frameAction;
    Window(){
        setWindowTitle("MeshLux — Native alpha");resize(1280,820);setMinimumSize(900,600);setAcceptDrops(true);
        menuBar()->setNativeMenuBar(false);menuBar()->setFixedHeight(30);
        auto file=menuBar()->addMenu("&File");auto open=file->addAction("&Open / Import…",this,[this]{
            auto path=QFileDialog::getOpenFileName(this,"Open project or import mesh",{},"MeshLux project or mesh (*.meshlux *.obj *.stl)");
            if(!path.isEmpty()) {
                load(path);
            }
        },QKeySequence::Open);
        saveProjectAction = file->addAction("Save project", this, [this]{saveProjectDialog(false);}, QKeySequence::Save);
        file->addAction("Save project as…", this, [this]{saveProjectDialog(true);}, QKeySequence::SaveAs);
        exportAction=file->addAction("&Export…",this,[this]{exportDialog();},QKeySequence("Ctrl+E"));
        flipZYAction=file->addAction("Flip Z Y on mesh import/export");flipZYAction->setObjectName("flipZYAction");flipZYAction->setCheckable(true);
        flipZYAction->setToolTip("Rotate mesh file coordinates on import and reverse that rotation on export. Existing objects stay in place.");
        connect(flipZYAction,&QAction::toggled,this,[this](bool enabled){if(rememberIOPreference){QSettings settings(QSettings::IniFormat,QSettings::UserScope,"MeshLux","MeshLux");settings.setFallbacksEnabled(false);settings.setValue("meshIO/flipZY",enabled);}if(!objects.empty())markDirty();});
        file->addSeparator();file->addAction("Quit",this,&QWidget::close,QKeySequence::Quit);
        auto edit=menuBar()->addMenu("&Edit");
        undoAction=edit->addAction("Undo",this,[this]{
            if(activeToolDialog || history.empty()) return;
            auto previous=history.back(); history.pop_back();
            auto next=state();next.resumePlaneCut=previous.resumePlaneCut;next.resumeAlign=previous.resumeAlign;next.resumeExtrude=previous.resumeExtrude;future.push_back(std::move(next));
            applyState(previous); markDirty();
            if(previous.resumePlaneCut)planeCutDialog(&*previous.resumePlaneCut);
            else if(previous.resumeAlign)alignDialog(&*previous.resumeAlign);
            else if(previous.resumeExtrude)extrudeDialog(&*previous.resumeExtrude);
        },QKeySequence::Undo);
        redoAction=edit->addAction("Redo",this,[this]{
            if(future.empty()) return;
            if(activeToolDialog){
                if(activeToolDialog->property("resumedPlaneCut").toBool()){
                    activeToolDialog->setProperty("redoCutRequested",true);activeToolDialog->reject();
                }else if(activeToolDialog->property("resumedAlign").toBool()){
                    activeToolDialog->setProperty("redoAlignRequested",true);activeToolDialog->reject();
                }else if(activeToolDialog->property("resumedExtrude").toBool()){
                    activeToolDialog->setProperty("redoExtrudeRequested",true);activeToolDialog->reject();
                }
                return;
            }
            auto next=future.back(); future.pop_back();
            auto previous=state();previous.resumePlaneCut=next.resumePlaneCut;previous.resumeAlign=next.resumeAlign;previous.resumeExtrude=next.resumeExtrude;history.push_back(std::move(previous));
            applyState(next); markDirty();
        },QKeySequence::Redo);
        redoAction->setShortcuts({QKeySequence("Ctrl+Shift+Z"),QKeySequence("Ctrl+Y")});
        transformAction=edit->addAction("Transform…",this,[this]{transformDialog();},QKeySequence("T"));
        sculptAction=edit->addAction("Sculpt…",this,[this]{sculptDialog();},QKeySequence("B"));
        combineAction=edit->addAction("Combine",this,[this]{combineObjects();});
        solidAction=edit->addAction("Make Solid…",this,[this]{solidDialog();});
        hollowAction=edit->addAction("Hollow…",this,[this]{hollowDialog();});
        planeCutAction=edit->addAction("Plane Cut…",this,[this]{planeCutDialog();});
        alignAction=edit->addAction("Align…",this,[this]{alignDialog();});
        unionAction=edit->addAction("Boolean Union…",this,[this]{booleanDialog(meshmixer::recovered::BooleanOperation::Union);});
        intersectionAction=edit->addAction("Boolean Intersection…",this,[this]{booleanDialog(meshmixer::recovered::BooleanOperation::Intersection);});
        differenceAction=edit->addAction("Boolean Difference…",this,[this]{booleanDialog(meshmixer::recovered::BooleanOperation::Difference);});
        duplicateAction=edit->addAction("Duplicate",this,[this]{duplicateObject();});
        separateShellsAction=edit->addAction("Separate shells",this,[this]{separateShells();});
        deleteAction=edit->addAction("Delete objects",this,[this]{deleteObjects();},QKeySequence::Delete);
        weldAction=edit->addAction("Weld exact vertices",this,[this]{
            int index=viewport->selected;
            if(index<0) return;
            try {
                auto welded=meshmixer::recovered::weld_exact(*objects[index].mesh);
                auto before=objects[index].mesh->vertex_pool().state().live_count;
                auto after=welded->vertex_pool().state().live_count;
                if(before==after) {statusBar()->showMessage("No coincident vertices found",5000);return;}
                checkpoint();objects[index].mesh=std::shared_ptr<Mesh>(std::move(welded));
                objects[index].selectedFaces.clear();updateProperties();viewport->update();
                statusBar()->showMessage(QString("Welded %1 vertices to %2").arg(before).arg(after),5000);
            } catch(const std::exception& error) {QMessageBox::warning(this,"Weld failed",error.what());}
        });
        auto selection=menuBar()->addMenu("&Select");
        surfaceAction=selection->addAction("Paint faces");surfaceAction->setCheckable(true);surfaceAction->setShortcut(QKeySequence("S"));
        connect(surfaceAction,&QAction::toggled,this,[this](bool enabled){viewport->surfaceMode=enabled;viewport->update();updateProperties();});
        allFacesAction=selection->addAction("Select all faces",this,[this]{
            meshmixer::recovered::FaceSelection faces;
            if(viewport->selected<0) return;
            const auto& mesh=*objects[viewport->selected].mesh;
            for(unsigned id=0;id<mesh.triangle_pool().extent();++id)
                if(scene_io::live(mesh.triangle_pool().record(id).reference_count)) faces.insert(id);
            setFaceSelection(faces);
        },QKeySequence::SelectAll);
        clearFacesAction=selection->addAction("Clear faces",this,[this]{setFaceSelection({});},QKeySequence("Esc"));
        growFacesAction=selection->addAction("Grow selection",this,[this]{
            if(viewport->selected>=0) {const auto& object=objects[viewport->selected];setFaceSelection(meshmixer::recovered::grow_selection(*object.mesh,object.selectedFaces));}
        },QKeySequence("+"));
        shrinkFacesAction=selection->addAction("Shrink selection",this,[this]{
            if(viewport->selected>=0) {const auto& object=objects[viewport->selected];setFaceSelection(meshmixer::recovered::shrink_selection(*object.mesh,object.selectedFaces));}
        },QKeySequence("-"));
        invertFacesAction=selection->addAction("Invert selection",this,[this]{
            if(viewport->selected<0) return;
            const auto& object=objects[viewport->selected];meshmixer::recovered::FaceSelection faces;
            for(unsigned id=0;id<object.mesh->triangle_pool().extent();++id)
                if(scene_io::live(object.mesh->triangle_pool().record(id).reference_count) && !object.selectedFaces.count(id)) faces.insert(id);
            setFaceSelection(faces);
        });
        selection->addSeparator();
        separateAction=selection->addAction("Separate",this,[this]{separateFaces();},QKeySequence("Y"));
        remeshAction=selection->addAction("Remesh…",this,[this]{remeshDialog();});
        smoothAction=selection->addAction("Smooth region…",this,[this]{smoothDialog();});
        extrudeAction=selection->addAction("Extrude region…",this,[this]{extrudeDialog();},QKeySequence("D"));edit->addAction(extrudeAction);
        eraseFacesAction=selection->addAction("Erase selected faces",this,[this]{
            int index=viewport->selected;if(index<0 || objects[index].selectedFaces.empty()) return;
            auto edited=meshmixer::recovered::copy_mesh(*objects[index].mesh,objects[index].selectedFaces);
            checkpoint();objects[index].mesh=std::shared_ptr<Mesh>(std::move(edited));
            objects[index].selectedFaces.clear();updateProperties();viewport->update();
        });
        auto analysis=menuBar()->addMenu("&Analysis");
        selfIntersectionsAction=analysis->addAction("Surface intersections…",this,[this]{selfIntersectionsDialog();});
        thicknessAction=analysis->addAction("Wall thickness…",this,[this]{thicknessDialog();});
        inspectAction=analysis->addAction("Inspector",this,[this]{inspector->show();refreshInspection();});
        auto view=menuBar()->addMenu("&View");frameAction=view->addAction("Frame all",this,[this]{viewport->home();},QKeySequence("F"));
        wireAction=view->addAction("Wireframe");wireAction->setCheckable(true);connect(wireAction,&QAction::toggled,this,[this](bool on){viewport->wire=on;viewport->update();});
        gridAction=view->addAction("Grid");gridAction->setCheckable(true);gridAction->setChecked(true);connect(gridAction,&QAction::toggled,this,[this](bool on){viewport->grid=on;viewport->update();});
        auto help=menuBar()->addMenu("&Help");help->addAction("About this build",this,[this]{QMessageBox::about(this,"MeshLux","MeshLux native alpha\n\nNative geometry editing, closed-mesh Booleans and initial Make Solid.\n\nIncomplete Meshmixer reconstruction: additional sculpt variants, legacy .mix compatibility and many tools remain unfinished.\n\nThird-party geometry: Manifold 3.0.1 (Apache-2.0). Desktop UI: system Qt 5.");});
        auto central=new QWidget;auto row=new QHBoxLayout(central);row->setContentsMargins(0,0,0,0);row->setSpacing(0);setCentralWidget(central);
        auto rail=new QWidget;rail->setObjectName("rail");rail->setFixedWidth(92);auto railLayout=new QVBoxLayout(rail);railLayout->setContentsMargins(8,16,8,12);railLayout->setSpacing(6);
        auto logo=new QLabel("mm");logo->setAlignment(Qt::AlignCenter);logo->setStyleSheet("font-size:28px; font-weight:700; color:#ebae69; padding:4px 0 18px;");railLayout->addWidget(logo);
        auto railButton=[&](QString icon,QString text,bool enabled){auto button=new QPushButton(icon+"\n"+text);button->setMinimumHeight(62);button->setEnabled(enabled);if(!enabled)button->setToolTip(text+" is not implemented in this build");railLayout->addWidget(button);return button;};
        auto import=railButton("↥","Import",true);connect(import,&QPushButton::clicked,open,&QAction::trigger);
        auto sphere=railButton("◉","Meshmix",true);sphere->setToolTip("Insert a sphere");connect(sphere,&QPushButton::clicked,this,[this]{insertSphere();});
        for(const auto& tool:std::vector<std::pair<QString,QString>>{{"◌","Select"},{"✎","Sculpt"},{"▧","Stamp"},{"◇","Edit"},{"△","Analysis"},{"▨","Shaders"}}) {
            auto button=railButton(tool.first,tool.second,tool.second=="Edit" || tool.second=="Select" || tool.second=="Analysis" || tool.second=="Sculpt");
            if(tool.second=="Sculpt") connect(button,&QPushButton::clicked,sculptAction,&QAction::trigger);
            if(tool.second=="Analysis") {
                button->setToolTip("Inspect geometry and fill planar openings");
                connect(button,&QPushButton::clicked,inspectAction,&QAction::trigger);
            }
            if(tool.second=="Select") {
                button->setCheckable(true);button->setToolTip("Paint faces (S)");
                connect(button,&QPushButton::clicked,surfaceAction,&QAction::setChecked);
                connect(surfaceAction,&QAction::toggled,button,&QPushButton::setChecked);
            }
            if(tool.second=="Edit") {
                button->setToolTip("Edit the selected object");
                connect(button,&QPushButton::clicked,this,[button,edit]{edit->popup(button->mapToGlobal(QPoint(button->width(),0)));});
            }
        }
        railLayout->addStretch();auto exportButton=railButton("↧","Export",true);connect(exportButton,&QPushButton::clicked,exportAction,&QAction::trigger);row->addWidget(rail);
        auto workspace=new QWidget;auto center=new QVBoxLayout(workspace);center->setContentsMargins(0,0,0,0);center->setSpacing(0);auto toolbar=new QToolBar;toolbar->setMovable(false);toolbar->setToolButtonStyle(Qt::ToolButtonTextOnly);toolbar->addAction(open);sphereAction=toolbar->addAction("Insert sphere",this,[this]{insertSphere();});toolbar->addSeparator();toolbar->addAction(surfaceAction);toolbar->addAction(smoothAction);toolbar->addAction(transformAction);toolbar->addAction(frameAction);toolbar->addAction(wireAction);toolbar->addAction(gridAction);center->addWidget(toolbar);
        viewport=new Viewport;viewport->objects=&objects;viewport->picked=[this](int i,bool extend){pickObject(i,extend);};
        viewport->cancelPreview=[this]{if(activeToolDialog)activeToolDialog->reject();};viewport->strokeStarted=[this]{strokeBefore=state();};
        viewport->facePicked=[this](int index,unsigned face,bool subtract,bool connected){
            if(index<0 || index>=int(objects.size())) return;
            select(index);
            auto& object=objects[index];
            auto faces=connected ? meshmixer::recovered::connected_selection(*object.mesh,face) : meshmixer::recovered::FaceSelection{face};
            for(auto id:faces) {if(subtract) object.selectedFaces.erase(id);else object.selectedFaces.insert(id);}
            updateProperties();viewport->update();
        };
        viewport->strokeFinished=[this]{
            bool changed=strokeBefore.selected!=viewport->selected;
            for(std::size_t i=0;i<objects.size() && i<strokeBefore.objects.size();++i)
                changed=changed || objects[i].selectedFaces!=strokeBefore.objects[i].selectedFaces;
            if(changed) {history.push_back(strokeBefore);future.clear();if(history.size()>32)history.erase(history.begin());markDirty();}
        };
        center->addWidget(viewport,1);row->addWidget(workspace,1);
        auto side=new QWidget;side->setObjectName("sidebar");side->setFixedWidth(248);auto sideLayout=new QVBoxLayout(side);sideLayout->setContentsMargins(16,20,16,16);sideLayout->setSpacing(12);auto title=new QLabel("OBJECT BROWSER");title->setStyleSheet("font-weight:600; letter-spacing:1px;");sideLayout->addWidget(title);
        list=new QListWidget;list->setObjectName("objectList");list->setEditTriggers(QAbstractItemView::DoubleClicked|QAbstractItemView::EditKeyPressed);sideLayout->addWidget(list,1);
        list->setSelectionMode(QAbstractItemView::ExtendedSelection);
        connect(list,&QListWidget::itemSelectionChanged,this,[this]{browserSelectionChanged();});
        connect(list,&QListWidget::currentRowChanged,this,[this](int){browserSelectionChanged();});
        connect(list,&QListWidget::itemChanged,this,[this](QListWidgetItem* item){int i=list->row(item);if(i<0 || i>=int(objects.size()))return;checkpoint();objects[i].name=item->text();objects[i].visible=item->checkState()==Qt::Checked;updateProperties();viewport->update();});
        auto remove=new QPushButton("Delete object");connect(remove,&QPushButton::clicked,deleteAction,&QAction::trigger);sideLayout->addWidget(remove);sideLayout->addSpacing(14);auto label=new QLabel("OBJECT DETAILS");label->setStyleSheet("font-weight:600; letter-spacing:1px;");sideLayout->addWidget(label);properties=new QLabel;properties->setTextFormat(Qt::PlainText);properties->setWordWrap(true);properties->setMinimumHeight(144);properties->setAlignment(Qt::AlignTop);sideLayout->addWidget(properties);auto note=new QLabel;importNotice=note;note->setTextFormat(Qt::PlainText);note->setStyleSheet("color:#8a949c; font-size:11px;");note->setWordWrap(true);sideLayout->addWidget(note);row->addWidget(side);
        counts=new QLabel;statusBar()->addWidget(counts,1);statusBar()->addPermanentWidget(new QLabel("LINUX / NATIVE"));
        inspector=new InspectorPanel(this);addDockWidget(Qt::RightDockWidgetArea,inspector);inspector->hide();
        inspector->refreshRequested=[this]{refreshInspection();};
        inspector->weldRequested=[this]{weldAction->trigger();refreshInspection();};
        inspector->findingSelected=[this](std::size_t index){focusFinding(index);};
        inspector->fillRequested=[this]{fillOpeningDialog();};
        setStyleSheet("QMainWindow,QWidget{font-family:'DejaVu Sans';font-size:12px;color:#d8dde1;background:#343a40;} QMenuBar,QMenu,QToolBar,QStatusBar{background:#2b3036;} QMenuBar::item{padding:4px 12px;} QMenu::item{padding:7px 12px;} QMenu::item:selected{background:#52616d;} QToolBar{border:0;border-bottom:1px solid #22282e;padding:6px;spacing:6px;} QToolButton{padding:7px 10px;border-radius:3px;} QToolButton:hover,QToolButton:checked{background:#58636d;} QWidget#rail{background:#282d33;border-right:1px solid #20252a;} QWidget#rail QPushButton{border:0;border-radius:4px;background:transparent;font-size:13px;padding:4px;} QWidget#rail QPushButton:hover{background:#454e57;} QPushButton:disabled{color:#717a82;} QWidget#sidebar{background:#343a40;border-left:1px solid #262b31;} QListWidget{background:#2d3339;border:1px solid #454d55;border-radius:3px;outline:none;} QListWidget::item{padding:10px 5px;} QListWidget::item:selected{background:#526472;color:white;} QPushButton{background:#454f59;border:1px solid #59646e;border-radius:3px;padding:8px;} QPushButton:hover{background:#53616d;} QStatusBar{font-size:11px;} QToolTip{background:#24292e;color:white;border:1px solid #697681;padding:6px;}");refresh(-1);
    }
    SceneState state() const {
        SceneState result;
        result.flipZY=flipZYAction->isChecked();
        result.objects = objects; result.selected = viewport->selected; result.selectedObjects=viewport->selectedObjects;
        result.surfaceMode=viewport->surfaceMode;
        result.yaw = viewport->yaw; result.pitch = viewport->pitch; result.zoom = viewport->zoom;
        result.frameCenter=viewport->frameCenter; result.frameExtent=viewport->frameExtent;
        result.pan = viewport->pan; result.wire = viewport->wire; result.grid = viewport->grid;
        return result;
    }
    void applyState(const SceneState& scene,bool restoreIO=false) {
        if(restoreIO){QSignalBlocker block(flipZYAction);flipZYAction->setChecked(scene.flipZY);}
        objects = scene.objects;
        surfaceAction->setChecked(scene.surfaceMode);
        viewport->yaw = scene.yaw; viewport->pitch = scene.pitch; viewport->zoom = scene.zoom;
        viewport->pan = scene.pan;
        viewport->frameCenter=scene.frameCenter; viewport->frameExtent=scene.frameExtent;
        wireAction->setChecked(scene.wire); gridAction->setChecked(scene.grid);
        refresh(scene.selected);
        selectObjects(scene.selectedObjects.empty() && scene.selected>=0 ? std::set<int>{scene.selected} : scene.selectedObjects,scene.selected);
    }
    void markDirty() {
        dirty = true;
        setWindowTitle("MeshLux — " + (projectPath.isEmpty() ? "Untitled" : QFileInfo(projectPath).fileName()) + " *");
        undoAction->setEnabled(!history.empty()); redoAction->setEnabled(!future.empty());
    }
    void checkpoint() {
        history.push_back(state()); future.clear();
        if(history.size()>32) history.erase(history.begin());
        markDirty();
    }
    void selectObjects(const std::set<int>& selection,int primary) {
      QSignalBlocker block(list);
      std::set<int> valid;
      for (auto index : selection)
        if (index >= 0 && index < int(objects.size()))
          valid.insert(index);
      if (!valid.count(primary))
        primary = valid.empty() ? -1 : *valid.begin();
      list->clearSelection();
      list->setCurrentRow(primary, QItemSelectionModel::NoUpdate);
      for (auto index : valid)
        list->item(index)->setSelected(true);
      viewport->selectedObjects = std::move(valid);
      viewport->selected = primary;
      updateProperties();
      viewport->update();
    }
    void select(int index) {
      selectObjects(index >= 0 ? std::set<int>{index} : std::set<int>{}, index);
    }
    void pickObject(int index, bool extend) {
      if (!extend) {
        select(index);
        return;
      }
      auto selection = viewport->selectedObjects;
      if (index >= 0) {
        if (selection.count(index))
          selection.erase(index);
        else
          selection.insert(index);
      }
      selectObjects(selection,
                    selection.count(index) ? index : viewport->selected);
    }
    void browserSelectionChanged() {
      std::set<int> selection;
      for (auto item : list->selectedItems())
        selection.insert(list->row(item));
      int primary = list->currentRow();
      if (!selection.count(primary))
        primary = selection.empty() ? -1 : *selection.begin();
      viewport->selectedObjects = std::move(selection);
      viewport->selected = primary;
      updateProperties();
      viewport->update();
    }
    void refresh(int selected){QSignalBlocker block(list);list->clear();for(auto& object:objects){auto item=new QListWidgetItem(object.name,list);item->setFlags(item->flags()|Qt::ItemIsUserCheckable|Qt::ItemIsEditable);item->setCheckState(object.visible?Qt::Checked:Qt::Unchecked);}select(selected);}
    void updateProperties(){int i=viewport->selected;bool selected=i>=0 && i<int(objects.size());bool valid=selected && viewport->selectedObjects.size()==1;exportAction->setEnabled(selected);deleteAction->setEnabled(selected);undoAction->setEnabled(!history.empty());redoAction->setEnabled(!future.empty());transformAction->setEnabled(valid);weldAction->setEnabled(valid);solidAction->setEnabled(valid);
        sculptAction->setEnabled(valid);
        hollowAction->setEnabled(valid);
        thicknessAction->setEnabled(valid);
        selfIntersectionsAction->setEnabled(valid);
        planeCutAction->setEnabled(valid);
        alignAction->setEnabled(valid);
        if(importNotice)importNotice->setText(valid?objects[i].importNotices.join("\n"):QString());
        inspectAction->setEnabled(valid);if(inspector)inspector->invalidate(valid?&objects[i]:nullptr);
        combineAction->setEnabled(viewport->selectedObjects.size()>1);
        for(auto action:{unionAction,intersectionAction,differenceAction})action->setEnabled(viewport->selectedObjects.size()==2);
        duplicateAction->setEnabled(selected);separateShellsAction->setEnabled(valid);
        bool hasFaces=valid && !objects[i].selectedFaces.empty();remeshAction->setEnabled(hasFaces);smoothAction->setEnabled(hasFaces);eraseFacesAction->setEnabled(hasFaces);
        extrudeAction->setEnabled(hasFaces);
        separateAction->setEnabled(hasFaces && objects[i].selectedFaces.size()<objects[i].mesh->triangle_pool().state().live_count);
        bool deleteFaces=hasFaces && viewport->surfaceMode;
        eraseFacesAction->setShortcut(deleteFaces ? QKeySequence(QKeySequence::Delete) : QKeySequence());
        deleteAction->setShortcut(deleteFaces ? QKeySequence() : QKeySequence(QKeySequence::Delete));
        for(auto action:{allFacesAction,clearFacesAction,growFacesAction,shrinkFacesAction,invertFacesAction})action->setEnabled(valid);
        unsigned vertices=0,triangles=0;for(auto& object:objects){vertices+=object.mesh->vertex_pool().state().live_count;triangles+=object.mesh->triangle_pool().state().live_count;}counts->setText(QString("  %1 objects   |   %2 vertices   |   %3 triangles").arg(objects.size()).arg(vertices).arg(triangles));if(!valid){properties->setText(selected?QString("%1 selected objects").arg(viewport->selectedObjects.size()):"Select an object to inspect it.\n\nClick the model or choose an entry above.");return;}auto& m=*objects[i].mesh;properties->setText(QString("%1\n\n%2 vertices\n%3 triangles\n%4 boundary edges\n%5 nonmanifold edges").arg(objects[i].name).arg(m.vertex_pool().state().live_count).arg(m.triangle_pool().state().live_count).arg(m.boundary_edge_ids().size()).arg(m.nonmanifold_edges().size())+QString("\n%1 selected faces").arg(objects[i].selectedFaces.size()));}
    bool load(const QString& path,bool report=true) {
        if(activeToolDialog)return false;
        if(path.endsWith(".meshlux",Qt::CaseInsensitive)) {
            if(report && !maybeSave())return false;
            return openProject(path,report);
        }
        try {
            auto imported=meshmixer::recovered::read_mesh_file(path.toStdString());
            if(imported.empty())throw std::runtime_error("File contains no mesh objects");
            std::vector<Object> added;
            for(std::size_t i=0;i<imported.size();++i) {
                auto& asset=imported[i];
                QString name=asset.name.empty()?QFileInfo(path).completeBaseName():QString::fromStdString(asset.name);
                if(asset.name.empty() && imported.size()>1)name+=QString(" · %1").arg(i+1);
                Object object{name,std::shared_ptr<Mesh>(std::move(asset.mesh))};
                if(flipZYAction->isChecked()){
                    object.transform=mesh_coordinates::importRotation();object.mesh=scene_io::transformedMesh(object);object.transform.setToIdentity();
                }
                for(const auto& notice:asset.notices)object.importNotices.append(QString::fromStdString(notice));
                added.push_back(std::move(object));
            }
            auto next=objects;int first=next.size();next.insert(next.end(),added.begin(),added.end());
            checkpoint();objects=std::move(next);refresh(first);viewport->home();
            statusBar()->showMessage("Imported "+QFileInfo(path).fileName(),5000);
            return true;
        } catch(const std::exception& error) {
            if(report)QMessageBox::warning(this,"Import failed",error.what());
            return false;
        }
    }
    bool save(const QString& path,bool asciiStl=false) {
        int selected=viewport->selected;
        if(selected<0 || viewport->selectedObjects.empty()) return false;
        try {
          std::vector<std::shared_ptr<Mesh>> transformed;
          std::vector<meshmixer::recovered::NamedMeshView> named;
          std::vector<const Mesh *> meshes;
          for (auto index : viewport->selectedObjects) {
            auto object=objects[index];if(flipZYAction->isChecked())object.transform=mesh_coordinates::exportRotation()*object.transform;
            transformed.push_back(scene_io::transformedMesh(object));
            meshes.push_back(transformed.back().get());
            named.push_back(
                {objects[index].name.toStdString(), transformed.back().get()});
          }
          std::ostringstream buffer(std::ios::binary);
          if (QFileInfo(path).suffix().compare("obj", Qt::CaseInsensitive) == 0)
            meshmixer::recovered::write_obj(buffer, named);
          else {
            std::unique_ptr<Mesh> combined;
            const Mesh *exported = meshes.front();
            if (meshes.size() > 1) {
              combined = meshmixer::recovered::combine_meshes(meshes);
              exported = combined.get();
            }
            if (asciiStl)
              meshmixer::recovered::write_ascii_stl(
                  buffer, {{objects[selected].name.toStdString(), exported}});
            else
              meshmixer::recovered::write_binary_stl(buffer, {exported});
          }
          const auto bytes = buffer.str();
          QSaveFile output(path);
          return output.open(QIODevice::WriteOnly) &&
                 output.write(bytes.data(), qint64(bytes.size())) ==
                     qint64(bytes.size()) &&
                 output.commit();
        } catch (const std::exception &error) {
          statusBar()->showMessage(error.what());
          return false;
        }
    }

    void exportDialog() {
        if(viewport->selected<0)return;
        QFileDialog dialog(this,"Export selected objects",objects[viewport->selected].name+".stl");
        dialog.setAcceptMode(QFileDialog::AcceptSave);
        dialog.setNameFilters({"Binary STL (*.stl)","ASCII STL (*.stl)","Wavefront OBJ (*.obj)"});
        dialog.setDefaultSuffix("stl");
        connect(&dialog,&QFileDialog::filterSelected,&dialog,[&](const QString& filter){dialog.setDefaultSuffix(filter.startsWith("Wavefront")?"obj":"stl");});
        if(dialog.exec()!=QDialog::Accepted || dialog.selectedFiles().empty())return;
        auto path=dialog.selectedFiles().first();
        auto extension=QFileInfo(path).suffix().toLower();
        if(extension!="obj" && extension!="stl") {QMessageBox::warning(this,"Export failed","Choose an OBJ or STL filename.");return;}
        if(!save(path,dialog.selectedNameFilter().startsWith("ASCII")))QMessageBox::warning(this,"Export failed","Could not write the selected mesh.");
        else statusBar()->showMessage("Exported "+QFileInfo(path).fileName(),5000);
    }
    void deleteObjects() {
      if (activeToolDialog || viewport->selectedObjects.empty())
        return;
      auto selection = viewport->selectedObjects;
      auto next = objects;
      for (auto index = selection.rbegin(); index != selection.rend(); ++index)
        next.erase(next.begin() + *index);
      int nextSelected =
          next.empty() ? -1
                       : std::min(*selection.begin(), int(next.size()) - 1);
      checkpoint();
      objects = std::move(next);
      refresh(nextSelected);
    }
    void duplicateObject() {
      if (activeToolDialog || viewport->selectedObjects.empty())
        return;
      std::vector<Object> next;
      std::set<int> copies;
      int primary = -1;
      for (int index = 0; index < int(objects.size()); ++index) {
        next.push_back(objects[index]);
        if (viewport->selectedObjects.count(index)) {
          auto copy = objects[index];
          copy.id = QUuid::createUuid();
          copy.name += " (copy)";
          int copied = int(next.size());
          copies.insert(copied);
          if (index == viewport->selected)
            primary = copied;
          next.push_back(std::move(copy));
        }
      }
      checkpoint();
      objects = std::move(next);
      refresh(primary);
      selectObjects(copies, primary);
    }
    void combineObjects() {
      if (activeToolDialog || viewport->selectedObjects.size() < 2)
        return;
      try {
        const auto selection = viewport->selectedObjects;
        std::vector<std::shared_ptr<Mesh>> transformed;
        std::vector<const Mesh *> meshes;
        auto combined = objects[*selection.begin()];
        combined.transform.setToIdentity();
        combined.selectedFaces.clear();
        combined.visible = false;
        combined.importNotices.clear();
        for (auto index : selection) {
          const auto &object = objects[index];
          transformed.push_back(scene_io::transformedMesh(object));
          meshes.push_back(transformed.back().get());
          combined.visible = combined.visible || object.visible;
          for (const auto &notice : object.importNotices)
            if (!combined.importNotices.contains(notice))
              combined.importNotices.append(notice);
        }
        combined.mesh = meshmixer::recovered::combine_meshes(meshes);
        auto next = objects;
        for (auto index = selection.rbegin(); index != selection.rend();
             ++index)
          next.erase(next.begin() + *index);
        int destination = *selection.begin();
        next.insert(next.begin() + destination, std::move(combined));
        checkpoint();
        objects = std::move(next);
        refresh(destination);
      } catch (const std::exception &error) {
        QMessageBox::warning(this, "Combine failed", error.what());
      }
    }
    void applyPartition(
        const std::vector<meshmixer::recovered::FaceSelection> &parts) {
      int index = viewport->selected;
      if (activeToolDialog || index < 0 || parts.size() < 2)
        return;
      try {
        const auto original = objects[index];
        auto meshes =
            meshmixer::recovered::partition_faces(*original.mesh, parts);
        auto next = objects;
        next[index].mesh = std::shared_ptr<Mesh>(std::move(meshes[0]));
        next[index].selectedFaces.clear();
        std::vector<Object> added;
        for (std::size_t part = 1; part < meshes.size(); ++part) {
          auto object = original;
          object.id = QUuid::createUuid();
          object.name += QString(" (part %1)").arg(part + 1);
          object.mesh = std::shared_ptr<Mesh>(std::move(meshes[part]));
          object.selectedFaces.clear();
          added.push_back(std::move(object));
        }
        next.insert(next.begin() + index + 1, added.begin(), added.end());
        checkpoint();
        objects = std::move(next);
        refresh(index + 1);
      } catch (const std::exception &error) {
        QMessageBox::warning(this, "Separate failed", error.what());
      }
    }
    void separateFaces() {
      int index = viewport->selected;
      if (activeToolDialog || index < 0)
        return;
      const auto &object = objects[index];
      if (object.selectedFaces.empty() ||
          object.selectedFaces.size() ==
              object.mesh->triangle_pool().state().live_count)
        return;
      meshmixer::recovered::FaceSelection remaining;
      for (unsigned id = 0; id < object.mesh->triangle_pool().extent(); ++id)
        if (scene_io::live(
                object.mesh->triangle_pool().record(id).reference_count) &&
            !object.selectedFaces.count(id))
          remaining.insert(id);
      applyPartition({remaining, object.selectedFaces});
    }
    void separateShells() {
      int index = viewport->selected;
      if (activeToolDialog || index < 0)
        return;
      auto parts = meshmixer::recovered::face_components(*objects[index].mesh);
      if (parts.size() < 2) {
        statusBar()->showMessage(
            "The object has fewer than two connected face shells", 5000);
        return;
      }
      applyPartition(parts);
    }
    void insertSphere(){auto m=std::make_shared<Mesh>();constexpr unsigned rings=24,segments=48;const float pi=3.14159265358979323846f;float top[]={0,0,50},bottom[]={0,0,-50};m->append_vertex(top);for(unsigned r=1;r<rings;++r)for(unsigned s=0;s<segments;++s){float theta=pi*r/rings,phi=2*pi*s/segments;float p[]={50*std::sin(theta)*std::cos(phi),50*std::sin(theta)*std::sin(phi),50*std::cos(theta)};m->append_vertex(p);}auto bottomId=m->append_vertex(bottom);for(unsigned s=0;s<segments;++s)m->append_triangle(0,1+s,1+(s+1)%segments);for(unsigned r=0;r<rings-2;++r)for(unsigned s=0;s<segments;++s){auto a=1+r*segments+s,b=1+r*segments+(s+1)%segments,c=a+segments,d=b+segments;m->append_triangle(a,c,b);m->append_triangle(b,c,d);}for(unsigned s=0;s<segments;++s)m->append_triangle(bottomId,1+(rings-2)*segments+(s+1)%segments,1+(rings-2)*segments+s);checkpoint();objects.push_back({"Sphere",m});refresh(objects.size()-1);viewport->home();}
    int runToolDialog(QDialog& dialog) {
        if(activeToolDialog) return QDialog::Rejected;
        activeToolDialog=&dialog;viewport->previewNavigation=true;
        std::vector<std::pair<QAction*,bool>> actionStates;
        for(auto action:findChildren<QAction*>()) {
            actionStates.push_back({action,action->isEnabled()});action->setEnabled(false);
        }
        if(dialog.property("resumedPlaneCut").toBool() || dialog.property("resumedAlign").toBool() || dialog.property("resumedExtrude").toBool())redoAction->setEnabled(!future.empty());
        std::vector<std::pair<QWidget*,bool>> widgetStates;
        for(auto widget:{findChild<QWidget*>("rail"),findChild<QWidget*>("sidebar"),
                         static_cast<QWidget*>(findChild<QToolBar*>()),static_cast<QWidget*>(inspector)}) {
            if(widget) {widgetStates.push_back({widget,widget->isEnabled()});widget->setEnabled(false);}
        }
        QEventLoop loop;
        connect(&dialog,&QDialog::finished,&loop,&QEventLoop::quit);
        dialog.setModal(false);dialog.show();viewport->update();
        loop.exec();
        activeToolDialog=nullptr;viewport->previewNavigation=false;
        for(const auto& saved:actionStates) saved.first->setEnabled(saved.second);
        for(const auto& saved:widgetStates) saved.first->setEnabled(saved.second);
        viewport->update();
        return dialog.result();
    }
    void setFaceSelection(const meshmixer::recovered::FaceSelection& faces) {
        int index=viewport->selected;
        if(index<0) return;
        if(objects[index].selectedFaces==faces) {surfaceAction->setChecked(true);return;}
        checkpoint();objects[index].selectedFaces=faces;
        surfaceAction->setChecked(true);updateProperties();viewport->update();
    }
    void smoothDialog() {
        int index=viewport->selected;
        if(index<0 || objects[index].selectedFaces.empty()) return;
        auto original=objects[index].mesh;
        auto selection=objects[index].selectedFaces;
        QDialog dialog(this);dialog.setWindowTitle("Smooth selected region");
        auto layout=new QFormLayout(&dialog);
        auto strength=new QDoubleSpinBox;strength->setObjectName("smoothStrength");
        strength->setRange(0,1);strength->setSingleStep(.05);strength->setValue(.25);
        auto iterations=new QSpinBox;iterations->setObjectName("smoothIterations");iterations->setRange(1,100);iterations->setValue(3);
        auto fixed=new QCheckBox("Keep boundary vertices fixed");fixed->setChecked(true);
        fixed->setToolTip("Lock open boundaries and vertices shared with unselected faces");
        auto message=new QLabel;message->setWordWrap(true);
        layout->addRow("Strength",strength);layout->addRow("Iterations",iterations);layout->addRow(fixed);layout->addRow(message);
        auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);layout->addRow(buttons);
        auto preview=[&]{
            try {
                auto result=meshmixer::recovered::smooth_region(*original,selection,strength->value(),iterations->value(),fixed->isChecked());
                objects[index].mesh=std::shared_ptr<Mesh>(std::move(result));
                bool moved=false;
                for(unsigned id=0;id<original->vertex_pool().extent();++id)
                    if(original->vertex_pool().record(id).position!=objects[index].mesh->vertex_pool().record(id).position) {moved=true;break;}
                message->setText(moved ? "" : "No vertices moved. Expand the selection, weld imported faces, or unlock boundaries.");
                buttons->button(QDialogButtonBox::Ok)->setEnabled(true);
            } catch(const std::exception& error) {
                objects[index].mesh=original;message->setText(error.what());buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
            }
            viewport->update();
        };
        connect(strength,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&dialog,[&](double){preview();});
        connect(iterations,QOverload<int>::of(&QSpinBox::valueChanged),&dialog,[&](int){preview();});
        connect(fixed,&QCheckBox::toggled,&dialog,[&](bool){preview();});
        connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        preview();
        bool accepted=runToolDialog(dialog)==QDialog::Accepted;
        auto edited=objects[index].mesh;objects[index].mesh=original;
        bool changed=false;
        if(accepted) for(unsigned id=0;id<original->vertex_pool().extent();++id)
            if(original->vertex_pool().record(id).position!=edited->vertex_pool().record(id).position) {changed=true;break;}
        if(changed) {checkpoint();objects[index].mesh=edited;}
        updateProperties();viewport->update();
    }
    void solidDialog();
    void remeshDialog();
    void booleanDialog(meshmixer::recovered::BooleanOperation);
    void refreshInspection() {
        int index=viewport->selected;
        if(index<0 || index>=int(objects.size()) || viewport->selectedObjects.size()!=1) {inspector->invalidate(nullptr);return;}
        try {
            meshmixer::recovered::InspectionTransform matrix;
            for(unsigned i=0;i<16;++i) matrix[i]=objects[index].transform.constData()[i];
            inspector->display(objects[index],meshmixer::recovered::inspect_mesh(*objects[index].mesh,matrix));
        } catch(const std::exception& error) {
            inspector->current=false;inspector->fillButton->setEnabled(false);inspector->summary->setText(error.what());
        }
    }
    void focusFinding(std::size_t index) {
        if(!inspector->current || index>=inspector->report.findings.size() || viewport->selected<0) return;
        const auto& finding=inspector->report.findings[index];
        setFaceSelection(finding.faces);
        const auto& object=objects[viewport->selected];
        QVector3D minimum(1e30,1e30,1e30),maximum(-1e30,-1e30,-1e30);bool any=false;
        for(auto id:finding.vertices) {
            const auto& position=object.mesh->vertex_pool().record(id).position;
            auto world=object.transform.map(QVector3D(position[0],position[1],position[2]));
            if(!std::isfinite(world.x()) || !std::isfinite(world.y()) || !std::isfinite(world.z())) continue;
            for(unsigned axis=0;axis<3;++axis){minimum[axis]=std::min(minimum[axis],world[axis]);maximum[axis]=std::max(maximum[axis],world[axis]);}
            any=true;
        }
        if(any) {
            viewport->frameCenter=(minimum+maximum)*.5f;
            viewport->frameExtent=std::max((maximum-minimum).length()*1.5f,.001f);
            viewport->zoom=1;viewport->pan={};viewport->update();
        }
    }
    void fillOpeningDialog() {
        int objectIndex=viewport->selected;
        int row=inspector->findings->currentRow();
        if(objectIndex<0 || row<0 || !inspector->current) return;
        auto index=inspector->page*InspectorPanel::pageSize+std::size_t(row);
        if(index>=inspector->report.findings.size()) return;
        auto finding=inspector->report.findings[index];
        if(finding.kind!=meshmixer::recovered::FindingKind::Boundary || !finding.closed) return;
        auto original=objects[objectIndex].mesh;
        QDialog dialog(this);dialog.setWindowTitle("Fill planar opening");
        auto layout=new QFormLayout(&dialog);
        auto tolerance=new QLineEdit("0.00001");tolerance->setObjectName("fillTolerance");
        layout->addRow("Max plane deviation (object units)",tolerance);
        auto message=new QLabel;message->setWordWrap(true);layout->addRow(message);
        auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);layout->addRow(buttons);
        bool valid=false;
        auto preview=[&]{
            try {
                bool parsed=false;double deviation=tolerance->text().toDouble(&parsed);
                if(!parsed) throw std::invalid_argument("Enter a nonnegative planarity tolerance");
                auto result=meshmixer::recovered::fill_planar_boundary(*original,finding.vertices,deviation);
                objects[objectIndex].mesh=std::shared_ptr<Mesh>(std::move(result));valid=true;
                message->setText(QString("Preview adds %1 triangles").arg(objects[objectIndex].mesh->triangle_pool().state().live_count-original->triangle_pool().state().live_count));
            } catch(const std::exception& error) {objects[objectIndex].mesh=original;valid=false;message->setText(error.what());}
            buttons->button(QDialogButtonBox::Ok)->setEnabled(valid);viewport->update();
        };
        connect(tolerance,&QLineEdit::textChanged,&dialog,[&](const QString&){preview();});
        connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        preview();bool accepted=runToolDialog(dialog)==QDialog::Accepted && valid;
        auto edited=objects[objectIndex].mesh;objects[objectIndex].mesh=original;
        if(accepted) {checkpoint();objects[objectIndex].mesh=edited;objects[objectIndex].selectedFaces.clear();}
        updateProperties();viewport->update();
        if(accepted) refreshInspection();
    }
    bool saveProject(const QString& path, bool report = true) {
        try {
            scene_io::write(path, state());
            projectPath = path; dirty = false;
            setWindowTitle("MeshLux — " + QFileInfo(path).fileName());
            return true;
        } catch(const std::exception& error) {
            if(report) QMessageBox::warning(this,"Save failed",error.what());
            return false;
        }
    }
    bool openProject(const QString& path, bool report = true) {
        try {
            auto restored = scene_io::read(path);
            history.clear(); future.clear();
            applyState(restored,true);
            projectPath = path; dirty = false;
            setWindowTitle("MeshLux — " + QFileInfo(path).fileName());
            return true;
        } catch(const std::exception& error) {
            if(report) QMessageBox::warning(this,"Open failed",error.what());
            return false;
        }
    }
    bool saveProjectDialog(bool saveAs) {
        auto path = projectPath;
        if(saveAs || path.isEmpty()) path = QFileDialog::getSaveFileName(this,"Save MeshLux project",path,"MeshLux project (*.meshlux)");
        if(path.isEmpty()) return false;
        if(!path.endsWith(".meshlux",Qt::CaseInsensitive)) path += ".meshlux";
        return saveProject(path);
    }
    bool maybeSave() {
        if(!dirty) return true;
        auto answer = QMessageBox::question(this,"Save project?","Save your changes before closing this project?",
                                            QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Save);
        if(answer == QMessageBox::Cancel) return false;
        return answer == QMessageBox::Discard || saveProjectDialog(false);
    }
    void transformDialog() {
        int selected = viewport->selected;
        if(selected < 0) return;
        auto original = objects[selected].transform;
        QDialog dialog(this);
        dialog.setWindowTitle("Transform object");
        auto layout = new QFormLayout(&dialog);
        std::array<QDoubleSpinBox*,7> controls{};
        const QStringList labels = {"Move X", "Move Y", "Move Z", "Rotate X (degrees)", "Rotate Y (degrees)", "Rotate Z (degrees)", "Uniform scale"};
        for(int i=0;i<7;++i) {
            controls[i] = new QDoubleSpinBox;
            controls[i]->setDecimals(4);
            controls[i]->setRange(i==6 ? .0001 : -1000000, 1000000);
            controls[i]->setValue(i==6 ? 1 : 0);
            layout->addRow(labels[i],controls[i]);
        }
        QVector3D minimum(1e30,1e30,1e30),maximum(-1e30,-1e30,-1e30);
        bool hasVertices=false;
        const auto& mesh=*objects[selected].mesh;
        for(unsigned i=0;i<mesh.vertex_pool().extent();++i) {
            const auto& vertex=mesh.vertex_pool().record(i);
            if(!scene_io::live(vertex.reference_count)) continue;
            auto world=original.map(QVector3D(vertex.position[0],vertex.position[1],vertex.position[2]));
            for(int k=0;k<3;++k){minimum[k]=std::min(minimum[k],world[k]);maximum[k]=std::max(maximum[k],world[k]);}
            hasVertices=true;
        }
        auto pivot=hasVertices ? (minimum+maximum)*.5f : QVector3D();
        auto preview = [&, selected] {
            QMatrix4x4 delta;
            delta.translate(controls[0]->value(), controls[1]->value(), controls[2]->value());
            delta.translate(pivot);
            delta.rotate(controls[3]->value(),1,0,0);
            delta.rotate(controls[4]->value(),0,1,0);
            delta.rotate(controls[5]->value(),0,0,1);
            delta.scale(controls[6]->value());
            delta.translate(-pivot);
            objects[selected].transform = delta * original;
            viewport->update();
        };
        for(auto control : controls) connect(control,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&dialog,[&](double){preview();});
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        layout->addRow(buttons);
        connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        bool accepted = runToolDialog(dialog) == QDialog::Accepted;
        auto edited = objects[selected].transform;
        objects[selected].transform = original;
        if(accepted && edited != original) {
            checkpoint(); objects[selected].transform = edited;
        }
        viewport->update();
    }

protected:
    void closeEvent(QCloseEvent* event) override {
        if(activeToolDialog){activeToolDialog->reject();event->ignore();return;}
        if(maybeSave()) event->accept(); else event->ignore();
    }
    void dragEnterEvent(QDragEnterEvent* e)override{if(activeToolDialog)return;if(e->mimeData()->hasUrls())e->acceptProposedAction();}
    void dropEvent(QDropEvent* e)override{if(activeToolDialog)return;for(auto url:e->mimeData()->urls())if(url.isLocalFile())load(url.toLocalFile());e->acceptProposedAction();}
};

#include "remesh_tool.hpp"

#include "boolean_tool.hpp"

#include "solid_tool.hpp"
#include "sculpt_tool.hpp"
#include "hollow_tool.hpp"
#include "thickness_tool.hpp"
#include "self_intersections_tool.hpp"
#include "plane_cut_tool.hpp"
#include "align_tool.hpp"
#include "extrude_tool.hpp"

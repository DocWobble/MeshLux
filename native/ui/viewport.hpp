#pragma once
#include "scene.hpp"
#include "depth_buffer.hpp"
#include <optional>
class Viewport:public QWidget {
public:
    std::vector<Object>* objects=nullptr;int selected=-1;
    std::set<int> selectedObjects;
    float yaw=-28,pitch=22,zoom=1;QPointF pan;bool wire=false,grid=true;
    QVector3D frameCenter;
    float frameExtent = 1;
    bool surfaceMode = false;
    bool painting = false;
    bool sculptMode = false, sculptStroke = false;
    float brushRadius = 1;
    QPointF brushCursor;
    std::function<void()> sculptStarted, sculptFinished;
    std::function<void(int,unsigned,QVector3D,QVector3D,Qt::KeyboardModifiers)> sculptSample;
    struct SurfaceHit {int object;unsigned triangle;QVector3D point;Qt::KeyboardModifiers modifiers=Qt::NoModifier;};
    bool placementMode=false;
    QString placementHint="Click surface to place an escape hole  ·  Drag to orbit  ·  Middle-drag to pan";
    std::function<void(SurfaceHit)> surfacePointPicked;
    std::vector<std::pair<QVector3D,float>> surfaceMarkers;
    std::vector<std::pair<QVector3D,QVector3D>> guideSegments;
    QUuid diagnosticObject;
    std::map<unsigned,QColor> diagnosticColors;
    bool previewNavigation = false;
    std::function<void()> cancelPreview;
    std::function<void(int,bool)> picked;
    std::function<void()> strokeStarted, strokeFinished;
    std::function<void(int,unsigned,bool,bool)> facePicked;
    struct Face {QPolygonF polygon;QColor color;int object;unsigned triangle;std::array<double,3> vertexDepth;};
    std::vector<Face> faces;
    DepthBuffer depthBuffer;
    std::optional<SurfaceHit> surfaceHit(const QPointF& position) const {
        const int index=depthBuffer.faceAt(position);
        if(index<0 || index>=int(faces.size()) || !objects) return {};
        const auto& face=faces[index];const auto& p=face.polygon;
        auto edge=[](QPointF a,QPointF b,QPointF q){return (b.x()-a.x())*(q.y()-a.y())-(b.y()-a.y())*(q.x()-a.x());};
        const double area=edge(p[0],p[1],p[2]);if(std::abs(area)<1e-12)return {};
        const QPointF sample(std::floor(position.x())+.5,std::floor(position.y())+.5);
        const double a=edge(p[1],p[2],sample)/area,b=edge(p[2],p[0],sample)/area,c=1-a-b;
        const auto& object=(*objects)[face.object];
        const auto& triangle=object.mesh->triangle_pool().record(face.triangle);
        QVector3D local[3];for(int k=0;k<3;++k){auto& v=object.mesh->vertex_pool().record(triangle.vertices[k]).position;local[k]={v[0],v[1],v[2]};}
        return SurfaceHit{face.object,face.triangle,local[0]*a+local[1]*b+local[2]*c};
    }
    explicit Viewport(QWidget* parent=nullptr):QWidget(parent){setMinimumSize(400,300);setFocusPolicy(Qt::StrongFocus);setMouseTracking(true);setObjectName("meshViewport");}
    void home(){auto frame=bounds();frameCenter=frame.first;frameExtent=frame.second;yaw=-28;pitch=22;zoom=1;pan={};update();}
    std::pair<QVector3D,float> bounds() const {
        QVector3D lo(1e30,1e30,1e30),hi(-1e30,-1e30,-1e30);bool any=false;
        if(objects)for(const auto& object:*objects)if(object.visible)for(unsigned i=0;i<object.mesh->vertex_pool().extent();++i){
            const auto& v=object.mesh->vertex_pool().record(i);if(v.reference_count<=0 || v.reference_count==INT_MAX)continue;
            auto world=object.transform.map(QVector3D(v.position[0],v.position[1],v.position[2]));
            for(int k=0;k<3;++k){lo[k]=std::min(lo[k],world[k]);hi[k]=std::max(hi[k],world[k]);}any=true;
        }
        return any?std::make_pair((lo+hi)*.5f,std::max((hi-lo).length(),.001f)):std::make_pair(QVector3D(),1.f);
    }
protected:
    QPoint last,press;Qt::MouseButton drag=Qt::NoButton;
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.fillRect(rect(),QColor("#d3d5d7"));
        if(grid){p.setPen(QColor("#c3c6c9"));int step=40;for(int x=width()/2%step;x<width();x+=step)p.drawLine(x,0,x,height());for(int y=height()/2%step;y<height();y+=step)p.drawLine(0,y,width(),y);}
        auto center=frameCenter;auto extent=frameExtent;QMatrix4x4 rotation;rotation.rotate(pitch,1,0,0);rotation.rotate(yaw,0,1,0);
        float scale=std::min(width(),height())*.78f/extent*zoom;QPointF origin(width()*.5+pan.x(),height()*.5+pan.y());faces.clear();
        auto project=[&](QVector3D v){return QPointF(origin.x()+v.x()*scale,origin.y()-v.y()*scale);};
        if(objects)for(std::size_t oi=0;oi<objects->size();++oi){const auto& object=(*objects)[oi];if(!object.visible)continue;const auto& mesh=*object.mesh;
            for(unsigned t=0;t<mesh.triangle_pool().extent();++t){const auto& triangle=mesh.triangle_pool().record(t);if(triangle.reference_count<=0 || triangle.reference_count==INT_MAX)continue;
                QVector3D v[3];for(int k=0;k<3;++k){auto& position=mesh.vertex_pool().record(triangle.vertices[k]).position;v[k]=rotation.map(object.transform.map(QVector3D(position[0],position[1],position[2]))-center);}
                auto normal=QVector3D::crossProduct(v[1]-v[0],v[2]-v[0]).normalized();float light=.35f+.65f*std::abs(QVector3D::dotProduct(normal,QVector3D(-.3f,.6f,1).normalized()));
                QColor base=(selectedObjects.count(int(oi)) || static_cast<int>(oi)==selected)?QColor(surfaceMode?"#b5c2cb":"#dba86a"):QColor("#a3b5bf");
                if(object.id==diagnosticObject){auto color=diagnosticColors.find(t);if(color!=diagnosticColors.end())base=color->second;}
                if(surfaceMode && object.selectedFaces.count(t)) base=QColor("#ffa338");QColor color=QColor::fromRgbF(base.redF()*light,base.greenF()*light,base.blueF()*light);
                faces.push_back({QPolygonF{QVector<QPointF>{project(v[0]),project(v[1]),project(v[2])}},color,static_cast<int>(oi),t,{v[0].z(),v[1].z(),v[2].z()}});
            }
        }
        depthBuffer.reset(width(),height());
        for(std::size_t i=0;i<faces.size();++i){const auto& face=faces[i];
            depthBuffer.triangle({face.polygon[0],face.polygon[1],face.polygon[2]},face.vertexDepth,face.color.rgba(),int(i),wire);
        }
        p.drawImage(0,0,depthBuffer.image);
        p.setPen(QPen(QColor("#b84739"),1.3));
        for(const auto& line:guideSegments)p.drawLine(project(rotation.map(line.first-center)),project(rotation.map(line.second-center)));
        for(const auto& marker:surfaceMarkers) {
            p.setPen(QPen(QColor("#b43c30"),2));p.setBrush(Qt::NoBrush);
            p.drawEllipse(project(rotation.map(marker.first-center)),marker.second*scale,marker.second*scale);
        }
        if(sculptMode && selected>=0 && objects && selected<int(objects->size())) {
            const auto& transform=(*objects)[selected].transform;
            const double radius=brushRadius*transform.mapVector(QVector3D(1,0,0)).length()*scale;
            p.setPen(QPen(QColor("#fff3ca"),1.5));p.setBrush(Qt::NoBrush);
            p.drawEllipse(brushCursor,radius,radius);
        }
        p.setPen(QColor("#59616a"));p.drawText(22,30,"ORTHOGRAPHIC / ORBIT");
        if(!objects || objects->empty()){QFont f=p.font();f.setPointSize(22);p.setFont(f);p.drawText(rect().adjusted(0,-32,0,0),Qt::AlignCenter,"Start with a mesh");f.setPointSize(11);p.setFont(f);p.drawText(rect().adjusted(0,40,0,0),Qt::AlignCenter,"Open an OBJ or STL, drop it here, or insert a sphere.");}
        p.setFont(QFont("Sans Serif",9));p.drawText(22,height()-20,placementMode ? placementHint : sculptMode ? "Drag to sculpt  ·  Shift to smooth  ·  Ctrl to invert  ·  Alt + drag to orbit" : (surfaceMode && !previewNavigation) ? "Drag to select faces  ·  Shift to subtract  ·  Double-click connected  ·  Alt + drag to orbit" : "Drag to orbit  ·  Middle / Shift + drag to pan  ·  Scroll to zoom  ·  F to frame");
        QPointF axis(width()-58,58);const QVector3D directions[]={{1,0,0},{0,1,0},{0,0,1}};const QColor colors[]={QColor("#bb6259"),QColor("#5d8b64"),QColor("#547ea5")};
        for(int k=0;k<3;++k){auto v=rotation.mapVector(directions[k]);QPointF end=axis+QPointF(v.x()*29,-v.y()*29);p.setPen(QPen(colors[k],2));p.drawLine(axis,end);p.drawText(end+QPointF(3,-3),QString("XYZ").mid(k,1));}
    }
    const Face* hitFace(const QPointF& position) const {
        const int index=depthBuffer.faceAt(position);
        return index>=0 && index<int(faces.size()) ? &faces[index] : nullptr;
    }
    void paintFace(const QPointF& position, Qt::KeyboardModifiers modifiers, bool connected=false) {
        const auto* face=hitFace(position);
        if(face && facePicked) facePicked(face->object,face->triangle,modifiers&Qt::ShiftModifier,connected);
    }
    void sculptAt(const QPointF& position,const QPointF& delta,Qt::KeyboardModifiers modifiers) {
        // Repaint first: the previous stamp may have moved the hit surface.
        repaint();
        const auto hit=surfaceHit(position);
        if(!hit || hit->object!=selected || !sculptSample) return;
        const auto& object=(*objects)[selected];
        QMatrix4x4 rotation;rotation.rotate(pitch,1,0,0);rotation.rotate(yaw,0,1,0);
        const float scale=std::min(width(),height())*.78f/frameExtent*zoom;
        bool valid=false;auto inverse=(rotation*object.transform).inverted(&valid);
        if(!valid || scale<=0) return;
        const auto displacement=inverse.mapVector(QVector3D(delta.x()/scale,-delta.y()/scale,0));
        sculptSample(hit->object,hit->triangle,hit->point,displacement,modifiers);
    }
    void mousePressEvent(QMouseEvent* event) override {
        last=press=event->pos();drag=event->button();setFocus();
        brushCursor=event->localPos();
        sculptStroke=sculptMode && drag==Qt::LeftButton && !(event->modifiers()&Qt::AltModifier);
        if(sculptStroke) {if(sculptStarted)sculptStarted();sculptAt(event->localPos(),{},event->modifiers());}
        painting=!sculptMode && surfaceMode && !previewNavigation && drag==Qt::LeftButton && !(event->modifiers()&Qt::AltModifier);
        if(painting) {
            if(strokeStarted) strokeStarted();
            paintFace(event->localPos(),event->modifiers());
        }
    }
    void mouseMoveEvent(QMouseEvent* event) override {
        auto delta=event->pos()-last;last=event->pos();
        brushCursor=event->localPos();
        if(sculptStroke) {
            const int steps=std::min(128,std::max(1,int(std::hypot(delta.x(),delta.y())/6)));
            QPointF start=event->localPos()-QPointF(delta);
            for(int step=1;step<=steps;++step)sculptAt(start+QPointF(delta)*(double(step)/steps),QPointF(delta)/steps,event->modifiers());
        }
        else if(painting) {
            int steps=std::min(512,std::max(1,(std::max(std::abs(delta.x()),std::abs(delta.y()))+3)/4));
            QPointF start=event->localPos()-QPointF(delta);
            for(int step=1;step<=steps;++step)
                paintFace(start+QPointF(delta)*(double(step)/steps),event->modifiers());
        }
        else if(drag==Qt::MiddleButton || (event->modifiers()&Qt::ShiftModifier)) pan+=delta;
        else if(drag!=Qt::NoButton) {
            yaw+=delta.x()*.5f;pitch=std::clamp(pitch+delta.y()*.5f,-89.f,89.f);
        }
        update();
    }
    void mouseReleaseEvent(QMouseEvent* event) override {
        if(sculptStroke) {if(sculptFinished)sculptFinished();}
        else if(painting) {
            paintFace(event->localPos(),event->modifiers());
            if(strokeFinished) strokeFinished();
        } else if(placementMode && drag==Qt::LeftButton && !(event->modifiers()&Qt::AltModifier) && (event->pos()-press).manhattanLength()<4) {
            repaint();auto hit=surfaceHit(event->localPos());if(hit && surfacePointPicked){hit->modifiers=event->modifiers();surfacePointPicked(*hit);}
        } else if(!surfaceMode && !previewNavigation && drag==Qt::LeftButton && (event->pos()-press).manhattanLength()<4) {
            const auto* face=hitFace(event->localPos());
            if(picked) picked(face ? face->object : -1,event->modifiers()&Qt::ShiftModifier);
        }
        painting=false;sculptStroke=false;drag=Qt::NoButton;
    }
    void mouseDoubleClickEvent(QMouseEvent* event) override {
        if(!sculptMode && surfaceMode && !previewNavigation && event->button()==Qt::LeftButton) {
            if(strokeStarted) strokeStarted();
            paintFace(event->localPos(),event->modifiers(),true);
            if(strokeFinished) strokeFinished();
            drag=Qt::NoButton;
        }
    }
    void wheelEvent(QWheelEvent*e)override{zoom=std::clamp(float(zoom*std::pow(1.0015f,e->angleDelta().y())),.05f,50.f);update();}
    void keyPressEvent(QKeyEvent*e)override{
        if(e->key()==Qt::Key_Escape && previewNavigation && cancelPreview) cancelPreview();
        else if(e->key()==Qt::Key_F) home();
        else QWidget::keyPressEvent(e);
    }
};

#pragma once
#include "scene.hpp"
class Viewport:public QWidget {
public:
    std::vector<Object>* objects=nullptr;int selected=-1;
    float yaw=-28,pitch=22,zoom=1;QPointF pan;bool wire=false,grid=true;
    QVector3D frameCenter;
    float frameExtent = 1;
    std::function<void(int)> picked;
    struct Face {QPolygonF polygon;float depth;QColor color;int object;};
    std::vector<Face> faces;
    explicit Viewport(QWidget* parent=nullptr):QWidget(parent){setMinimumSize(400,300);setFocusPolicy(Qt::StrongFocus);setObjectName("meshViewport");}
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
                QColor base=static_cast<int>(oi)==selected?QColor("#dba86a"):QColor("#a3b5bf");QColor color=QColor::fromRgbF(base.redF()*light,base.greenF()*light,base.blueF()*light);
                faces.push_back({QPolygonF{QVector<QPointF>{project(v[0]),project(v[1]),project(v[2])}},(v[0].z()+v[1].z()+v[2].z())/3,color,static_cast<int>(oi)});
            }
        }
        std::stable_sort(faces.begin(),faces.end(),[](const Face&a,const Face&b){return a.depth<b.depth;});
        for(const auto& face:faces){p.setBrush(face.color);p.setPen(wire?QPen(QColor("#39454d"),.6):QPen(face.color,.4));p.drawPolygon(face.polygon);}
        p.setPen(QColor("#59616a"));p.drawText(22,30,"ORTHOGRAPHIC / ORBIT");
        if(!objects || objects->empty()){QFont f=p.font();f.setPointSize(22);p.setFont(f);p.drawText(rect().adjusted(0,-32,0,0),Qt::AlignCenter,"Start with a mesh");f.setPointSize(11);p.setFont(f);p.drawText(rect().adjusted(0,40,0,0),Qt::AlignCenter,"Open a binary STL, drop it here, or insert a sphere.");}
        p.setFont(QFont("Sans Serif",9));p.drawText(22,height()-20,"Drag to orbit  ·  Middle / Shift + drag to pan  ·  Scroll to zoom  ·  F to frame");
        QPointF axis(width()-58,58);const QVector3D directions[]={{1,0,0},{0,1,0},{0,0,1}};const QColor colors[]={QColor("#bb6259"),QColor("#5d8b64"),QColor("#547ea5")};
        for(int k=0;k<3;++k){auto v=rotation.mapVector(directions[k]);QPointF end=axis+QPointF(v.x()*29,-v.y()*29);p.setPen(QPen(colors[k],2));p.drawLine(axis,end);p.drawText(end+QPointF(3,-3),QString("XYZ").mid(k,1));}
    }
    void mousePressEvent(QMouseEvent* e)override{last=press=e->pos();drag=e->button();setFocus();}
    void mouseMoveEvent(QMouseEvent* e)override{auto delta=e->pos()-last;last=e->pos();if(drag==Qt::MiddleButton || (e->modifiers()&Qt::ShiftModifier))pan+=delta;else if(drag!=Qt::NoButton){yaw+=delta.x()*.5f;pitch=std::clamp(pitch+delta.y()*.5f,-89.f,89.f);}update();}
    void mouseReleaseEvent(QMouseEvent* e)override{if(drag==Qt::LeftButton && (e->pos()-press).manhattanLength()<4){int hit=-1;for(auto f=faces.rbegin();f!=faces.rend();++f)if(f->polygon.containsPoint(e->localPos(),Qt::OddEvenFill)){hit=f->object;break;}if(picked)picked(hit);}drag=Qt::NoButton;}
    void wheelEvent(QWheelEvent*e)override{zoom=std::clamp(float(zoom*std::pow(1.0015f,e->angleDelta().y())),.05f,50.f);update();}
    void keyPressEvent(QKeyEvent*e)override{if(e->key()==Qt::Key_F)home();else QWidget::keyPressEvent(e);}
};

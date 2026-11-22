#include "../native/ui/viewport.hpp"
#include <iostream>
#include <stdexcept>

static void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

int main(int argc, char** argv) {
    QApplication app(argc,argv);
    try {
        const std::array<QPointF,3> triangle{{{5,5},{95,5},{5,95}}};
        const QRgb red=qRgb(255,0,0), blue=qRgb(0,0,255);
        DepthBuffer buffer;
        // The two surfaces cross: neither whole triangle can be drawn last.
        for (bool reverse : {false,true}) {
            buffer.reset(100,100);
            auto slope=[&]{buffer.triangle(triangle,{-1,1,-1},red,0);};
            auto plane=[&]{buffer.triangle(triangle,{0,0,0},blue,1);};
            if(reverse){plane();slope();}else{slope();plane();}
            require(buffer.faceAt({15,15})==1 && buffer.image.pixel(15,15)==blue,
                    "Left side did not display/pick the nearer flat surface");
            require(buffer.faceAt({70,10})==0 && buffer.image.pixel(70,10)==red,
                    "Right side did not display/pick the nearer sloped surface");
            require(buffer.faceAt({90,90})==-1,"Empty space picked a face");
        }
        buffer.reset(100,100);
        buffer.triangle({triangle[2],triangle[1],triangle[0]},{-1,1,-1},red,0);
        require(buffer.faceAt({70,10})==0,"Reversed winding was culled");
        buffer.triangle({QPointF(-1e30,-1e30),QPointF(1e30,-1e30),QPointF(0,1e30)},
                        {2,2,2},blue,1);
        require(buffer.faceAt({70,10})==1,"Offscreen triangle was not clipped");
        require(buffer.faceAt({-1,5})==-1 && buffer.faceAt({100,5})==-1,
                "Out-of-bounds picking was not rejected");
        buffer.reset(100,100);
        require(buffer.faceAt({70,10})==-1,"Clearing retained a hidden face");
        buffer.triangle({QPointF(0,0),QPointF(0,0),QPointF(0,0)},{0,0,0},red,0);
        buffer.triangle(triangle,{NAN,0,0},red,0);
        require(buffer.faceAt({15,15})==-1,"Invalid triangle entered the depth buffer");

        // Exercise actual viewport painting and mouse object/face selection.
        auto mesh=std::make_shared<Mesh>();
        auto vertex=[](Mesh& m, float x,float y,float z){float p[]={x,y,z};return m.append_vertex(p);};
        auto a=vertex(*mesh,-1,1,-1);
        auto b=vertex(*mesh,1,1,1);
        auto c=vertex(*mesh,-1,-1,-1);
        mesh->append_triangle(a,b,c);
        auto planeMesh=std::make_shared<Mesh>();
        a=vertex(*planeMesh,-1,1,0);
        b=vertex(*planeMesh,1,1,0);
        c=vertex(*planeMesh,-1,-1,0);
        planeMesh->append_triangle(a,b,c);
        std::vector<Object> objects{{"slope",mesh},{"plane",planeMesh}};
        Viewport viewport;
        viewport.objects=&objects;viewport.yaw=viewport.pitch=0;
        viewport.frameExtent=2;viewport.resize(400,400);
        viewport.show();app.processEvents();
        viewport.grab();
        if(argc>1) require(viewport.grab().save(QString::fromLocal8Bit(argv[1])),
                           "Could not save crossing-surface viewport evidence");
        int picked=-1;
        viewport.picked=[&](int object,bool){picked=object;};
        auto click=[&](QPointF position){
            QMouseEvent press(QEvent::MouseButtonPress,position,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
            QMouseEvent release(QEvent::MouseButtonRelease,position,Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
            QApplication::sendEvent(&viewport,&press);QApplication::sendEvent(&viewport,&release);
        };
        click({100,100});require(picked==1,"Viewport picked the occluded object on the left");
        click({290,80});require(picked==0,"Viewport picked the occluded object on the right");
        viewport.surfaceMode=true;
        viewport.facePicked=[&](int object,unsigned,bool,bool){picked=object;};
        click({100,100});require(picked==1,"Face painting selected an occluded face");
        objects[1].visible=false;viewport.grab();
        click({100,100});require(picked==0,"Hidden object remained pickable");
        viewport.wire=true;viewport.grab();
        click({290,80});require(picked==0,"Wire overlay changed face picking");
        viewport.resize(640,480);viewport.grab();
        require(viewport.depthBuffer.image.size()==viewport.size(),"Resize retained stale buffers");
        std::cout<<"Crossing surface visibility, draw-order independence, clipping, invalid geometry, object/face picking, visibility, wireframe and resize passed\n";
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n';return 1;
    }
}

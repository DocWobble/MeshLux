#pragma once
#include <QMatrix4x4>
#include <QQuaternion>
#include <QVector3D>
#include <cmath>
#include <stdexcept>
namespace alignment {
struct Frame {QVector3D point,normal;};
inline bool finite(QVector3D p){return std::isfinite(p.x()) && std::isfinite(p.y()) && std::isfinite(p.z());}
inline QVector3D unit(QVector3D p){const double length=std::sqrt(double(p.x())*p.x()+double(p.y())*p.y()+double(p.z())*p.z());return {float(p.x()/length),float(p.y()/length),float(p.z()/length)};}
inline QMatrix4x4 transform(const QMatrix4x4& original,Frame source,Frame destination,bool rotate,bool flip,double roll=0){
    const auto zero=[](QVector3D n){return n.x()==0 && n.y()==0 && n.z()==0;};
    if(!finite(source.point) || !finite(destination.point) || !finite(source.normal) || !finite(destination.normal) || zero(source.normal) || zero(destination.normal))
        throw std::invalid_argument("Alignment requires finite points and nonzero frame normals");
    QMatrix4x4 delta;delta.translate(destination.point);
    if(!std::isfinite(roll))throw std::invalid_argument("Alignment roll must be finite");
    if(rotate){const auto normal=unit(flip?-destination.normal:destination.normal);delta.rotate(QQuaternion::fromAxisAndAngle(normal,roll)*QQuaternion::rotationTo(unit(source.normal),normal));}
    delta.translate(-source.point);auto result=delta*original;
    for(int k=0;k<16;++k)if(!std::isfinite(result.constData()[k]))throw std::invalid_argument("Alignment exceeds coordinate range");
    return result;
}
}

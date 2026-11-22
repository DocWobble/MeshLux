#pragma once
#include "scene_io.hpp"
#include "thickness.hpp"
#include <QCryptographicHash>
inline QJsonObject thicknessReportJson(const Object& object,
    const meshmixer::recovered::ThicknessOptions& options,
    const meshmixer::recovered::ThicknessReport& report) {
    auto number=[](double value)->QJsonValue{return std::isfinite(value)?QJsonValue(value):QJsonValue(QJsonValue::Null);};
    auto point=[](const meshmixer::recovered::SpatialPoint& p){return QJsonArray{p[0],p[1],p[2]};};
    QJsonArray matrix;for(auto v:options.transform)matrix.append(v);
    QJsonArray faces;std::map<unsigned,unsigned> exportIds;
    for(unsigned i=0;i<report.faces.size();++i)exportIds[report.faces[i].face]=i;
    for(unsigned i=0;i<report.faces.size();++i){const auto& face=report.faces[i];
        QJsonObject value{{"face",double(face.face)},{"export_face",int(i)},{"minimum",number(face.minimum)},{"maximum",face.samples>face.unresolved?number(face.maximum):QJsonValue(QJsonValue::Null)},
            {"samples",double(face.samples)},{"unresolved",double(face.unresolved)},
            {"threshold_ambiguous",face.threshold_ambiguous},
            {"thin",report.thin_faces.count(face.face)!=0},{"origin",point(face.origin)},{"direction",point(face.direction)},{"opposite",point(face.opposite)}};
        if(face.opposing_face!=UINT32_MAX)value["opposing_export_face"]=int(exportIds.at(face.opposing_face));
        faces.append(value);
    }
    const auto hash=QCryptographicHash::hash(QJsonDocument(scene_io::encodeMesh(*object.mesh)).toJson(QJsonDocument::Compact),QCryptographicHash::Sha256).toHex();
    return {{"schema",1},{"method","sampled inward normal chords"},{"object",object.name},{"object_id",object.id.toString()},
        {"geometry_sha256",QString::fromLatin1(hash)},{"transform",matrix},{"threshold",options.threshold},{"sample_spacing",options.sample_spacing},
        {"comparison_tolerance",report.comparison_tolerance},
        {"samples",double(report.samples)},{"unresolved_samples",double(report.unresolved_samples)},
        {"minimum_measured_chord",number(report.minimum)},{"maximum_measured_chord",report.samples>report.unresolved_samples?number(report.maximum):QJsonValue(QJsonValue::Null)},
        {"thin_faces",int(report.thin_faces.size())},{"unresolved_faces",int(report.unresolved_faces.size())},
        {"continuous_minimum_certified",false},{"faces",faces}};
}

#pragma once
#include "scene.hpp"
#include <limits>
#include <unordered_map>

namespace scene_io {
inline bool live(int references) {
    return references > 0 && references != INT_MAX;
}

inline QJsonArray values(const float* data, int count) {
    QJsonArray result;
    for (int i = 0; i < count; ++i) {
        if (!std::isfinite(data[i]))
            throw std::runtime_error("Project contains non-finite geometry or transform values");
        result.append(double(data[i]));
    }
    return result;
}

inline void floats(const QJsonValue& value, float* destination, int count) {
    const auto array = value.toArray();
    if (!value.isArray() || array.size() != count)
        throw std::runtime_error("Invalid project numeric array");
    for (int i = 0; i < count; ++i) {
        double number = array[i].toDouble(std::numeric_limits<double>::quiet_NaN());
        if (!std::isfinite(number) || std::abs(number) > std::numeric_limits<float>::max())
            throw std::runtime_error("Invalid project numeric value");
        destination[i] = float(number);
    }
}

inline QJsonObject encodeMesh(const Mesh& mesh) {
    QJsonArray vertices, triangles;
    std::unordered_map<unsigned, unsigned> ids;
    for (unsigned i = 0; i < mesh.vertex_pool().extent(); ++i) {
        const auto& vertex = mesh.vertex_pool().record(i);
        if (!live(vertex.reference_count)) continue;
        ids.emplace(i, unsigned(vertices.size()));
        vertices.append(QJsonObject{
            {"position", values(vertex.position.data(), 3)},
            {"normal", values(vertex.normal.data(), 3)},
            {"color", values(vertex.auxiliary.data(), 4)},
            {"flags", double(vertex.flags)}
        });
    }
    for (unsigned i = 0; i < mesh.triangle_pool().extent(); ++i) {
        const auto& triangle = mesh.triangle_pool().record(i);
        if (!live(triangle.reference_count)) continue;
        QJsonArray indices;
        for (auto id : triangle.vertices) indices.append(double(ids.at(id)));
        triangles.append(indices);
    }
    return {{"vertices", vertices}, {"triangles", triangles}};
}

inline unsigned integer(const QJsonValue& value, unsigned maximum) {
    double number = value.toDouble(-1);
    if (!std::isfinite(number) || number < 0 || number > maximum || std::floor(number) != number)
        throw std::runtime_error("Invalid project index or flags");
    return unsigned(number);
}

inline std::shared_ptr<Mesh> decodeMesh(const QJsonObject& data) {
    if (!data["vertices"].isArray() || !data["triangles"].isArray())
        throw std::runtime_error("Project mesh arrays are missing");
    const auto vertices = data["vertices"].toArray();
    const auto triangles = data["triangles"].toArray();
    auto mesh = std::make_shared<Mesh>();
    for (const auto& value : vertices) {
        const auto vertex = value.toObject();
        float position[3], normal[3], color[4];
        floats(vertex["position"], position, 3);
        floats(vertex["normal"], normal, 3);
        floats(vertex["color"], color, 4);
        auto id = mesh->append_vertex(position, normal);
        auto& record = mesh->vertex_pool().record(id);
        std::copy(color, color + 4, record.auxiliary.begin());
        record.flags = integer(vertex["flags"], UINT_MAX);
    }
    for (const auto& value : triangles) {
        if (!value.isArray() || value.toArray().size() != 3 || vertices.isEmpty())
            throw std::runtime_error("Invalid project triangle");
        auto indices = value.toArray();
        mesh->append_triangle(integer(indices[0], vertices.size() - 1),
                              integer(indices[1], vertices.size() - 1),
                              integer(indices[2], vertices.size() - 1));
    }
    return mesh;
}

inline void write(const QString& path, const SceneState& scene) {
    QJsonArray objects;
    for (const auto& object : scene.objects) {
        QJsonArray notices;for(const auto& notice:object.importNotices)notices.append(notice);
        QJsonArray selection;
        std::unordered_map<unsigned,unsigned> storedFaces;unsigned nextFace=0;
        for(unsigned face=0;face<object.mesh->triangle_pool().extent();++face)
            if(live(object.mesh->triangle_pool().record(face).reference_count))storedFaces.emplace(face,nextFace++);
        for(auto face:object.selectedFaces){auto found=storedFaces.find(face);if(found==storedFaces.end())throw std::runtime_error("Project selection contains a missing face");selection.append(double(found->second));}
        objects.append(QJsonObject{
            {"id", object.id.toString(QUuid::WithoutBraces)},
            {"name", object.name}, {"visible", object.visible},
            {"transform", values(object.transform.constData(), 16)},
            {"mesh", encodeMesh(*object.mesh)}, {"selectedFaces", selection}, {"importNotices",notices}
        });
    }
    QJsonArray selectedObjects;
    auto selection=scene.selectedObjects;
    if(selection.empty() && scene.selected>=0)selection.insert(scene.selected);
    if(scene.selected < -1 || scene.selected >= int(scene.objects.size()) ||
       ((scene.selected<0)!=selection.empty()) ||
       (scene.selected>=0 && !selection.count(scene.selected)))
        throw std::runtime_error("Invalid primary scene selection");
    for(auto index:selection) {
        if(index<0 || index>=int(scene.objects.size()))throw std::runtime_error("Invalid scene object selection");
        selectedObjects.append(scene.objects[index].id.toString(QUuid::WithoutBraces));
    }
    float camera[] = {scene.yaw, scene.pitch, scene.zoom, float(scene.pan.x()), float(scene.pan.y()), scene.frameCenter.x(), scene.frameCenter.y(), scene.frameCenter.z(), scene.frameExtent};
    QJsonObject root{{"format", "MeshLux"}, {"version", 2}, {"flipZY",scene.flipZY}, {"objects", objects},
                     {"selected", scene.selected}, {"selectedObjects",selectedObjects}, {"camera", values(camera, 9)},
                     {"wireframe", scene.wire}, {"grid", scene.grid}, {"surfaceMode", scene.surfaceMode}};
    const auto bytes = QJsonDocument(root).toJson(QJsonDocument::Compact);
    if(bytes.size() > 512ll * 1024 * 1024)
        throw std::runtime_error("This build supports project files up to 512 MiB");
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        throw std::runtime_error("Could not save project atomically");
}

inline SceneState read(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) throw std::runtime_error("Cannot open project");
    if (file.size() > 512ll * 1024 * 1024)
        throw std::runtime_error("This build supports project files up to 512 MiB");
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(file.readAll(), &error);
    const auto root = document.object();
    if (error.error != QJsonParseError::NoError || root["format"] != "MeshLux" ||
        (root["version"].toInt(-1) != 1 && root["version"].toInt(-1) != 2) || !root["objects"].isArray())
        throw std::runtime_error("Unsupported or damaged MeshLux project");
    SceneState scene;
    if(root["version"].toInt()==2){if(!root["flipZY"].isBool())throw std::runtime_error("Invalid project mesh coordinate setting");scene.flipZY=root["flipZY"].toBool();}
    QSet<QUuid> identities;
    for (const auto& value : root["objects"].toArray()) {
        auto data = value.toObject();
        Object object;
        object.id = QUuid(data["id"].toString());
        if (object.id.isNull() || identities.contains(object.id) ||
            !data["name"].isString() || !data["visible"].isBool())
            throw std::runtime_error("Invalid or duplicate project object identity");
        identities.insert(object.id);
        object.name = data["name"].toString();
        object.visible = data["visible"].toBool();
        if(data.contains("importNotices") && !data["importNotices"].isArray())throw std::runtime_error("Invalid import notices");
        for(const auto& value:data["importNotices"].toArray()) {
            if(!value.isString())throw std::runtime_error("Invalid import notice");
            object.importNotices.append(value.toString());
        }
        float matrix[16];
        floats(data["transform"], matrix, 16);
        // QMatrix4x4's float constructor reads row-major values.
        object.transform = QMatrix4x4(matrix).transposed();
        bool invertible = false;
        object.transform.inverted(&invertible);
        if (!object.transform.isAffine() || !invertible)
            throw std::runtime_error("Invalid project object transform");
        object.mesh = decodeMesh(data["mesh"].toObject());
        if(data.contains("selectedFaces") && !data["selectedFaces"].isArray())
            throw std::runtime_error("Invalid project face selection");
        for(const auto& value:data["selectedFaces"].toArray()) {
            if(object.mesh->triangle_pool().extent()==0) throw std::runtime_error("Project selects a missing face");
            object.selectedFaces.insert(integer(value,object.mesh->triangle_pool().extent()-1));
        }
        scene.objects.push_back(std::move(object));
    }
    double selected = root["selected"].toDouble(-2);
    if (selected < -1 || selected >= double(scene.objects.size()) || std::floor(selected) != selected)
        throw std::runtime_error("Invalid project object selection");
    scene.selected = int(selected);
    if(root.contains("selectedObjects")) {
        if(!root["selectedObjects"].isArray())throw std::runtime_error("Invalid project object selection set");
        for(const auto& value:root["selectedObjects"].toArray()) {
            if(!value.isString())throw std::runtime_error("Invalid selected object identity");
            QUuid id(value.toString());
            auto found=std::find_if(scene.objects.begin(),scene.objects.end(),[&](const Object& object){return object.id==id;});
            if(found==scene.objects.end() || !scene.selectedObjects.insert(int(found-scene.objects.begin())).second)
                throw std::runtime_error("Missing or duplicate selected object identity");
        }
        if((scene.selected<0)!=scene.selectedObjects.empty() ||
           (scene.selected>=0 && !scene.selectedObjects.count(scene.selected)))
            throw std::runtime_error("Inconsistent project primary object selection");
    } else if(scene.selected>=0)scene.selectedObjects.insert(scene.selected);
    float camera[9];
    floats(root["camera"], camera, 9);
    if (camera[2] < .05f || camera[2] > 50.f || std::abs(camera[1]) > 89 || camera[8] <= 0)
        throw std::runtime_error("Invalid project camera");
    scene.yaw = camera[0]; scene.pitch = camera[1]; scene.zoom = camera[2];
    scene.pan = QPointF(camera[3], camera[4]);
    scene.frameCenter = QVector3D(camera[5], camera[6], camera[7]);
    scene.frameExtent = camera[8];
    scene.surfaceMode = root["surfaceMode"].toBool();
    scene.wire = root["wireframe"].toBool();
    scene.grid = root["grid"].toBool(true);
    return scene;
}

inline std::shared_ptr<Mesh> transformedMesh(const Object& object) {
    values(object.transform.constData(),16);
    bool invertible=false;
    object.transform.inverted(&invertible);
    if(!object.transform.isAffine() || !invertible)throw std::runtime_error("Invalid object transform");
    std::shared_ptr<Mesh> output=meshmixer::recovered::copy_mesh(*object.mesh);
    const auto normalMatrix = object.transform.normalMatrix();
    for (unsigned i = 0; i < output->vertex_pool().extent(); ++i) {
        auto& vertex = output->vertex_pool().record(i);
        auto position = object.transform.map(QVector3D(vertex.position[0], vertex.position[1], vertex.position[2]));
        QVector3D normal;
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 3; ++column) normal[row] += normalMatrix(row, column) * vertex.normal[column];
        normal.normalize();
        for (int k = 0; k < 3; ++k) {
            if(!std::isfinite(position[k]) || !std::isfinite(normal[k]))throw std::runtime_error("Transform produced non-finite geometry");
            vertex.position[k] = position[k]; vertex.normal[k] = normal[k];
        }
    }
    if(object.transform.determinant() < 0) {
        for(unsigned i=0;i<output->triangle_pool().extent();++i) {
            auto& triangle=output->triangle_pool().record(i);
            std::swap(triangle.vertices[1], triangle.vertices[2]);
        }
    }
    return output;
}
}

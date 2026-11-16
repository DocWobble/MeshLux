#pragma once
#include "window.hpp"

inline void
exerciseAssembly(const QString &input, const QString &directory,
                 const std::function<void(bool, const char *)> &require) {
  Window window;
  require(window.load(input, false), "Assembly source import failed");
  if (window.objects.size() != 1)
    return;
  window.weldAction->trigger();
  window.objects[0].name = "Assembly source";
  window.objects[0].importNotices = QStringList{"Fixture provenance"};
  window.objects[0].transform.translate(7, -3, 2);
  window.objects[0].transform.rotate(31, 0, 0, 1);
  window.objects[0].transform.scale(1.7f);
  window.setFaceSelection({0});
  const auto source = window.objects[0];
  window.duplicateAction->trigger();
  require(window.objects.size() == 2, "Duplicate did not add an object");
  if (window.objects.size() != 2)
    return;
  const auto duplicateId = window.objects[1].id;
  require(duplicateId != source.id && window.viewport->selected == 1 &&
              window.objects[1].transform == source.transform &&
              window.objects[1].selectedFaces == source.selectedFaces &&
              window.objects[1].importNotices == source.importNotices,
          "Duplicate lost identity, transform, selection or provenance");
  window.undoAction->trigger();
  require(window.objects.size() == 1 && window.objects[0].id == source.id,
          "Duplicate undo lost source identity");
  window.redoAction->trigger();
  require(window.objects.size() == 2 && window.objects[1].id == duplicateId,
          "Duplicate redo generated a different identity");
  window.eraseFacesAction->trigger();
  require(window.objects[0].mesh == source.mesh &&
              window.objects[0].mesh->triangle_pool().state().live_count == 4 &&
              window.objects[1].mesh->triangle_pool().state().live_count == 3,
          "Editing duplicate altered source geometry");
  window.undoAction->trigger();
  window.select(0);
  window.separateAction->trigger();
  require(window.objects.size() == 3, "Separate did not add a region object");
  if (window.objects.size() != 3)
    return;
  auto pieceId = window.objects[1].id;
  require(window.objects[0].id == source.id && pieceId != source.id &&
              pieceId != duplicateId && window.objects[2].id == duplicateId &&
              window.objects[0].mesh->triangle_pool().state().live_count == 3 &&
              window.objects[1].mesh->triangle_pool().state().live_count == 1,
          "Separate lost faces or object relationships");
  require(window.objects[0].transform == source.transform &&
              window.objects[1].transform == source.transform &&
              window.objects[1].selectedFaces.empty() &&
              window.objects[0].selectedFaces.empty(),
          "Separate changed placement or retained stale face IDs");
  require(window.save(directory + "/separated-region.obj"),
          "Separate export failed");
  window.undoAction->trigger();
  require(window.objects.size() == 2 && window.objects[0].mesh == source.mesh &&
              window.objects[0].selectedFaces == source.selectedFaces,
          "Separate undo lost geometry or selection");
  window.redoAction->trigger();
  require(window.objects.size() == 3 && window.objects[1].id == pieceId,
          "Separate redo changed piece identity");
  window.objects[2].visible = false;
  require(window.saveProject(directory + "/assembly.meshlux", false),
          "Assembly save failed");
  Window reopened;
  require(reopened.openProject(directory + "/assembly.meshlux", false),
          "Assembly reopen failed");
  require(reopened.objects.size() == 3 && reopened.objects[0].id == source.id &&
              reopened.objects[1].id == pieceId &&
              reopened.objects[2].id == duplicateId &&
              !reopened.objects[2].visible &&
              reopened.objects[1].transform == source.transform,
          "Assembly persistence lost scene relationships");
  window.undoAction->trigger(); // Return to pre-separation geometry.
  window.select(0);
  auto combined = meshmixer::recovered::combine_meshes(
      {source.mesh.get(), source.mesh.get()});
  window.objects[0].mesh = std::shared_ptr<Mesh>(std::move(combined));
  window.objects[0].selectedFaces.clear();
  window.refresh(0);
  auto before = window.objects[0].mesh;
  auto count = window.objects.size();
  window.separateShellsAction->trigger();
  require(window.objects.size() == count + 1 &&
              window.objects[0].mesh->triangle_pool().state().live_count == 4 &&
              window.objects[1].mesh->triangle_pool().state().live_count == 4,
          "Separate shells lost disconnected geometry");
  auto shellId = window.objects[1].id;
  window.undoAction->trigger();
  require(window.objects.size() == count && window.objects[0].mesh == before,
          "Separate shells undo failed");
  window.redoAction->trigger();
  require(window.objects[1].id == shellId,
          "Separate shells redo changed identity");
  window.select(0);
  auto history = window.history.size();
  window.separateShellsAction->trigger();
  require(window.history.size() == history,
          "Single shell separation created spurious history");
  window.allFacesAction->trigger();
  require(!window.separateAction->isEnabled(),
          "Whole-object selection offered partial separation");
}

inline void
exerciseMultiObject(const QString &input, const QString &directory,
                    const std::function<void(bool, const char *)> &require) {
  Window window;
  for (int i = 0; i < 3; ++i) {
    require(window.load(input, false), "Multi-object source import failed");
    window.weldAction->trigger();
  }
  if (window.objects.size() != 3)
    return;
  window.objects[0].name = "Left part";
  window.objects[0].transform.translate(-2, 0, 0);
  window.objects[2].name = "Right part";
  window.objects[2].transform.translate(2, 0, 0);
  window.objects[2].transform.rotate(31, 0, 1, 0);
  window.objects[2].transform.scale(-1.2f, 1.1f, .9f);
  window.objects[2].mesh->vertex_pool().record(0).normal = {1, 0, 0};
  auto transformed = scene_io::transformedMesh(window.objects[2]);
  const auto &normal = transformed->vertex_pool().record(0).normal;
  const double angle = 31 * 3.14159265358979323846 / 180;
  require(std::abs(normal[0] + std::cos(angle)) < 1e-6 &&
              std::abs(normal[1]) < 1e-6 &&
              std::abs(normal[2] - std::sin(angle)) < 1e-6,
          "Nonuniform reflected transform produced incorrect vertex normal");
  const auto originals = window.objects;
  window.refresh(0);
  window.show();
  window.viewport->home();
  QApplication::processEvents();
  window.viewport->repaint();
  auto clickObject = [&](int object, Qt::KeyboardModifiers modifiers) {
    QPointF position;
    bool found = false;
    for (auto face = window.viewport->faces.rbegin();
         face != window.viewport->faces.rend(); ++face)
      if (face->object == object) {
        for (auto point : face->polygon)
          position += point;
        position /= face->polygon.size();
        found = true;
        break;
      }
    require(found, "Rendered selection target missing");
    if (!found)
      return;
    QMouseEvent press(QEvent::MouseButtonPress, position, Qt::LeftButton,
                      Qt::LeftButton, modifiers);
    QMouseEvent release(QEvent::MouseButtonRelease, position, Qt::LeftButton,
                        Qt::NoButton, modifiers);
    QApplication::sendEvent(window.viewport, &press);
    QApplication::sendEvent(window.viewport, &release);
  };
  clickObject(0, Qt::NoModifier);
  clickObject(2, Qt::ShiftModifier);
  require(window.viewport->selectedObjects == std::set<int>{0, 2} &&
              window.list->selectedItems().size() == 2,
          "Viewport shift-click did not synchronize multi-selection");
  clickObject(0, Qt::ShiftModifier);
  require(window.viewport->selectedObjects == std::set<int>{2},
          "Viewport shift-click did not deselect");
  clickObject(0, Qt::ShiftModifier);
  require(window.combineAction->isEnabled() &&
              !window.transformAction->isEnabled() &&
              !window.separateAction->isEnabled(),
          "Multi-object tool availability is inconsistent");
  auto center = window.list->visualItemRect(window.list->item(1)).center();
  QMouseEvent press(QEvent::MouseButtonPress, QPointF(center), Qt::LeftButton,
                    Qt::LeftButton, Qt::ControlModifier);
  QMouseEvent release(QEvent::MouseButtonRelease, QPointF(center),
                      Qt::LeftButton, Qt::NoButton, Qt::ControlModifier);
  QApplication::sendEvent(window.list->viewport(), &press);
  QApplication::sendEvent(window.list->viewport(), &release);
  require(window.viewport->selectedObjects == std::set<int>{0, 1, 2},
          "Browser Ctrl-click did not extend selection");
  window.selectObjects({0, 2}, 2);
  require(window.saveProject(directory + "/multi-selection.meshlux", false),
          "Multi-selection save failed");
  Window reopened;
  require(reopened.openProject(directory + "/multi-selection.meshlux", false) &&
              reopened.viewport->selectedObjects == std::set<int>{0, 2} &&
              reopened.viewport->selected == 2,
          "Project lost multi-selection or primary object");
  QFile project(directory + "/multi-selection.meshlux");
  project.open(QIODevice::ReadOnly);
  auto root = QJsonDocument::fromJson(project.readAll()).object();
  project.close();
  auto legacy = root;
  legacy.remove("selectedObjects");
  auto writeVariant = [&](const QJsonObject &data, const QString &name) {
    QFile file(directory + "/" + name);
    file.open(QIODevice::WriteOnly);
    file.write(QJsonDocument(data).toJson());
    return file.fileName();
  };
  auto legacyPath = writeVariant(legacy, "legacy-selection.meshlux");
  auto old = scene_io::read(legacyPath);
  require(old.selectedObjects == std::set<int>{2} && old.selected == 2,
          "Legacy project primary selection was not restored");
  auto selectedId = originals[0].id.toString(QUuid::WithoutBraces);
  for (const auto &invalid :
       std::vector<QJsonValue>{QJsonArray{selectedId, selectedId},
                               QJsonArray{QUuid::createUuid().toString()},
                               QJsonArray{selectedId}, QJsonValue("invalid")}) {
    auto corrupt = root;
    corrupt["selectedObjects"] = invalid;
    auto path = writeVariant(corrupt, "invalid-selection.meshlux");
    auto before = reopened.state();
    auto history = reopened.history.size();
    require(!reopened.openProject(path, false) &&
                reopened.objects.size() == before.objects.size() &&
                reopened.objects[0].id == before.objects[0].id &&
                reopened.viewport->selectedObjects == before.selectedObjects &&
                reopened.history.size() == history,
            "Invalid project selection altered the current document");
  }
  require(window.save(directory + "/selected-assembly.stl") &&
              window.save(directory + "/selected-assembly.obj"),
          "Multi-object export failed");
  Window obj;
  require(obj.load(directory + "/selected-assembly.obj", false) &&
              obj.objects.size() == 2,
          "Selected OBJ export lost object boundaries");
  window.combineAction->trigger();
  require(window.objects.size() == 2 &&
              window.objects[0].id == originals[0].id &&
              window.objects[1].id == originals[1].id &&
              window.objects[1].mesh == originals[1].mesh &&
              window.objects[1].transform == originals[1].transform,
          "Combine altered unrelated object or lost destination identity");
  require(window.objects[0].transform.isIdentity() &&
              window.objects[0].mesh->triangle_pool().state().live_count == 8 &&
              window.viewport->selectedObjects == std::set<int>{0},
          "Combine did not bake geometry or update selection");
  require(window.save(directory + "/combined.stl"), "Combined export failed");
  QFile before(directory + "/selected-assembly.stl"),
      after(directory + "/combined.stl");
  before.open(QIODevice::ReadOnly);
  after.open(QIODevice::ReadOnly);
  require(before.readAll() == after.readAll(),
          "Combine changed world-space exported geometry");
  window.undoAction->trigger();
  require(window.objects.size() == 3 &&
              window.viewport->selectedObjects == std::set<int>{0, 2} &&
              window.viewport->selected == 2 &&
              window.objects[2].transform == originals[2].transform,
          "Combine undo lost source state or selection");
  window.redoAction->trigger();
  require(window.objects.size() == 2 && window.objects[0].id == originals[0].id,
          "Combine redo failed");
  window.separateShellsAction->trigger();
  require(window.objects.size() == 3 &&
              window.objects[0].mesh->triangle_pool().state().live_count == 4 &&
              window.objects[1].mesh->triangle_pool().state().live_count == 4,
          "Combined geometry could not continue into shell separation");
  window.selectObjects({0, 2}, 2);
  window.duplicateAction->trigger();
  require(window.objects.size() == 5 &&
              window.viewport->selectedObjects.size() == 2,
          "Multi-object duplication failed");
  auto copies = window.viewport->selectedObjects;
  window.deleteAction->trigger();
  require(window.objects.size() == 3,
          "Multi-object delete lost unrelated objects");
  window.undoAction->trigger();
  require(window.objects.size() == 5 &&
              window.viewport->selectedObjects == copies,
          "Multi-object delete undo lost selection");
  window.redoAction->trigger();
  require(window.objects.size() == 3, "Multi-object delete redo failed");
}

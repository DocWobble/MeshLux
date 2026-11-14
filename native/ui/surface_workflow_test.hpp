#pragma once
#include "window.hpp"

inline void
exerciseSurfaceEditing(const QString &input, const QString &directory,
                       const std::function<void(bool, const char *)> &require) {
  Window window;
  require(window.load(input, false), "Surface workflow import failed");
  if (window.objects.empty())
    return;
  auto original = window.objects[0].mesh;
  auto identity = window.objects[0].id;
  window.weldAction->trigger();
  require(window.objects[0].mesh->vertex_pool().state().live_count == 4,
          "GUI exact weld did not connect tetrahedron");
  window.undoAction->trigger();
  require(window.objects[0].mesh == original, "Weld undo lost original mesh");
  window.redoAction->trigger();
  window.sphereAction->trigger();
  auto otherMesh = window.objects[1].mesh;
  window.list->item(1)->setCheckState(Qt::Unchecked);
  window.select(0);
  window.surfaceAction->setChecked(true);
  window.viewport->home();
  window.show();
  QApplication::processEvents();
  window.viewport->repaint();
  require(!window.viewport->faces.empty(),
          "No rendered faces available for selection");
  if (window.viewport->faces.empty())
    return;
  auto polygon = window.viewport->faces.back().polygon;
  QPointF point = (polygon[0] + polygon[1] + polygon[2]) / 3.;
  auto click = [&](Qt::KeyboardModifiers modifiers) {
    QMouseEvent press(QEvent::MouseButtonPress, point, Qt::LeftButton,
                      Qt::LeftButton, modifiers);
    QApplication::sendEvent(window.viewport, &press);
    QMouseEvent release(QEvent::MouseButtonRelease, point, Qt::LeftButton,
                        Qt::NoButton, modifiers);
    QApplication::sendEvent(window.viewport, &release);
  };
  click(Qt::NoModifier);
  require(window.objects[0].selectedFaces.size() == 1,
          "Viewport face click did not select one face");
  click(Qt::ShiftModifier);
  require(window.objects[0].selectedFaces.empty(),
          "Shift-click did not subtract a face");
  QMouseEvent doubleClick(QEvent::MouseButtonDblClick, point, Qt::LeftButton,
                          Qt::LeftButton, Qt::NoModifier);
  QApplication::sendEvent(window.viewport, &doubleClick);
  require(window.objects[0].selectedFaces.size() == 4,
          "Double-click did not select welded component");
  auto before = scene_io::encodeMesh(*window.objects[0].mesh);
  auto historySize = window.history.size();
  auto scheduleDialog = [&](double strength, bool accept,
                            bool expectRejected = false) {
    QTimer::singleShot(0, [&, strength, accept, expectRejected] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      if (!dialog)
        qFatal("Smooth dialog did not open");
      auto *amount = dialog->findChild<QDoubleSpinBox *>("smoothStrength");
      auto *iterations = dialog->findChild<QSpinBox *>("smoothIterations");
      if (!amount || !iterations)
        qFatal("Smooth parameters missing");
      iterations->setValue(1);
      amount->setValue(strength);
      auto buttons = dialog->findChild<QDialogButtonBox *>();
      if (expectRejected)
        require(!buttons->button(QDialogButtonBox::Ok)->isEnabled(),
                "Collapsed preview could be accepted");
      if (accept)
        dialog->accept();
      else
        dialog->reject();
    });
  };
  scheduleDialog(.1, false);
  window.smoothAction->trigger();
  require(scene_io::encodeMesh(*window.objects[0].mesh) == before,
          "Smooth Cancel changed geometry");
  require(window.history.size() == historySize,
          "Smooth Cancel changed undo history");
  scheduleDialog(.75, false, true);
  window.smoothAction->trigger();
  require(scene_io::encodeMesh(*window.objects[0].mesh) == before,
          "Rejected preview changed geometry");
  scheduleDialog(.1, true);
  window.smoothAction->trigger();
  require(scene_io::encodeMesh(*window.objects[0].mesh) != before,
          "Accepted smoothing had no geometric effect");
  require(window.objects[0].id == identity &&
              window.objects[1].mesh == otherMesh,
          "Local editing changed object identity or another mesh");
  auto smoothed = scene_io::encodeMesh(*window.objects[0].mesh);
  window.undoAction->trigger();
  require(scene_io::encodeMesh(*window.objects[0].mesh) == before,
          "Geometry undo changed original snapshot");
  window.redoAction->trigger();
  require(scene_io::encodeMesh(*window.objects[0].mesh) == smoothed,
          "Geometry redo failed");
  window.setFaceSelection({0});
  window.eraseFacesAction->trigger();
  require(window.objects[0].mesh->triangle_pool().state().live_count == 3 &&
              window.objects[0].mesh->boundary_edge_ids().size() == 3,
          "GUI erase did not create an editable opening");
  window.undoAction->trigger();
  require(window.objects[0].mesh->boundary_edge_ids().empty(),
          "Erase undo did not restore closed topology");
  require(window.objects[0].selectedFaces ==
              meshmixer::recovered::FaceSelection{0},
          "Undo lost face selection");
  require(window.saveProject(directory + "/surface-edited.meshlux", false),
          "Edited project save failed");
  require(window.save(directory + "/surface-edited.stl"),
          "Edited mesh export failed");
  Window reopened;
  require(reopened.openProject(directory + "/surface-edited.meshlux", false),
          "Edited project reopen failed");
  if (reopened.objects.empty())
    return;
  require(reopened.objects[0].id == identity &&
              reopened.objects[0].selectedFaces ==
                  meshmixer::recovered::FaceSelection{0} &&
              reopened.viewport->surfaceMode,
          "Project lost surface selection or mode");
  require(scene_io::encodeMesh(*reopened.objects[0].mesh) == smoothed,
          "Project persistence changed edited geometry");
  QFile project(directory + "/surface-edited.meshlux");
  project.open(QIODevice::ReadOnly);
  auto legacyRoot = QJsonDocument::fromJson(project.readAll()).object();
  legacyRoot.remove("surfaceMode");
  auto legacyObjects = legacyRoot["objects"].toArray();
  for (int i = 0; i < legacyObjects.size(); ++i) {
    auto object = legacyObjects[i].toObject();
    object.remove("selectedFaces");
    legacyObjects[i] = object;
  }
  legacyRoot["objects"] = legacyObjects;
  QFile legacy(directory + "/legacy-v1.meshlux");
  legacy.open(QIODevice::WriteOnly);
  legacy.write(QJsonDocument(legacyRoot).toJson());
  legacy.close();
  require(reopened.openProject(legacy.fileName(), false),
          "Earlier version-1 project could not reopen");
  require(reopened.objects[0].selectedFaces.empty() &&
              !reopened.viewport->surfaceMode,
          "Earlier project did not use empty-selection defaults");
  window.viewport->repaint();
  require(window.grab().save(directory + "/surface-workspace.png"),
          "Surface workspace screenshot failed");
}

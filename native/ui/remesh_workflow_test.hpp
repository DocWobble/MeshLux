#pragma once
#include "window.hpp"
inline void
exerciseRemeshing(const QString &directory,
                  const std::function<void(bool, const char *)> &require) {
  Window window;
  auto mesh = std::make_shared<Mesh>();
  for (const auto &p : std::vector<std::array<float, 3>>{
           {0, 0, 0}, {4, 0, 0}, {4, 4, 0}, {0, 4, 0}})
    mesh->append_vertex(p.data());
  mesh->append_triangle(0, 1, 2);
  mesh->append_triangle(0, 2, 3);
  window.objects.push_back({"Remesh patch", mesh});
  window.refresh(0);
  window.allFacesAction->trigger();
  auto selection = window.objects[0].selectedFaces;
  auto identity = window.objects[0].id;
  auto history = window.history.size();
  auto run = [&](bool accept) {
    QTimer automation;
    unsigned ticks = 0;
    QTimer::singleShot(0, [&] {
      auto dialog = window.activeToolDialog;
      if (!dialog)
        qFatal("Remesh dialog did not open");
      dialog->findChild<QDoubleSpinBox *>("remeshEdge")->setValue(1);
      dialog->findChild<QSpinBox *>("remeshIterations")->setValue(3);
      dialog->findChild<QPushButton *>("remeshPreview")->click();
      automation.start(10);
    });
    QObject::connect(&automation, &QTimer::timeout, [&] {
      auto dialog = window.activeToolDialog;
      if (dialog && dialog->findChild<QDialogButtonBox *>()
                        ->button(QDialogButtonBox::Ok)
                        ->isEnabled()) {
        automation.stop();
        if (accept)
          dialog->accept();
        else
          dialog->reject();
      } else if (++ticks > 2000)
        qFatal("Remesh preview did not complete");
    });
    window.remeshAction->trigger();
  };
  QTimer unchanged;
  QTimer::singleShot(0, [&] {
    auto dialog = window.activeToolDialog;
    dialog->findChild<QDoubleSpinBox *>("remeshEdge")->setValue(100);
    dialog->findChild<QDoubleSpinBox *>("remeshSmoothing")->setValue(0);
    dialog->findChild<QPushButton *>("remeshPreview")->click();
    unchanged.start(10);
  });
  unsigned unchangedTicks = 0;
  QObject::connect(&unchanged, &QTimer::timeout, [&] {
    auto dialog = window.activeToolDialog;
    if (dialog->findChild<QPushButton *>("remeshPreview")->isEnabled()) {
      require(!dialog->findChild<QDialogButtonBox *>()
                   ->button(QDialogButtonBox::Ok)
                   ->isEnabled(),
              "Unchanged remesh offered a geometry commit");
      unchanged.stop();
      dialog->reject();
    } else if (++unchangedTicks > 2000)
      qFatal("Unchanged remesh did not finish");
  });
  window.remeshAction->trigger();
  require(window.objects[0].mesh == mesh && window.history.size() == history,
          "Unchanged remesh created history or changed geometry");
  run(false);
  require(window.objects[0].mesh == mesh &&
              window.objects[0].selectedFaces == selection &&
              window.history.size() == history,
          "Cancelled remesh changed geometry, selection or history");
  run(true);
  auto edited = window.objects[0].mesh;
  require(edited != mesh && edited->triangle_pool().state().live_count > 2 &&
              window.objects[0].id == identity,
          "Accepted remesh did not change geometry or lost identity");
  require(window.save(directory + "/gui-remeshed.stl") &&
              window.saveProject(directory + "/gui-remeshed.meshlux", false),
          "Remesh output did not save or export");
  Window reopened;
  require(reopened.openProject(directory + "/gui-remeshed.meshlux", false) &&
              scene_io::encodeMesh(*reopened.objects[0].mesh) ==
                  scene_io::encodeMesh(*edited),
          "Remesh project reopen changed geometry");
  window.undoAction->trigger();
  require(window.objects[0].mesh == mesh &&
              window.objects[0].selectedFaces == selection,
          "Remesh undo lost geometry or selection");
  window.redoAction->trigger();
  require(window.objects[0].mesh == edited, "Remesh redo lost edited geometry");
}

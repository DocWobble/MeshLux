#pragma once
#include "window.hpp"
inline void
exerciseBooleans(const QString &directory,
                 const std::function<void(bool, const char *)> &require) {
  QFile fixture(directory + "/boolean-cube.obj");
  fixture.open(QIODevice::WriteOnly);
  fixture.write(
      "o Cube\nv 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nv 0 0 1\nv 1 0 1\nv 1 1 "
      "1\nv 0 1 1\nf 1 3 2\nf 1 4 3\nf 5 6 7\nf 5 7 8\nf 1 2 6\nf 1 6 5\nf 2 3 "
      "7\nf 2 7 6\nf 3 4 8\nf 3 8 7\nf 4 1 5\nf 4 5 8\n");
  fixture.close();
  Window window;
  for (unsigned i = 0; i < 3; ++i)
    require(window.load(fixture.fileName(), false),
            "Boolean GUI fixture import failed");
  if (window.objects.size() != 3)
    return;
  window.objects[0].name = "A";
  window.objects[1].name = "B";
  window.objects[1].transform.translate(.5, 0, 0);
  window.objects[2].name = "Unrelated";
  window.objects[2].visible = false;
  window.objects[2].transform.translate(0, 3, 0);
  window.refresh(0);
  window.selectObjects({0, 1}, 1);
  const auto original = window.state();
  const auto unrelated = window.objects[2];
  auto run = [&](QAction *action, bool accept, bool immediateCancel = false,
                 bool expectFailure = false) {
    QTimer automation;
    unsigned ticks = 0;
    QTimer::singleShot(0, [&] {
      auto dialog = window.activeToolDialog;
      if (!dialog)
        qFatal("Boolean dialog did not open");
      dialog->findChild<QDoubleSpinBox *>("booleanEdge")->setValue(.25);
      dialog->findChild<QDoubleSpinBox *>("booleanTolerance")->setValue(.001);
      dialog->findChild<QPushButton *>("booleanPreview")->click();
      if (immediateCancel)
        dialog->reject();
      else
        automation.start(10);
    });
    QObject::connect(&automation, &QTimer::timeout, [&] {
      auto dialog = window.activeToolDialog;
      auto buttons = dialog->findChild<QDialogButtonBox *>();
      if (buttons->button(QDialogButtonBox::Ok)->isEnabled()) {
        require(!window.combineAction->isEnabled(),
                "Boolean preview re-enabled document edits");
        automation.stop();
        if (accept)
          dialog->accept();
        else
          dialog->reject();
      } else if (dialog->findChild<QPushButton *>("booleanPreview")
                     ->isEnabled()) {
        qCritical() << dialog->findChild<QLabel *>("booleanStatus")->text();
        require(expectFailure, "Boolean GUI preview failed");
        automation.stop();
        dialog->reject();
      } else if (++ticks > 3000)
        qFatal("Boolean preview did not complete");
    });
    action->trigger();
  };
  auto history = window.history.size();
  run(window.unionAction, false, true);
  require(window.objects.size() == 3 &&
              window.objects[0].mesh == original.objects[0].mesh &&
              window.history.size() == history,
          "Cancelled Boolean computation changed the scene");
  run(window.unionAction, false);
  require(window.objects.size() == 3 &&
              window.objects[0].mesh == original.objects[0].mesh &&
              window.history.size() == history &&
              window.viewport->selectedObjects == original.selectedObjects,
          "Cancelled Boolean preview changed state or history");
  unsigned operation = 0;
  for (auto action : {window.unionAction, window.intersectionAction,
                      window.differenceAction}) {
    window.applyState(original);
    run(action, true);
    require(window.objects.size() == 2,
            "Boolean commit did not replace two operands");
    if (window.objects.size() != 2)
      return;
    auto result = window.objects[0].mesh;
    auto report = meshmixer::recovered::inspect_mesh(*result);
    double expected = operation == 0 ? 1.5 : .5;
    require(report.volume_reliable &&
                std::abs(report.signed_volume - expected) < .02,
            "Boolean GUI geometry failed volume or topology");
    require(
        window.objects[0].id == original.objects[0].id &&
            window.objects[0].transform.isIdentity() &&
            window.objects[1].id == unrelated.id &&
            window.objects[1].mesh == unrelated.mesh &&
            !window.objects[1].visible &&
            window.objects[1].transform == unrelated.transform,
        "Boolean commit altered unrelated state or lost destination identity");
    QString path = directory + QString("/boolean-%1.meshlux").arg(operation);
    require(
        window.saveProject(path, false) &&
            window.save(directory + QString("/boolean-%1.stl").arg(operation)),
        "Boolean save/export failed");
    Window reopened;
    require(reopened.openProject(path, false) &&
                scene_io::encodeMesh(*reopened.objects[0].mesh) ==
                    scene_io::encodeMesh(*result),
            "Boolean project reopen changed geometry");
    window.undoAction->trigger();
    require(window.objects.size() == 3 &&
                window.objects[0].mesh == original.objects[0].mesh &&
                window.objects[1].transform == original.objects[1].transform &&
                window.viewport->selectedObjects == original.selectedObjects,
            "Boolean undo lost geometry, transforms or selection");
    window.redoAction->trigger();
    require(window.objects.size() == 2 && window.objects[0].mesh == result,
            "Boolean redo lost result");
    ++operation;
  }
  window.applyState(original);
  auto damaged = meshmixer::recovered::copy_mesh(*window.objects[0].mesh);
  const auto f = damaged->triangle_pool().record(0).vertices;
  damaged->append_triangle(f[0], f[1], f[2]);
  window.objects[0].mesh = std::shared_ptr<Mesh>(std::move(damaged));
  auto damagedSource = window.objects[0].mesh;
  auto beforeFailure = window.history.size();
  run(window.unionAction, true, false, true);
  require(window.objects.size() == 3 &&
              window.objects[0].mesh == damagedSource &&
              window.history.size() == beforeFailure &&
              window.viewport->selectedObjects == original.selectedObjects,
          "Failed Boolean preview changed operands or history");
}

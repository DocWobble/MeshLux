#pragma once
#include "window.hpp"
inline void
exerciseSolid(const QString &directory,
              const std::function<void(bool, const char *)> &require) {
  using namespace meshmixer::recovered;
  Window window;
  require(window.load(directory + "/boolean-cube.obj", false),
          "Solid fixture import failed");
  require(window.load(directory + "/boolean-cube.obj", false),
          "Unrelated solid fixture import failed");
  if (window.objects.size() != 2)
    return;
  window.objects[0].mesh =
      std::shared_ptr<Mesh>(copy_mesh(*window.objects[0].mesh, {4, 5}));
  window.objects[0].transform.translate(3, 0, 0);
  window.objects[0].transform.scale(2);
  window.objects[1].visible = false;
  window.refresh(0);
  window.selectObjects({0}, 0);
  const auto original = window.state();
  require(window.saveProject(directory + "/solid-intermediate.meshlux"),
          "Solid intermediate save failed");
  auto run = [&](bool accept, bool immediateCancel = false,
                 bool invalidate = false, double worldOffset = 0) {
    QTimer automation;
    unsigned ticks = 0;
    QTimer::singleShot(0, [&] {
      auto dialog = window.activeToolDialog;
      if (!dialog)
        qFatal("Make Solid dialog did not open");
      dialog->findChild<QSpinBox *>("solidAccuracy")->setValue(16);
      dialog->findChild<QSpinBox *>("solidDensity")->setValue(16);
      dialog->findChild<QDoubleSpinBox *>("solidOffset")->setValue(worldOffset);
      dialog->findChild<QPushButton *>("solidUpdate")->click();
      if (immediateCancel)
        dialog->reject();
      else
        automation.start(10);
    });
    QObject::connect(&automation, &QTimer::timeout, [&] {
      auto dialog = window.activeToolDialog;
      auto buttons = dialog->findChild<QDialogButtonBox *>();
      if (buttons->button(QDialogButtonBox::Ok)->isEnabled()) {
        automation.stop();
        require(!window.solidAction->isEnabled(),
                "Solid preview re-enabled editing");
        if (invalidate) {
          dialog->findChild<QDoubleSpinBox *>("solidOffset")->setValue(.1);
          require(!buttons->button(QDialogButtonBox::Ok)->isEnabled() &&
                      window.objects[0].mesh == original.objects[0].mesh,
                  "Solid parameter change retained stale preview");
          dialog->reject();
        } else if (accept)
          dialog->accept();
        else
          dialog->reject();
      } else if (dialog->findChild<QPushButton *>("solidUpdate")->isEnabled()) {
        qCritical() << dialog->findChild<QLabel *>("solidStatus")->text();
        require(false, "Solid preview computation failed");
        automation.stop();
        dialog->reject();
      } else if (++ticks > 3000)
        qFatal("Make Solid preview did not complete");
    });
    window.solidAction->trigger();
  };
  const auto history = window.history.size();
  run(false, true);
  run(false);
  run(false, false, true);
  require(window.objects[0].mesh == original.objects[0].mesh &&
              window.history.size() == history,
          "Solid cancel changed source/history");
  run(true);
  auto solid = window.objects[0].mesh;
  auto report = inspect_mesh(*solid);
  require(report.volume_reliable && report.signed_volume > 6 &&
              report.signed_volume < 8.2,
          "GUI solid result has incorrect geometry");
  require(window.objects[0].id == original.objects[0].id &&
              window.objects[0].transform.isIdentity() &&
              window.objects[1].mesh == original.objects[1].mesh &&
              !window.objects[1].visible,
          "Solid commit changed identity, transforms or unrelated state");
  require(report.minimum[0] > 2.9 && report.maximum[0] < 5.1,
          "Solid world-space dimensions or position changed");
  require(window.saveProject(directory + "/solid-project.meshlux"),
          "Solid project save failed");
  require(window.save(directory + "/solid-gui.stl"),
          "Solid geometry export failed");
  window.undoAction->trigger();
  require(window.objects[0].mesh == original.objects[0].mesh,
          "Solid undo did not restore source");
  window.redoAction->trigger();
  require(window.objects[0].mesh == solid, "Solid redo did not restore result");
  Window reopened;
  require(reopened.load(directory + "/solid-project.meshlux", false),
          "Solid project reopen failed");
  require(reopened.objects.size() == 2 &&
              inspect_mesh(*reopened.objects[0].mesh).volume_reliable,
          "Reopened solid is not editable geometry");
  require(window.openProject(directory + "/solid-intermediate.meshlux", false),
          "Earlier damaged project could not be reopened");
  require(inspect_mesh(*window.objects[0].mesh).boundary_count > 0,
          "Intermediate geometry was overwritten by Make Solid");
  run(true, false, false, .1);
  require(inspect_mesh(*window.objects[0].mesh).signed_volume >
              report.signed_volume,
          "Revisiting the intermediate did not produce a different solid");
  require(window.saveProject(directory + "/solid-variant.meshlux"),
          "Alternative solid project save failed");
  window.show();
  window.viewport->home();
  window.viewport->repaint();
  require(window.grab().save(directory + "/make-solid.png"),
          "Make Solid workspace capture failed");
}

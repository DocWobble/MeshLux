#pragma once
#include "window.hpp"
#include <QComboBox>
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
                 bool invalidate = false, double worldOffset = 0,
                 bool fast = false, bool blocky = false, bool sharp = false,
                 double thickness = 0) {
    QTimer automation;
    unsigned ticks = 0;
    QTimer::singleShot(0, [&] {
      auto dialog = window.activeToolDialog;
      if (!dialog)
        qFatal("Make Solid dialog did not open");
      auto type = dialog->findChild<QComboBox *>("solidType");
      require(type && type->currentText() == "Fast",
              "Make Solid default is not Fast");
      type->setCurrentIndex(sharp ? 3 : blocky ? 2 : fast ? 0 : 1);
      require(dialog->findChild<QDoubleSpinBox *>("solidOffset")->isEnabled() ==
                  (!fast && !blocky && !sharp),
              "Solid Type did not control Accurate-only offset");
      require(dialog->findChild<QSpinBox *>("solidDensity")->isEnabled() ==
                  !blocky,
              "Blocky enabled an unused Mesh Density parameter");
      dialog->findChild<QSpinBox *>("solidAccuracy")->setValue(sharp ? 13 : 16);
      dialog->findChild<QSpinBox *>("solidDensity")->setValue(sharp ? 9 : 16);
      dialog->findChild<QDoubleSpinBox *>("solidOffset")->setValue(worldOffset);
      require(
          dialog->findChild<QDoubleSpinBox *>("solidThickness")->isEnabled() ==
              (!fast && !blocky && !sharp),
          "Solid Type did not control Accurate-only thickness");
      dialog->findChild<QDoubleSpinBox *>("solidThickness")
          ->setValue(thickness);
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
          if (sharp)
            dialog->findChild<QSpinBox *>("solidDensity")->setValue(10);
          else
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
  run(false, true, false, 0, false, false, true);
  run(false, false, false, 0, false, false, true);
  run(false, false, true, 0, false, false, true);
  run(false);
  run(false, false, false, 0, true);
  run(false, false, false, 0, false, true);
  run(false, false, true);
  require(window.objects[0].mesh == original.objects[0].mesh &&
              window.history.size() == history,
          "Solid cancel changed source/history");
  run(true, false, false, 0, false, false, true);
  require(window.objects.size() == 3,
          "Solid Accept did not create a new object");
  auto solid = window.objects.back().mesh;
  auto report = inspect_mesh(*solid);
  require(report.volume_reliable && report.signed_volume > 6 &&
              report.signed_volume < 8.2,
          "GUI solid result has incorrect geometry");
  require(window.objects[0].id == original.objects[0].id &&
              window.objects[0].mesh == original.objects[0].mesh &&
              window.objects[0].transform == original.objects[0].transform &&
              !window.objects[0].visible &&
              window.objects.back().id != original.objects[0].id &&
              window.objects.back().transform.isIdentity() &&
              window.objects[1].mesh == original.objects[1].mesh &&
              !window.objects[1].visible && window.viewport->selected == 2,
          "Solid commit did not preserve/hide source and select a new result");
  require(report.minimum[0] > 2.9 && report.maximum[0] < 5.1,
          "Solid world-space dimensions or position changed");
  require(window.saveProject(directory + "/solid-project.meshlux"),
          "Solid project save failed");
  require(window.save(directory + "/solid-gui.stl"),
          "Solid geometry export failed");
  window.undoAction->trigger();
  require(window.objects.size() == 2 &&
              window.objects[0].mesh == original.objects[0].mesh &&
              window.objects[0].visible == original.objects[0].visible,
          "Solid undo did not restore source");
  window.redoAction->trigger();
  require(window.objects.size() == 3 && window.objects.back().mesh == solid &&
              !window.objects[0].visible,
          "Solid redo did not restore result");
  Window reopened;
  require(reopened.load(directory + "/solid-project.meshlux", false),
          "Solid project reopen failed");
  require(reopened.objects.size() == 3 && !reopened.objects[0].visible &&
              inspect_mesh(*reopened.objects.back().mesh).volume_reliable &&
              inspect_mesh(*reopened.objects[0].mesh).boundary_count > 0,
          "Reopened solid is not editable geometry");
  require(window.openProject(directory + "/solid-intermediate.meshlux", false),
          "Earlier damaged project could not be reopened");
  require(inspect_mesh(*window.objects[0].mesh).boundary_count > 0,
          "Intermediate geometry was overwritten by Make Solid");
  run(true, false, false, .1);
  require(inspect_mesh(*window.objects.back().mesh).signed_volume >
              report.signed_volume,
          "Revisiting the intermediate did not produce a different solid");
  require(window.saveProject(directory + "/solid-variant.meshlux"),
          "Alternative solid project save failed");
  require(window.openProject(directory + "/solid-intermediate.meshlux", false),
          "Thickness intermediate reopen failed");
  run(true, false, false, 0, false, false, false, 3);
  require(inspect_mesh(*window.objects.back().mesh).volume_reliable &&
              inspect_mesh(*window.objects.back().mesh).signed_volume > 9,
          "GUI Min Thickness did not change actual geometry");
  require(window.saveProject(directory + "/solid-thickness.meshlux"),
          "Thickness project save failed");
  require(window.save(directory + "/solid-thickness.stl"),
          "Thickness geometry export failed");
  window.show();
  window.viewport->home();
  window.viewport->repaint();
  require(window.grab().save(directory + "/make-solid.png"),
          "Make Solid workspace capture failed");
}

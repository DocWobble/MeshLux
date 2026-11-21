#pragma once
#include "window.hpp"
#include <QComboBox>
#include <QJsonDocument>
#include <QJsonObject>
#include <sstream>
inline int runSolidAssetWorkflow(QApplication &app, Window &window,
                                 const QString &input,
                                 const QString &directory) {
  QDir().mkpath(directory);
  window.show();
  QTimer::singleShot(0, &window, [&] {
    try {
      auto check = [](bool ok, const char *message) {
        if (!ok)
          throw std::runtime_error(message);
      };
      check(window.load(input, false), "Primary import failed");
      check(window.load(input, false), "Secondary import failed");
      check(window.objects.size() == 2,
            "Asset scene requires two imported objects");
      window.objects[1].visible = false;
      window.refresh(0);
      window.selectObjects({0}, 0);
      auto source = window.objects[0].mesh;
      auto unrelated = window.objects[1].mesh;
      auto geometry = [](const auto &mesh) {
        std::ostringstream output(std::ios::binary);
        meshmixer::recovered::write_binary_stl(output, {mesh.get()});
        return output.str();
      };
      const auto sourceGeometry = geometry(source);
      const auto unrelatedGeometry = geometry(unrelated);
      check(window.saveProject(directory + "/intermediate.meshlux"),
            "Intermediate save failed");
      auto run = [&](int mode, bool accept, double offset, bool revise) {
        QString error;
        QTimer polling;
        unsigned ticks = 0;
        bool revised = false;
        QTimer::singleShot(0, [&] {
          auto *dialog = window.activeToolDialog;
          dialog->findChild<QComboBox *>("solidType")->setCurrentIndex(mode);
          dialog->findChild<QSpinBox *>("solidAccuracy")->setValue(64);
          dialog->findChild<QSpinBox *>("solidDensity")->setValue(32);
          dialog->findChild<QDoubleSpinBox *>("solidOffset")->setValue(offset);
          if (mode != 0 || accept || revise)
            dialog->findChild<QPushButton *>("solidUpdate")->click();
          polling.start(20);
        });
        QObject::connect(&polling, &QTimer::timeout, [&] {
          auto *dialog = window.activeToolDialog;
          auto *buttons = dialog->findChild<QDialogButtonBox *>();
          auto *update = dialog->findChild<QPushButton *>("solidUpdate");
          if (buttons->button(QDialogButtonBox::Ok)->isEnabled()) {
            if (revise && !revised) {
              revised = true;
              dialog->findChild<QSpinBox *>("solidDensity")->setValue(40);
              if (buttons->button(QDialogButtonBox::Ok)->isEnabled()) {
                error = "Changed parameters left stale preview acceptable";
                polling.stop();
                dialog->reject();
                return;
              }
              update->click();
              return;
            }
            polling.stop();
            if (accept)
              dialog->accept();
            else
              dialog->reject();
          } else if (update->isEnabled() || ++ticks > 15000) {
            error = dialog->findChild<QLabel *>("solidStatus")->text();
            if (error.isEmpty())
              error = "Make Solid did not finish";
            polling.stop();
            dialog->reject();
          }
        });
        window.solidAction->trigger();
        if (!error.isEmpty())
          throw std::runtime_error(error.toStdString());
        check(geometry(source) == sourceGeometry &&
                  geometry(unrelated) == unrelatedGeometry,
              "Make Solid changed original or unrelated surface geometry");
      };
      auto history = window.history.size();
      run(0, false, 0, false);
      check(window.objects.size() == 2 && window.objects[0].mesh == source &&
                window.history.size() == history,
            "Cancelled preview changed source/history");
      run(3, true, 0, true);
      check(window.objects.size() == 3 && !window.objects[0].visible &&
                window.objects[0].mesh == source &&
                window.objects[1].mesh == unrelated,
            "Accept changed source or unrelated object");
      auto accepted = window.objects.back().mesh;
      check(meshmixer::recovered::inspect_mesh(*accepted).volume_reliable,
            "Accepted solid has invalid geometry");
      check(window.saveProject(directory + "/solid.meshlux"),
            "Solid project save failed");
      check(window.save(directory + "/solid.stl"), "Solid export failed");
      window.undoAction->trigger();
      check(window.objects.size() == 2 && window.objects[0].mesh == source,
            "Undo did not restore source scene");
      window.redoAction->trigger();
      check(window.objects.size() == 3 &&
                window.objects.back().mesh == accepted,
            "Redo did not restore accepted geometry");
      check(window.openProject(directory + "/solid.meshlux", false),
            "Saved solid reopen failed");
      check(window.save(directory + "/reopened.stl"),
            "Reopened solid export failed");
      QFile before(directory + "/solid.stl"),
          after(directory + "/reopened.stl");
      check(before.open(QIODevice::ReadOnly) &&
                after.open(QIODevice::ReadOnly) &&
                before.readAll() == after.readAll(),
            "Reopening changed exported geometry");
      check(window.openProject(directory + "/intermediate.meshlux", false),
            "Intermediate reopen failed");
      window.selectObjects({0}, 0);
      run(1, true, .2, false);
      check(window.saveProject(directory + "/variant.meshlux"),
            "Variant save failed");
      check(window.save(directory + "/variant.stl"), "Variant export failed");
      window.viewport->home();
      window.grab().save(directory + "/workspace.png");
      QFile receipt(directory + "/workflow.json");
      check(receipt.open(QIODevice::WriteOnly), "Workflow receipt failed");
      receipt.write(QJsonDocument(QJsonObject{{"passed", true},
                                              {"input", input},
                                              {"solid", "solid.stl"},
                                              {"variant", "variant.stl"},
                                              {"reopened_identical", true}})
                        .toJson());
      app.exit(0);
    } catch (const std::exception &error) {
      qCritical() << error.what();
      app.exit(1);
    }
  });
  return app.exec();
}

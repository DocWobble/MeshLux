#pragma once
#include "window.hpp"

inline void adjustAssetTransform(Window &window, double translation,
                                 double scale) {
  QTimer::singleShot(0, [&window, translation, scale] {
    auto dialog = window.activeToolDialog;
    if (!dialog)
      qFatal("Asset workflow Transform did not open");
    auto controls = dialog->findChildren<QDoubleSpinBox *>();
    if (controls.size() != 7)
      qFatal("Asset transform controls missing");
    controls[0]->setValue(translation);
    controls[6]->setValue(scale);
    dialog->accept();
  });
  window.transformAction->trigger();
}
inline void repairAssetOpenings(Window &window) {
  window.select(0);
  window.inspectAction->trigger();
  while (window.inspector->report.boundary_count) {
    std::size_t index = window.inspector->report.findings.size();
    for (std::size_t i = 0; i < window.inspector->report.findings.size(); ++i) {
      const auto &finding = window.inspector->report.findings[i];
      if (finding.kind == meshmixer::recovered::FindingKind::Boundary &&
          finding.closed) {
        index = i;
        break;
      }
    }
    if (index == window.inspector->report.findings.size())
      throw std::runtime_error("Asset has an ambiguous boundary");
    auto previous = window.inspector->report.boundary_count;
    window.inspector->page = index / InspectorPanel::pageSize;
    window.inspector->renderPage();
    window.inspector->findings->setCurrentRow(index % InspectorPanel::pageSize);
    QTimer::singleShot(0, [&window] {
      auto dialog = window.activeToolDialog;
      if (!dialog)
        qFatal("Asset repair dialog missing");
      auto buttons = dialog->findChild<QDialogButtonBox *>();
      if (buttons->button(QDialogButtonBox::Ok)->isEnabled())
        dialog->accept();
      else
        dialog->reject();
    });
    window.inspector->fillButton->click();
    if (window.inspector->report.boundary_count >= previous)
      throw std::runtime_error("Asset planar repair was rejected");
  }
  if (!window.inspector->report.volume_reliable)
    throw std::runtime_error("Asset still has unresolved topology findings");
}
inline int runAssetWorkflow(QApplication &app, const QString &input,
                            const QString &directory) {
  Window window;
  window.show();
  QDir().mkpath(directory);
  int result = 0;
  QTimer::singleShot(100, &window, [&] {
    auto check = [](bool value, const char *message) {
      if (!value)
        throw std::runtime_error(message);
    };
    try {
      QFile sourceFile(input);
      check(sourceFile.open(QIODevice::ReadOnly), "Asset input cannot open");
      auto inputHash = QCryptographicHash::hash(sourceFile.readAll(),
                                                QCryptographicHash::Sha256)
                           .toHex();
      check(window.load(input, false) && !window.objects.empty(),
            "Asset import failed");
      auto original = window.objects[0].mesh;
      auto identity = window.objects[0].id;
      auto before = meshmixer::recovered::inspect_mesh(*original);
      check(original->triangle_pool().state().live_count > 100,
            "Asset workflow needs a substantive polygon mesh");
      auto extent = before.maximum[0] - before.minimum[0];
      window.sphereAction->trigger();
      adjustAssetTransform(window, before.maximum[0] + extent * .6,
                           std::max(extent / 200., .0001));
      auto other = window.objects.back().mesh;
      auto otherTransform = window.objects.back().transform;
      window.select(0);
      window.inspectAction->trigger();
      std::size_t largest = 0, count = 0;
      for (std::size_t i = 0; i < window.inspector->report.findings.size();
           ++i) {
        const auto &finding = window.inspector->report.findings[i];
        if (finding.kind == meshmixer::recovered::FindingKind::Component &&
            finding.faces.size() > count) {
          largest = i;
          count = finding.faces.size();
        }
      }
      check(count > 0, "Asset has no face component");
      window.inspector->page = largest / InspectorPanel::pageSize;
      window.inspector->renderPage();
      window.inspector->findings->setCurrentRow(largest %
                                                InspectorPanel::pageSize);
      check(window.objects[0].selectedFaces.size() == count,
            "Asset finding selection failed");
      check(window.saveProject(directory + "/intermediate.meshlux", false),
            "Asset intermediate save failed");
      QTimer::singleShot(0, [&window] {
        auto dialog = window.activeToolDialog;
        if (!dialog)
          qFatal("Asset smoothing dialog missing");
        dialog->findChild<QSpinBox *>("smoothIterations")->setValue(1);
        dialog->findChild<QDoubleSpinBox *>("smoothStrength")->setValue(.02);
        auto buttons = dialog->findChild<QDialogButtonBox *>();
        if (buttons->button(QDialogButtonBox::Ok)->isEnabled())
          dialog->accept();
        else
          dialog->reject();
      });
      window.smoothAction->trigger();
      check(window.objects[0].mesh != original,
            "Asset smoothing preview was rejected or produced no movement");
      auto edited = window.objects[0].mesh;
      window.undoAction->trigger();
      check(window.objects[0].mesh == original, "Asset geometry undo failed");
      window.redoAction->trigger();
      check(window.objects[0].mesh == edited, "Asset geometry redo failed");
      repairAssetOpenings(window);
      edited = window.objects[0].mesh;
      check(window.objects[0].id == identity &&
                window.objects.back().mesh == other &&
                window.objects.back().transform == otherTransform,
            "Asset editing changed identity or secondary part");
      check(window.saveProject(directory + "/edited.meshlux", false),
            "Edited asset project save failed");
      check(window.save(directory + "/edited.obj"), "Asset OBJ export failed");
      check(window.save(directory + "/edited.stl"),
            "Asset binary STL export failed");
      check(window.save(directory + "/edited-ascii.stl", true),
            "Asset ASCII STL export failed");
      Window reopened;
      check(reopened.openProject(directory + "/edited.meshlux", false),
            "Edited asset could not reopen");
      check(reopened.objects[0].id == identity &&
                scene_io::encodeMesh(*reopened.objects[0].mesh) ==
                    scene_io::encodeMesh(*edited),
            "Asset persistence changed identity or geometry");
      Window obj;
      check(obj.load(directory + "/edited.obj", false),
            "Exported OBJ could not reopen");
      check(obj.save(directory + "/obj-reimport.stl"),
            "Reimported asset could not export");
      QFile a(directory + "/edited.stl"), b(directory + "/obj-reimport.stl");
      a.open(QIODevice::ReadOnly);
      b.open(QIODevice::ReadOnly);
      check(a.readAll() == b.readAll(),
            "OBJ interchange changed edited facets or colors");
      Window variant;
      check(variant.openProject(directory + "/intermediate.meshlux", false),
            "Earlier asset version could not reopen");
      check(variant.objects[0].id == identity,
            "Earlier asset lost object identity");
      variant.select(0);
      adjustAssetTransform(variant, extent * .1, 1.1);
      repairAssetOpenings(variant);
      check(variant.saveProject(directory + "/variant.meshlux", false) &&
                variant.save(directory + "/variant.stl"),
            "Asset alternate design failed to persist");
      window.refreshInspection();
      window.viewport->home();
      window.viewport->repaint();
      check(window.grab().save(directory + "/workspace.png"),
            "Asset workspace capture failed");
      auto after = meshmixer::recovered::inspect_mesh(*edited);
      QJsonObject receipt{
          {"input", input},
          {"input_sha256", QString(inputHash)},
          {"vertices", int(original->vertex_pool().state().live_count)},
          {"triangles", int(original->triangle_pool().state().live_count)},
          {"components", int(before.components)},
          {"boundaries", int(before.boundary_count)},
          {"boundaries_after", int(after.boundary_count)},
          {"triangles_after", int(edited->triangle_pool().state().live_count)},
          {"selected_component_faces", int(count)},
          {"smooth_strength", .02},
          {"smooth_iterations", 1},
          {"area_before", before.surface_area},
          {"area_after", after.surface_area},
          {"object_count", int(window.objects.size())},
          {"obj_reimport_facets_equal", true},
          {"project_reopen_equal", true},
          {"earlier_version_revisited", true},
          {"scope", "Native asset workflow. Original Meshmixer workflow "
                    "comparison and complete acceptance remain pending."}};
      QFile receiptFile(directory + "/asset-workflow.json");
      check(receiptFile.open(QIODevice::WriteOnly),
            "Asset receipt cannot write");
      receiptFile.write(QJsonDocument(receipt).toJson());
      qInfo().noquote() << QJsonDocument(receipt).toJson();
    } catch (const std::exception &error) {
      qCritical() << error.what();
      result = 1;
    }
    app.exit(result);
  });
  return app.exec();
}

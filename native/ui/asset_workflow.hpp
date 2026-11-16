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
      reopened.select(0);
      reopened.duplicateAction->trigger();
      check(reopened.objects.size() == 3 && reopened.objects[0].id == identity,
            "Asset duplication changed source identity");
      auto copyIdentity = reopened.objects[1].id;
      meshmixer::recovered::FaceSelection cap;
      for (unsigned face = original->triangle_pool().state().live_count;
           face < edited->triangle_pool().extent(); ++face)
        if (scene_io::live(
                edited->triangle_pool().record(face).reference_count))
          cap.insert(face);
      check(cap.size() == 100,
            "Asset repair cap differs from expected triangulation");
      reopened.setFaceSelection(cap);
      reopened.separateAction->trigger();
      check(reopened.objects.size() == 4 &&
                reopened.objects[1].id == copyIdentity &&
                reopened.objects[1].mesh->triangle_pool().state().live_count ==
                    10996 &&
                reopened.objects[2].mesh->triangle_pool().state().live_count ==
                    100,
            "Asset separation lost base or cap faces");
      auto capIdentity = reopened.objects[2].id;
      check(scene_io::encodeMesh(*reopened.objects[0].mesh) ==
                scene_io::encodeMesh(*edited),
            "Splitting the duplicate changed the repaired source");
      check(reopened.save(directory + "/separated-cap.obj"),
            "Asset cap export failed");
      reopened.undoAction->trigger();
      check(reopened.objects.size() == 3 &&
                reopened.objects[1].mesh->triangle_pool().state().live_count ==
                    11096,
            "Asset separation undo failed");
      reopened.redoAction->trigger();
      check(reopened.objects.size() == 4 &&
                reopened.objects[2].id == capIdentity,
            "Asset separation redo changed cap identity");
      reopened.select(0);
      reopened.list->item(0)->setCheckState(Qt::Unchecked);
      check(reopened.saveProject(directory + "/separated.meshlux", false),
            "Separated asset save failed");
      Window separation;
      check(separation.openProject(directory + "/separated.meshlux", false) &&
                separation.objects.size() == 4 &&
                separation.objects[0].id == identity &&
                !separation.objects[0].visible &&
                separation.objects[1].id == copyIdentity &&
                separation.objects[2].id == capIdentity,
            "Separated asset project lost identities or visibility");
      Window assembly;
      check(assembly.openProject(directory + "/edited.meshlux", false),
            "Assembly source could not reopen");
      assembly.selectObjects({0, 1}, 0);
      check(assembly.saveProject(directory + "/assembly-selected.meshlux",
                                 false) &&
                assembly.save(directory + "/assembly-selected.stl"),
            "Selected assembly could not save or export");
      assembly.combineAction->trigger();
      check(assembly.objects.size() == 1 &&
                assembly.objects[0].id == identity &&
                assembly.objects[0].mesh->triangle_pool().state().live_count ==
                    edited->triangle_pool().state().live_count +
                        other->triangle_pool().state().live_count,
            "Asset combine lost mesh geometry or destination identity");
      assembly.refreshInspection();
      check(assembly.inspector->report.components == 2 &&
                assembly.inspector->report.boundary_count == 0,
            "Combined asset shell topology differs");
      auto combinedFaces =
          assembly.objects[0].mesh->triangle_pool().state().live_count;
      check(assembly.save(directory + "/combined-assembly.stl") &&
                assembly.save(directory + "/combined-assembly.obj") &&
                assembly.saveProject(directory + "/combined-assembly.meshlux",
                                     false),
            "Combined asset export or persistence failed");
      QFile selectedExport(directory + "/assembly-selected.stl"),
          combinedExport(directory + "/combined-assembly.stl");
      selectedExport.open(QIODevice::ReadOnly);
      combinedExport.open(QIODevice::ReadOnly);
      check(selectedExport.readAll() == combinedExport.readAll(),
            "Asset combine changed world-space facets");
      assembly.separateShellsAction->trigger();
      check(assembly.objects.size() == 2,
            "Combined asset could not separate into editable shells");
      assembly.undoAction->trigger();
      check(assembly.objects.size() == 1,
            "Combined asset shell-separation undo failed");
      assembly.undoAction->trigger();
      check(assembly.objects.size() == 2 &&
                assembly.viewport->selectedObjects == std::set<int>{0, 1} &&
                assembly.objects[1].transform == otherTransform,
            "Asset combine undo lost placement or multi-selection");
      assembly.redoAction->trigger();
      check(assembly.objects.size() == 1, "Asset combine redo failed");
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
          {"duplicate_and_cap_separation", true},
          {"combined_assembly_faces", int(combinedFaces)},
          {"combined_assembly_shells", 2},
          {"combined_export_facets_equal", true},
          {"separated_cap_faces", int(cap.size())},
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

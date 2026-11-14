#pragma once
#include "window.hpp"

inline void
exerciseInspection(const QString &input, const QString &directory,
                   const std::function<void(bool, const char *)> &require) {
  Window window;
  require(window.load(input, false), "Inspection workflow import failed");
  if (window.objects.empty())
    return;
  window.inspectAction->trigger();
  require(window.inspector->current &&
              window.inspector->report.boundary_count == 4,
          "Inspector did not describe unwelded import topology");
  window.inspector->weldButton->click();
  require(window.inspector->report.boundary_count == 0 &&
              window.inspector->report.volume_reliable,
          "Inspector weld did not update topology findings");
  window.sphereAction->trigger();
  auto other = window.objects[1].mesh;
  window.list->item(1)->setCheckState(Qt::Unchecked);
  window.select(0);
  window.checkpoint();
  window.objects[0].transform.translate(10, 0, 0);
  window.objects[0].transform.scale(2);
  window.updateProperties();
  window.refreshInspection();
  require(window.inspector->report.minimum[0] == 10 &&
              window.inspector->report.maximum[0] == 12 &&
              std::abs(window.inspector->report.signed_volume - 8. / 6) < 1e-12,
          "Inspector scene metrics ignored transform");
  window.setFaceSelection({0});
  window.eraseFacesAction->trigger();
  require(!window.inspector->current &&
              !window.inspector->fillButton->isEnabled(),
          "Stale inspection allowed repair");
  window.refreshInspection();
  require(window.inspector->report.boundary_count == 1 &&
              !window.inspector->report.volume_reliable,
          "Inspector did not find erased opening");
  int row = -1;
  for (unsigned i = 0; i < window.inspector->report.findings.size(); ++i)
    if (window.inspector->report.findings[i].kind ==
        meshmixer::recovered::FindingKind::Boundary) {
      row = i;
      break;
    }
  require(row >= 0, "Opening row missing");
  if (row < 0)
    return;
  window.inspector->findings->setCurrentRow(row);
  require(window.objects[0].selectedFaces.size() == 3 &&
              window.inspector->fillButton->isEnabled(),
          "Inspector did not associate opening with adjacent faces");
  require(window.saveProject(directory + "/damaged-project.meshlux", false),
          "Damaged intermediate project save failed");
  auto source = window.objects[0].mesh;
  auto history = window.history.size();
  auto schedule = [&](bool accept) {
    QTimer::singleShot(0, [&, accept] {
      auto dialog = window.activeToolDialog;
      if (!dialog || !dialog->findChild<QLineEdit *>("fillTolerance"))
        qFatal("Opening repair dialog missing");
      require(window.objects[0].mesh->triangle_pool().state().live_count == 4,
              "Repair preview did not add geometry");
      float beforeYaw = window.viewport->yaw;
      QPointF start(150, 150), end(180, 165);
      QMouseEvent press(QEvent::MouseButtonPress, start, Qt::LeftButton,
                        Qt::LeftButton, Qt::NoModifier);
      QMouseEvent move(QEvent::MouseMove, end, Qt::NoButton, Qt::LeftButton,
                       Qt::NoModifier);
      QMouseEvent release(QEvent::MouseButtonRelease, end, Qt::LeftButton,
                          Qt::NoButton, Qt::NoModifier);
      QApplication::sendEvent(window.viewport, &press);
      QApplication::sendEvent(window.viewport, &move);
      QApplication::sendEvent(window.viewport, &release);
      require(window.viewport->yaw != beforeYaw,
              "Preview dialog blocked viewport orbit");
      require(!window.eraseFacesAction->isEnabled() &&
                  !window.list->isEnabled(),
              "Preview allowed conflicting document edits");
      if (accept)
        dialog->accept();
      else {
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QApplication::sendEvent(window.viewport, &escape);
      }
    });
  };
  schedule(false);
  window.inspector->fillButton->click();
  require(window.objects[0].mesh == source && window.history.size() == history,
          "Repair Cancel changed source or history");
  schedule(true);
  window.inspector->fillButton->click();
  require(window.objects[0].mesh->boundary_edge_ids().empty() &&
              window.objects[1].mesh == other,
          "Accepted repair failed or changed unrelated object");
  require(window.inspector->current &&
              window.inspector->report.volume_reliable &&
              std::abs(window.inspector->report.signed_volume - 8. / 6) < 1e-12,
          "Inspector did not report repaired geometry");
  window.undoAction->trigger();
  require(window.objects[0].mesh == source && !window.inspector->current,
          "Repair undo lost original topology");
  window.redoAction->trigger();
  window.refreshInspection();
  require(window.inspector->report.boundary_count == 0,
          "Repair redo did not restore closure");
  require(window.saveProject(directory + "/repaired-project.meshlux", false),
          "Repaired project save failed");
  require(window.save(directory + "/repaired.stl"),
          "Repaired geometry export failed");
  Window reopened;
  require(reopened.openProject(directory + "/repaired-project.meshlux", false),
          "Repaired project reopen failed");
  reopened.refreshInspection();
  require(reopened.inspector->report.volume_reliable &&
              reopened.inspector->report.boundary_count == 0,
          "Saved repair did not preserve topology");
  require(reopened.openProject(directory + "/damaged-project.meshlux", false),
          "Earlier damaged project could not reopen");
  reopened.refreshInspection();
  require(reopened.inspector->report.boundary_count == 1,
          "Repair overwrote intermediate project geometry");
  require(window.counts->text().contains("2212 triangles"),
          "Scene statistics became stale after repair history");
  window.show();
  QApplication::processEvents();
  window.viewport->home();
  window.viewport->repaint();
  require(window.grab().save(directory + "/inspector-workspace.png"),
          "Inspector workspace screenshot failed");
}

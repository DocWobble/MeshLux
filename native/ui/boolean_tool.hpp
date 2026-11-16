#pragma once
#include "window.hpp"
#include <atomic>
#include <future>
inline void
Window::booleanDialog(meshmixer::recovered::BooleanOperation operation) {
  using namespace meshmixer::recovered;
  if (activeToolDialog || viewport->selectedObjects.size() != 2)
    return;
  const auto originals = objects;
  const auto selection = viewport->selectedObjects;
  const int first = *selection.begin(), second = *selection.rbegin(),
            primary = viewport->selected;
  QString name = operation == BooleanOperation::Union          ? "Union"
                 : operation == BooleanOperation::Intersection ? "Intersection"
                                                               : "Difference";
  QDialog dialog(this);
  dialog.setWindowTitle("Boolean " + name);
  auto layout = new QFormLayout(&dialog);
  auto operands =
      new QLabel(originals[first].name +
                 (operation == BooleanOperation::Difference ? " − " : " / ") +
                 originals[second].name);
  operands->setTextFormat(Qt::PlainText);
  operands->setWordWrap(true);
  layout->addRow(operands);
  auto edge = new QDoubleSpinBox;
  edge->setObjectName("booleanEdge");
  edge->setDecimals(6);
  edge->setRange(.000001, 1e9);
  edge->setValue(std::max(.000001, double(viewport->frameExtent) / 20));
  layout->addRow("Open-mesh target edge length", edge);
  auto tolerance = new QDoubleSpinBox;
  tolerance->setObjectName("booleanTolerance");
  tolerance->setDecimals(8);
  tolerance->setRange(.00000001, 1e6);
  tolerance->setValue(edge->value() * .001);
  layout->addRow("Open-mesh join tolerance", tolerance);
  auto preview = new QPushButton("Preview");
  preview->setObjectName("booleanPreview");
  layout->addRow(preview);
  auto message = new QLabel(
      "Operands follow object-browser order. Closed meshes preserve their "
      "surfaces; these settings control open-mesh approximation.");
  message->setObjectName("booleanStatus");
  message->setTextFormat(Qt::PlainText);
  message->setWordWrap(true);
  layout->addRow(message);
  auto buttons =
      new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  layout->addRow(buttons);
  buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  std::future<std::unique_ptr<Mesh>> task;
  auto cancelled = std::make_shared<std::atomic<bool>>(false);
  std::vector<Object> edited;
  QTimer poll;
  auto restore = [&] {
    objects = originals;
    viewport->selected = primary;
    viewport->selectedObjects = selection;
    viewport->update();
  };
  auto invalidate = [&] {
    restore();
    edited.clear();
    buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
  };
  connect(edge, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog,
          [&](double) { invalidate(); });
  connect(tolerance, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog,
          [&](double) { invalidate(); });
  connect(preview, &QPushButton::clicked, &dialog, [&] {
    if (task.valid())
      return;
    invalidate();
    edge->setEnabled(false);
    tolerance->setEnabled(false);
    preview->setEnabled(false);
    message->setText("Computing Boolean…");
    BooleanOptions options;
    options.maximum_edge_length = edge->value();
    options.tolerance = tolerance->value();
    options.cancelled = [cancelled] { return cancelled->load(); };
    auto a = originals[first], b = originals[second];
    try {
      task = std::async(std::launch::async, [a, b, operation, options] {
        auto first = scene_io::transformedMesh(a),
             second = scene_io::transformedMesh(b);
        return mesh_boolean(*first, *second, operation, options);
      });
      poll.start(20);
    } catch (const std::exception &error) {
      edge->setEnabled(true);
      tolerance->setEnabled(true);
      preview->setEnabled(true);
      message->setText(error.what());
    }
  });
  connect(&poll, &QTimer::timeout, &dialog, [&] {
    if (!task.valid() ||
        task.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
      return;
    poll.stop();
    edge->setEnabled(true);
    tolerance->setEnabled(true);
    preview->setEnabled(true);
    try {
      auto mesh = task.get();
      Object result = originals[first];
      result.mesh = std::shared_ptr<Mesh>(std::move(mesh));
      result.transform.setToIdentity();
      result.name = name + " (" + originals[first].name + ", " +
                    originals[second].name + ")";
      result.selectedFaces.clear();
      result.visible = originals[first].visible || originals[second].visible;
      for (const auto &notice : originals[second].importNotices)
        if (!result.importNotices.contains(notice))
          result.importNotices.append(notice);
      edited = originals;
      edited.erase(edited.begin() + second);
      edited.erase(edited.begin() + first);
      edited.insert(edited.begin() + first, std::move(result));
      objects = edited;
      viewport->selected = first;
      viewport->selectedObjects = {first};
      viewport->update();
      message->setText(
          QString("%1 vertices, %2 triangles")
              .arg(objects[first].mesh->vertex_pool().state().live_count)
              .arg(objects[first].mesh->triangle_pool().state().live_count));
      buttons->button(QDialogButtonBox::Ok)->setEnabled(true);
    } catch (const std::exception &error) {
      restore();
      message->setText(error.what());
    }
  });
  bool accepted = runToolDialog(dialog) == QDialog::Accepted;
  cancelled->store(true);
  poll.stop();
  if (task.valid()) {
    try {
      task.get();
    } catch (const std::exception &) {
    }
  }
  restore();
  if (accepted && !edited.empty()) {
    checkpoint();
    objects = std::move(edited);
    refresh(first);
  } else {
    refresh(primary);
    selectObjects(selection, primary);
  }
  updateProperties();
  viewport->update();
}

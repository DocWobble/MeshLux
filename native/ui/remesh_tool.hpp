#pragma once
#include "remesh.hpp"
#include "window.hpp"
#include <atomic>
#include <future>
inline void Window::remeshDialog() {
  const int index = viewport->selected;
  if (activeToolDialog || index < 0 || viewport->selectedObjects.size() != 1 ||
      objects[index].selectedFaces.empty())
    return;
  auto original = objects[index].mesh;
  auto selection = objects[index].selectedFaces;
  QDialog dialog(this);
  dialog.setWindowTitle("Remesh selected region");
  auto layout = new QFormLayout(&dialog);
  auto edge = new QDoubleSpinBox;
  edge->setObjectName("remeshEdge");
  edge->setDecimals(6);
  edge->setRange(.000001, 1e9);
  double area = 0;
  for (auto face : selection) {
    const auto &f = original->triangle_pool().record(face);
    QVector3D p[3];
    for (unsigned k = 0; k < 3; ++k) {
      const auto &v = original->vertex_pool().record(f.vertices[k]).position;
      p[k] = QVector3D(v[0], v[1], v[2]);
    }
    area += .5 * QVector3D::crossProduct(p[1] - p[0], p[2] - p[0]).length();
  }
  edge->setValue(std::max(.000001, std::sqrt(area / selection.size())));
  layout->addRow("Target maximum edge length", edge);
  auto iterations = new QSpinBox;
  iterations->setObjectName("remeshIterations");
  iterations->setRange(1, 100);
  iterations->setValue(5);
  layout->addRow("Iterations", iterations);
  auto smoothing = new QDoubleSpinBox;
  smoothing->setObjectName("remeshSmoothing");
  smoothing->setDecimals(6);
  smoothing->setRange(0, 1e9);
  smoothing->setValue(.01 * edge->value() * edge->value());
  layout->addRow("Smoothing alpha (length²)", smoothing);
  auto preview = new QPushButton("Preview");
  preview->setObjectName("remeshPreview");
  layout->addRow(preview);
  auto message = new QLabel("Borders and feature curves are fixed.");
  message->setWordWrap(true);
  message->setTextFormat(Qt::PlainText);
  layout->addRow(message);
  auto buttons =
      new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  layout->addRow(buttons);
  buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  std::future<meshmixer::recovered::RemeshResult> task;
  auto cancelled = std::make_shared<std::atomic<bool>>(false);
  std::shared_ptr<Mesh> edited;
  meshmixer::recovered::FaceSelection editedSelection;
  QTimer poll;
  auto restore = [&] {
    objects[index].mesh = original;
    objects[index].selectedFaces = selection;
    viewport->update();
  };
  auto invalidate = [&] {
    restore();
    edited.reset();
    buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
  };
  connect(edge, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog,
          [&](double) { invalidate(); });
  connect(iterations, qOverload<int>(&QSpinBox::valueChanged), &dialog,
          [&](int) { invalidate(); });
  connect(smoothing, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog,
          [&](double) { invalidate(); });
  connect(preview, &QPushButton::clicked, &dialog, [&] {
    if (task.valid())
      return;
    invalidate();
    edge->setEnabled(false);
    iterations->setEnabled(false);
    smoothing->setEnabled(false);
    preview->setEnabled(false);
    message->setText("Remeshing…");
    cancelled->store(false);
    meshmixer::recovered::RemeshOptions options;
    options.maximum_edge_length = edge->value();
    options.iterations = iterations->value();
    options.smoothing_alpha = smoothing->value();
    options.cancelled = [cancelled] { return cancelled->load(); };
    try {
      task = std::async(std::launch::async, [original, selection, options] {
        return meshmixer::recovered::remesh_region(*original, selection,
                                                   options);
      });
      poll.start(20);
    } catch (const std::exception &error) {
      edge->setEnabled(true);
      iterations->setEnabled(true);
      smoothing->setEnabled(true);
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
    iterations->setEnabled(true);
    smoothing->setEnabled(true);
    preview->setEnabled(true);
    try {
      auto result = task.get();
      if (!result.splits && !result.collapses && !result.flips &&
          !result.moved) {
        restore();
        message->setText("No geometry changed under the current constraints.");
        return;
      }
      edited = std::shared_ptr<Mesh>(std::move(result.mesh));
      editedSelection = std::move(result.region);
      objects[index].mesh = edited;
      objects[index].selectedFaces = editedSelection;
      viewport->update();
      message->setText(QString("%1 splits, %2 collapses, %3 flips")
                           .arg(result.splits)
                           .arg(result.collapses)
                           .arg(result.flips));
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
  if (accepted && edited) {
    checkpoint();
    objects[index].mesh = edited;
    objects[index].selectedFaces = std::move(editedSelection);
  }
  updateProperties();
  viewport->update();
}

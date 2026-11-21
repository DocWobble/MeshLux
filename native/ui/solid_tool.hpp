#pragma once
#include "solid.hpp"
#include "window.hpp"
#include <QComboBox>
#include <atomic>
#include <future>
inline void Window::solidDialog() {
  using namespace meshmixer::recovered;
  int index = viewport->selected;
  if (activeToolDialog || index < 0 || viewport->selectedObjects.size() != 1)
    return;
  const auto original = objects[index];
  QDialog dialog(this);
  dialog.setWindowTitle("Make Solid");
  auto layout = new QFormLayout(&dialog);
  auto type = new QComboBox;
  type->setObjectName("solidType");
  type->addItem("Fast");
  type->addItem("Accurate");
  type->addItem("Blocky");
  type->addItem("Sharp Edge Preserve");
  layout->addRow("Solid Type", type);
  auto accuracy = new QSpinBox;
  accuracy->setObjectName("solidAccuracy");
  accuracy->setRange(8, 128);
  accuracy->setValue(128);
  layout->addRow("Solid Accuracy", accuracy);
  auto density = new QSpinBox;
  density->setObjectName("solidDensity");
  density->setRange(8, 128);
  density->setValue(128);
  layout->addRow("Mesh Density", density);
  auto offset = new QDoubleSpinBox;
  offset->setObjectName("solidOffset");
  offset->setDecimals(6);
  offset->setRange(-1e6, 1e6);
  offset->setEnabled(false);
  layout->addRow("Offset Distance", offset);
  auto thickness = new QDoubleSpinBox;
  thickness->setObjectName("solidThickness");
  thickness->setDecimals(6);
  thickness->setRange(0, 1e6);
  thickness->setEnabled(false);
  layout->addRow("Min Thickness", thickness);
  auto update = new QPushButton("Update");
  update->setObjectName("solidUpdate");
  layout->addRow(update);
  auto message =
      new QLabel("Create a watertight mesh from the selected object. Positive "
                 "offset expands; negative offset contracts.");
  message->setWordWrap(true);
  message->setTextFormat(Qt::PlainText);
  message->setObjectName("solidStatus");
  layout->addRow(message);
  auto buttons =
      new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText("Accept");
  buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
  layout->addRow(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  std::future<std::unique_ptr<Mesh>> task;
  auto cancelled = std::make_shared<std::atomic<bool>>(false);
  std::shared_ptr<Mesh> edited;
  QTimer poll;
  auto restore = [&] {
    objects[index] = original;
    viewport->update();
  };
  auto invalidate = [&] {
    restore();
    edited.reset();
    buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
  };
  connect(accuracy, qOverload<int>(&QSpinBox::valueChanged), &dialog,
          [&](int) { invalidate(); });
  connect(density, qOverload<int>(&QSpinBox::valueChanged), &dialog,
          [&](int) { invalidate(); });
  connect(offset, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog,
          [&](double) { invalidate(); });
  connect(thickness, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog,
          [&](double) { invalidate(); });
  connect(type, qOverload<int>(&QComboBox::currentIndexChanged), &dialog,
          [&](int mode) {
            invalidate();
            offset->setEnabled(mode == 1);
            thickness->setEnabled(mode == 1);
            density->setEnabled(mode != 2);
          });
  auto controls = [&](bool enabled) {
    type->setEnabled(enabled);
    accuracy->setEnabled(enabled);
    density->setEnabled(enabled && type->currentIndex() != 2);
    offset->setEnabled(enabled && type->currentIndex() == 1);
    thickness->setEnabled(enabled && type->currentIndex() == 1);
    update->setEnabled(enabled);
  };
  connect(update, &QPushButton::clicked, &dialog, [&] {
    if (task.valid())
      return;
    invalidate();
    controls(false);
    message->setText("Computing solid…");
    SolidOptions options;
    options.solid_type = type->currentIndex() == 0   ? SolidType::Fast
                         : type->currentIndex() == 1 ? SolidType::Accurate
                         : type->currentIndex() == 2 ? SolidType::Blocky
                                                     : SolidType::Sharp;
    options.solid_accuracy = accuracy->value();
    options.mesh_density = density->value();
    options.offset_distance = type->currentIndex() == 1 ? offset->value() : 0;
    options.minimum_thickness =
        type->currentIndex() == 1 ? thickness->value() : 0;
    options.cancelled = [cancelled] { return cancelled->load(); };
    try {
      task = std::async(std::launch::async, [original, options] {
        auto source = scene_io::transformedMesh(original);
        return make_solid(*source, options);
      });
      poll.start(20);
    } catch (const std::exception &error) {
      controls(true);
      message->setText(error.what());
    }
  });
  connect(&poll, &QTimer::timeout, &dialog, [&] {
    if (!task.valid() ||
        task.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
      return;
    poll.stop();
    controls(true);
    try {
      edited = std::shared_ptr<Mesh>(task.get());
      objects[index].mesh = edited;
      objects[index].transform.setToIdentity();
      objects[index].selectedFaces.clear();
      viewport->update();
      message->setText(QString("%1 vertices, %2 triangles")
                           .arg(edited->vertex_pool().state().live_count)
                           .arg(edited->triangle_pool().state().live_count));
      buttons->button(QDialogButtonBox::Ok)->setEnabled(true);
    } catch (const std::exception &error) {
      restore();
      edited.reset();
      message->setText(error.what());
    }
  });
  QTimer::singleShot(0, &dialog, [&] { update->click(); });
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
    Object result;
    result.name = original.name + " (solid)";
    result.mesh = edited;
    objects[index].visible = false;
    objects.push_back(std::move(result));
    refresh(int(objects.size()) - 1);
  }
  updateProperties();
  viewport->update();
}

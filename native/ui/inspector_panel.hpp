#pragma once
#include "inspection.hpp"
#include "scene.hpp"

class InspectorPanel : public QDockWidget {
public:
  QLabel *summary, *pageLabel;
  QListWidget *findings;
  QPushButton *refreshButton, *fillButton, *weldButton, *previousButton,
      *nextButton;
  meshmixer::recovered::MeshInspection report;
  QUuid objectId;
  std::shared_ptr<Mesh> source;
  QMatrix4x4 transform;
  bool current = false;
  std::size_t page = 0;
  static constexpr std::size_t pageSize = 200;
  std::function<void()> refreshRequested, fillRequested, weldRequested;
  std::function<void(std::size_t)> findingSelected;

  explicit InspectorPanel(QWidget *parent) : QDockWidget("Inspector", parent) {
    setObjectName("meshInspector");
    setMinimumWidth(270);
    auto content = new QWidget;
    auto layout = new QVBoxLayout(content);
    summary = new QLabel("Select an object to inspect.");
    summary->setTextFormat(Qt::PlainText);
    summary->setWordWrap(true);
    layout->addWidget(summary);
    refreshButton = new QPushButton("Refresh inspection");
    layout->addWidget(refreshButton);
    weldButton = new QPushButton("Weld exact vertices");
    layout->addWidget(weldButton);
    findings = new QListWidget;
    findings->setObjectName("inspectionFindings");
    layout->addWidget(findings, 1);
    auto pagination = new QHBoxLayout;
    previousButton = new QPushButton("Previous");
    nextButton = new QPushButton("Next");
    pagination->addWidget(previousButton);
    pagination->addWidget(nextButton);
    layout->addLayout(pagination);
    pageLabel = new QLabel;
    pageLabel->setWordWrap(true);
    layout->addWidget(pageLabel);
    fillButton = new QPushButton("Fill selected planar opening…");
    fillButton->setObjectName("fillOpening");
    fillButton->setEnabled(false);
    layout->addWidget(fillButton);
    auto scope = new QLabel("Self-intersections, wall thickness and "
                            "fabrication suitability require further checks.");
    scope->setWordWrap(true);
    layout->addWidget(scope);
    setWidget(content);
    connect(refreshButton, &QPushButton::clicked, this, [this] {
      if (refreshRequested)
        refreshRequested();
    });
    connect(weldButton, &QPushButton::clicked, this, [this] {
      if (weldRequested)
        weldRequested();
    });
    connect(fillButton, &QPushButton::clicked, this, [this] {
      if (fillRequested)
        fillRequested();
    });
    connect(previousButton, &QPushButton::clicked, this, [this] {
      if (page) {
        --page;
        renderPage();
      }
    });
    connect(nextButton, &QPushButton::clicked, this, [this] {
      if ((page + 1) * pageSize < report.findings.size()) {
        ++page;
        renderPage();
      }
    });
    connect(findings, &QListWidget::currentRowChanged, this, [this](int row) {
      fillButton->setEnabled(false);
      if (!current || row < 0)
        return;
      auto index = page * pageSize + std::size_t(row);
      if (index >= report.findings.size())
        return;
      const auto &finding = report.findings[index];
      fillButton->setEnabled(finding.kind ==
                                 meshmixer::recovered::FindingKind::Boundary &&
                             finding.closed);
      if (findingSelected)
        findingSelected(index);
    });
  }
  static QString findingName(const meshmixer::recovered::MeshFinding &finding) {
    using Kind = meshmixer::recovered::FindingKind;
    switch (finding.kind) {
    case Kind::Boundary:
      return QString("%1 · %2 vertices")
          .arg(finding.closed ? "Open boundary loop"
                              : "Ambiguous boundary span")
          .arg(finding.vertices.size());
    case Kind::NonManifoldEdge:
      return QString("Nonmanifold edge · %1 faces").arg(finding.faces.size());
    case Kind::NonManifoldVertex:
      return QString("Bowtie vertex · %1 faces").arg(finding.faces.size());
    case Kind::DegenerateFace:
      return "Zero-area face";
    case Kind::NonFiniteFace:
      return "Nonfinite face geometry";
    case Kind::DuplicateFace:
      return "Duplicate coincident face";
    case Kind::InconsistentWinding:
      return "Conflicting winding across edge";
    case Kind::IsolatedVertex:
      return "Isolated vertex";
    case Kind::Component:
      return QString("Connected component · %1 faces")
          .arg(finding.faces.size());
    }
    return {};
  }
  void renderPage() {
    QSignalBlocker block(findings);
    findings->clear();
    fillButton->setEnabled(false);
    const auto end = std::min(report.findings.size(), (page + 1) * pageSize);
    for (auto i = page * pageSize; i < end; ++i)
      findings->addItem(findingName(report.findings[i]));
    pageLabel->setText(
        QString("Findings %1–%2 of %3")
            .arg(report.findings.empty() ? 0 : page * pageSize + 1)
            .arg(end)
            .arg(report.findings.size()));
    previousButton->setEnabled(page > 0);
    nextButton->setEnabled(end < report.findings.size());
  }
  void invalidate(const Object *object) {
    refreshButton->setEnabled(object);
    weldButton->setEnabled(object);
    if (!current || (object && object->id == objectId &&
                     object->mesh == source && object->transform == transform))
      return;
    current = false;
    findings->setEnabled(false);
    fillButton->setEnabled(false);
    summary->setText("The object or geometry changed. Refresh the inspection.");
  }
  void display(const Object &object,
               meshmixer::recovered::MeshInspection inspection) {
    objectId = object.id;
    source = object.mesh;
    transform = object.transform;
    report = std::move(inspection);
    current = true;
    page = 0;
    findings->setEnabled(true);
    QString dimensions =
        report.has_bounds
            ? QString("%1 × %2 × %3")
                  .arg(report.maximum[0] - report.minimum[0], 0, 'g', 7)
                  .arg(report.maximum[1] - report.minimum[1], 0, 'g', 7)
                  .arg(report.maximum[2] - report.minimum[2], 0, 'g', 7)
            : "Unavailable";
    QString text =
        QString("%1\nScene dimensions %2\nSurface area %3\n%4 open "
                "boundaries\n%5 connected components\n%6 nonmanifold edges\n%7 "
                "bowtie vertices\n%8 zero-area faces\n%9 nonfinite faces\n%10 "
                "duplicate faces\n%11 winding conflicts")
            .arg(object.name, dimensions)
            .arg(report.surface_area, 0, 'g', 7)
            .arg(report.boundary_count)
            .arg(report.components)
            .arg(report.nonmanifold_edges)
            .arg(report.nonmanifold_vertices)
            .arg(report.degenerate_faces)
            .arg(report.nonfinite_faces)
            .arg(report.duplicate_faces)
            .arg(report.winding_edges);
    text += QString("\n%1 isolated vertices").arg(report.isolated_vertices);
    if (report.volume_reliable)
      text += QString("\nSigned enclosed volume %1")
                  .arg(report.signed_volume, 0, 'g', 9);
    else
      text += "\nVolume requires closed, consistently oriented topology.";
    if (report.nonfinite_faces)
      text += "\nDimensions and area cover finite geometry only.";
    summary->setText(text);
    summary->setMinimumHeight(QFontMetrics(summary->font()).lineSpacing() *
                              (text.count('\n') + 2));
    renderPage();
  }
};

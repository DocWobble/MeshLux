#pragma once
#include "window.hpp"

inline void
exerciseAssembly(const QString &input, const QString &directory,
                 const std::function<void(bool, const char *)> &require) {
  Window window;
  require(window.load(input, false), "Assembly source import failed");
  if (window.objects.size() != 1)
    return;
  window.weldAction->trigger();
  window.objects[0].name = "Assembly source";
  window.objects[0].importNotices = QStringList{"Fixture provenance"};
  window.objects[0].transform.translate(7, -3, 2);
  window.objects[0].transform.rotate(31, 0, 0, 1);
  window.objects[0].transform.scale(1.7f);
  window.setFaceSelection({0});
  const auto source = window.objects[0];
  window.duplicateAction->trigger();
  require(window.objects.size() == 2, "Duplicate did not add an object");
  if (window.objects.size() != 2)
    return;
  const auto duplicateId = window.objects[1].id;
  require(duplicateId != source.id && window.viewport->selected == 1 &&
              window.objects[1].transform == source.transform &&
              window.objects[1].selectedFaces == source.selectedFaces &&
              window.objects[1].importNotices == source.importNotices,
          "Duplicate lost identity, transform, selection or provenance");
  window.undoAction->trigger();
  require(window.objects.size() == 1 && window.objects[0].id == source.id,
          "Duplicate undo lost source identity");
  window.redoAction->trigger();
  require(window.objects.size() == 2 && window.objects[1].id == duplicateId,
          "Duplicate redo generated a different identity");
  window.eraseFacesAction->trigger();
  require(window.objects[0].mesh == source.mesh &&
              window.objects[0].mesh->triangle_pool().state().live_count == 4 &&
              window.objects[1].mesh->triangle_pool().state().live_count == 3,
          "Editing duplicate altered source geometry");
  window.undoAction->trigger();
  window.select(0);
  window.separateAction->trigger();
  require(window.objects.size() == 3, "Separate did not add a region object");
  if (window.objects.size() != 3)
    return;
  auto pieceId = window.objects[1].id;
  require(window.objects[0].id == source.id && pieceId != source.id &&
              pieceId != duplicateId && window.objects[2].id == duplicateId &&
              window.objects[0].mesh->triangle_pool().state().live_count == 3 &&
              window.objects[1].mesh->triangle_pool().state().live_count == 1,
          "Separate lost faces or object relationships");
  require(window.objects[0].transform == source.transform &&
              window.objects[1].transform == source.transform &&
              window.objects[1].selectedFaces.empty() &&
              window.objects[0].selectedFaces.empty(),
          "Separate changed placement or retained stale face IDs");
  require(window.save(directory + "/separated-region.obj"),
          "Separate export failed");
  window.undoAction->trigger();
  require(window.objects.size() == 2 && window.objects[0].mesh == source.mesh &&
              window.objects[0].selectedFaces == source.selectedFaces,
          "Separate undo lost geometry or selection");
  window.redoAction->trigger();
  require(window.objects.size() == 3 && window.objects[1].id == pieceId,
          "Separate redo changed piece identity");
  window.objects[2].visible = false;
  require(window.saveProject(directory + "/assembly.meshlux", false),
          "Assembly save failed");
  Window reopened;
  require(reopened.openProject(directory + "/assembly.meshlux", false),
          "Assembly reopen failed");
  require(reopened.objects.size() == 3 && reopened.objects[0].id == source.id &&
              reopened.objects[1].id == pieceId &&
              reopened.objects[2].id == duplicateId &&
              !reopened.objects[2].visible &&
              reopened.objects[1].transform == source.transform,
          "Assembly persistence lost scene relationships");
  window.undoAction->trigger(); // Return to pre-separation geometry.
  window.select(0);
  auto combined = meshmixer::recovered::combine_meshes(
      {source.mesh.get(), source.mesh.get()});
  window.objects[0].mesh = std::shared_ptr<Mesh>(std::move(combined));
  window.objects[0].selectedFaces.clear();
  window.refresh(0);
  auto before = window.objects[0].mesh;
  auto count = window.objects.size();
  window.separateShellsAction->trigger();
  require(window.objects.size() == count + 1 &&
              window.objects[0].mesh->triangle_pool().state().live_count == 4 &&
              window.objects[1].mesh->triangle_pool().state().live_count == 4,
          "Separate shells lost disconnected geometry");
  auto shellId = window.objects[1].id;
  window.undoAction->trigger();
  require(window.objects.size() == count && window.objects[0].mesh == before,
          "Separate shells undo failed");
  window.redoAction->trigger();
  require(window.objects[1].id == shellId,
          "Separate shells redo changed identity");
  window.select(0);
  auto history = window.history.size();
  window.separateShellsAction->trigger();
  require(window.history.size() == history,
          "Single shell separation created spurious history");
  window.allFacesAction->trigger();
  require(!window.separateAction->isEnabled(),
          "Whole-object selection offered partial separation");
}

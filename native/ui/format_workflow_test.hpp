#pragma once
#include "window.hpp"
inline void
exerciseFormats(const QString &directory,
                const std::function<void(bool, const char *)> &require) {
  auto path = directory + "/modèle.obj";
  QFile source(path);
  source.open(QIODevice::WriteOnly);
  source.write("o Pièce alpha\nv 0 0 0 1 0 0\nv 2 0 0\nv 2 1 0\nv 1 1 0\nv 1 2 "
               "0\nv 0 2 0\nvt 0 0\nusemtl sample\nf 1/1 2/1 3/1 4/1 5/1 "
               "6/1\no Second\nf 1 2 3\n");
  source.close();
  Window window;
  require(window.load(path, false), "GUI OBJ import failed");
  require(window.objects.size() == 2, "GUI OBJ lost object identities");
  if (window.objects.size() != 2)
    return;
  require(window.objects[0].name == QString::fromUtf8("Pièce alpha"),
          "GUI OBJ lost UTF-8 object name");
  window.select(0);
  require(window.importNotice && !window.importNotice->text().isEmpty(),
          "Incomplete OBJ attributes were not disclosed");
  auto identity = window.objects[0].id;
  require(window.save(directory + "/gui-object.obj"), "GUI OBJ export failed");
  Window imported;
  require(imported.load(directory + "/gui-object.obj", false),
          "GUI OBJ export could not reopen");
  require(imported.objects.size() == 1 &&
              imported.objects[0].mesh->triangle_pool().state().live_count == 4,
          "OBJ export lost polygon geometry");
  require(window.save(directory + "/gui-ascii.stl", true),
          "GUI ASCII STL export failed");
  Window ascii;
  require(ascii.load(directory + "/gui-ascii.stl", false),
          "GUI ASCII STL could not reopen");
  require(ascii.objects.size() == 1 &&
              ascii.objects[0].mesh->triangle_pool().state().live_count == 4,
          "ASCII STL lost triangles");
  require(window.saveProject(directory + "/format-project.meshlux", false),
          "Format project save failed");
  Window reopened;
  require(reopened.openProject(directory + "/format-project.meshlux", false),
          "Format project reopen failed");
  require(reopened.objects[0].id == identity &&
              reopened.objects[0].importNotices ==
                  window.objects[0].importNotices,
          "Project lost identity or import notices");
  QFile corrupt(directory + "/corrupt.obj");
  corrupt.open(QIODevice::WriteOnly);
  corrupt.write("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\no Later\nf 99 2 3\n");
  corrupt.close();
  auto before = window.state();
  auto history = window.history.size();
  require(!window.load(corrupt.fileName(), false),
          "Malformed later OBJ object was accepted");
  require(window.objects.size() == before.objects.size() &&
              window.objects[0].id == identity &&
              window.history.size() == history,
          "Failed OBJ import partially changed scene");
  QFile empty(directory + "/no-objects.stl");
  empty.open(QIODevice::WriteOnly);
  empty.write(QByteArray(80, 'X'));
  empty.close();
  require(!window.load(empty.fileName(), false) &&
              window.viewport->selected == 0,
          "Object-free STL corrupted selection");
}

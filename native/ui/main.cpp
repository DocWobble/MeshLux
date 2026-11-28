#include "window.hpp"
#include "workflow_test.hpp"
#include "surface_workflow_test.hpp"
#include "inspection_workflow_test.hpp"
#include "format_workflow_test.hpp"
#include "asset_workflow.hpp"
#include "remesh_workflow_test.hpp"
#include "boolean_workflow_test.hpp"
#include "solid_workflow_test.hpp"
#include "solid_asset_workflow.hpp"
#include "assembly_workflow_test.hpp"

int runSmokeTest(QApplication& app, Window& window, const QString& input, const QString& directory) {
    int result = 0;
    QDir().mkpath(directory);
    window.show();
    QTimer::singleShot(100, &window, [&] {
        auto require = [&](bool passed, const char* message) {
            if (!passed) {
                qCritical() << message;
                result = 1;
            }
        };
        require(window.load(input, false), "GUI import failed");
        require(window.objects.size() == 1, "GUI object count differs");
        if (window.objects.size() != 1) {
            app.exit(1);
            return;
        }
        require(window.exportAction->isEnabled(), "Export unavailable after import");
        require(window.save(directory + "/gui-roundtrip.stl"), "GUI export failed");

        float originalYaw = window.viewport->yaw;
        QPointF start(200, 200), end(240, 220);
        QMouseEvent press(QEvent::MouseButtonPress, start, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(window.viewport, &press);
        QMouseEvent move(QEvent::MouseMove, end, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(window.viewport, &move);
        QMouseEvent release(QEvent::MouseButtonRelease, end, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(window.viewport, &release);
        require(window.viewport->yaw != originalYaw, "Orbit event did not change camera");
        window.wireAction->trigger();
        require(window.viewport->wire, "Wireframe action failed");
        window.wireAction->trigger();
        window.frameAction->trigger();
        require(window.viewport->yaw == -28, "Frame action failed");
        window.list->item(0)->setCheckState(Qt::Unchecked);
        require(!window.objects[0].visible, "Visibility checkbox failed");
        window.list->item(0)->setCheckState(Qt::Checked);
        window.deleteAction->trigger();
        require(window.objects.empty(), "Delete action failed");
        window.undoAction->trigger();
        require(window.objects.size() == 1, "Undo failed");
        window.sphereAction->trigger();
        require(window.objects.size() == 2, "Insert sphere failed");
        require(window.objects.back().mesh->boundary_edge_ids().empty(), "Sphere has open boundary");
        exerciseSceneState(window, directory, require);
        exerciseSurfaceEditing(input, directory, require);
        exerciseInspection(input, directory, require);
        exerciseFormats(directory, require);
        exerciseAssembly(input, directory, require);
        exerciseMultiObject(input, directory, require);
        exerciseRemeshing(directory,require);
        exerciseBooleans(directory,require);
        exerciseSolid(directory,require);
        window.viewport->repaint();
        require(window.grab().save(directory + "/workspace.png"), "Screenshot failed");
        QFile receipt(directory + "/gui-smoke.json");
        receipt.open(QIODevice::WriteOnly);
        receipt.write(QJsonDocument(QJsonObject{
            {"passed", result == 0}, {"object_count", int(window.objects.size())},
            {"project", "intermediate.meshlux"}, {"variant", "variant.meshlux"},
            {"screenshot", "workspace.png"}, {"roundtrip", "gui-roundtrip.stl"}
        }).toJson());
        app.exit(result);
    });
    return app.exec();
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    app.setApplicationName("MeshLux");
    Window window;
    const auto arguments = app.arguments();
    if(arguments.contains("--asset-workflow")) {
        int index=arguments.indexOf("--asset-workflow");
        if(arguments.size()<index+3)return 2;
        return runAssetWorkflow(app,arguments[index+1],arguments[index+2]);
    }
    if (arguments.contains("--solid-workflow")) {
        int index=arguments.indexOf("--solid-workflow");
        if(arguments.size()<index+3)return 2;
        return runSolidAssetWorkflow(app,window,arguments[index+1],arguments[index+2]);
    }
    bool repairCheck=arguments.contains("--check-repaired-project");
    bool surfaceCheck=arguments.contains("--check-surface-project");
    bool assetSolidCheck=arguments.contains("--check-solid-asset-project");
    bool thicknessCheck=arguments.contains("--check-thickness-project");
    bool solidCheck=arguments.contains("--check-solid-project") || thicknessCheck || assetSolidCheck;
    if (solidCheck || repairCheck || surfaceCheck || arguments.contains("--check-project")) {
        int index = arguments.indexOf(assetSolidCheck ? "--check-solid-asset-project" : thicknessCheck ? "--check-thickness-project" : solidCheck ? "--check-solid-project" : repairCheck ? "--check-repaired-project" : surfaceCheck ? "--check-surface-project" : "--check-project");
        if (arguments.size() < index + 3) return 2;
        if (!window.openProject(arguments[index + 1], false) || window.objects.size() != (solidCheck ? 3u:2u) ||
            window.objects[1].visible ||
            !window.save(arguments[index + 2])) return 1;
        if(solidCheck) {
            int selected=window.viewport->selected;
            if(selected<0 || selected>=int(window.objects.size()) || window.objects.size()<2) return 1;
            auto report=meshmixer::recovered::inspect_mesh(*window.objects[selected].mesh);
            if(!report.volume_reliable || !window.objects[selected].transform.isIdentity() || window.objects[0].visible) return 1;
        } else if(repairCheck) {
            window.refreshInspection();
            if(!window.inspector->report.volume_reliable || window.inspector->report.boundary_count) return 1;
        } else if(surfaceCheck) {
            if(window.objects[0].selectedFaces!=meshmixer::recovered::FaceSelection{0} || !window.viewport->surfaceMode) return 1;
        } else if(window.objects[0].name!="Saved tetrahedron") return 1;
        QFile expected(QFileInfo(arguments[index + 1]).dir().filePath(assetSolidCheck ? "solid.stl" : thicknessCheck ? "solid-thickness.stl" : solidCheck ? "solid-gui.stl" : repairCheck ? "repaired.stl" : surfaceCheck ? "surface-edited.stl" : "transformed.stl"));
        QFile actual(arguments[index + 2]);
        if (!expected.open(QIODevice::ReadOnly) || !actual.open(QIODevice::ReadOnly) ||
            expected.readAll() != actual.readAll()) return 1;
        return 0;
    }
    if (arguments.contains("--smoke-test")) {
        int index = arguments.indexOf("--smoke-test");
        if (arguments.size() < index + 3) return 2;
        return runSmokeTest(app, window, arguments[index + 1], arguments[index + 2]);
    }
    window.enableUserPreferences();
    for (int i = 1; i < arguments.size(); ++i) {
        if (arguments[i] == "--demo") window.insertSphere();
        else if (!arguments[i].startsWith("--")) window.load(arguments[i]);
    }
    window.show();
    return app.exec();
}

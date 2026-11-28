# Native usability review

MeshLux is usable for straightforward mesh inspection, planar repair and export.
This review exercised the native application at checkpoint `d737088` with mouse
input on an isolated 1280 × 900 X11 display and the existing imperfect bunny.

Import framed the mesh and showed its counts. The viewport displayed navigation
hints, and a mouse drag orbited the model. The Analysis rail opened Inspector,
which identified one open loop of 102 vertices. Selecting that finding highlighted
the affected faces and reframed the view. Fill Selected Planar Opening previewed
100 added triangles. After acceptance, Inspector showed zero open boundaries.
Export produced a binary STL with 11,096 facets. ADMesh found one part, zero
disconnected or degenerate facets, and made no corrections.

Opening Inspector reduced the viewport from about 940 to 584 pixels wide and
hid toolbar controls including Transform, Frame All and Wireframe. Selecting a
finding also switched dragging from orbit to face selection. The footer updated
to show Alt-drag for orbit, but the mode change interrupts inspection. Related
diagnostics such as wall thickness and surface intersections are in the Analysis
menu, while the Analysis rail opens Inspector directly.

Three separately rerun automated GUI checks passed, covering the bunny edit
workflow and intersection diagnosis with fresh-process project reopening.
The manual review covered one model on one display. It did not measure large
scene responsiveness, test fabrication in a slicer, or execute the nine-session
original/rebuilt comparison or independent examiner procedures.

Anchor II — Functional Usage Procedure

Identity

Name: The Expert Meshmixer User’s Complete Project

Purpose: Establish the complete, observable behavior of the native Linux Meshmixer reconstruction through an uninterrupted, realistic user workflow performed against the original application and subsequently reproduced in the rebuilt application.

Subject

An experienced Meshmixer user is given the original application, a collection of real-world mesh assets, and a practical assignment:

Transform imperfect, unrelated, and partially damaged 3D meshes into a coherent, edited, repaired, printable assembly while preserving the ability to revisit, modify, save, and export the work.

The user is not demonstrating individual tools. They are completing a project in which the output of one operation becomes the input to another.

The original executable establishes the expected interactions, tool semantics, available parameters, state transitions, and observable results. Publicly available geometric algorithms may be reused directly, but their availability does not constitute evidence that the reconstructed application functions correctly.

Required Usage Procedure

Session 1 — Establish the Workspace

The user launches the application on Linux, inspects the workspace, imports a primary mesh, and begins navigating the scene.

They rotate, pan, zoom, change viewpoints, inspect geometry, and establish the working orientation.

They import additional meshes into the same scene, select individual objects, manipulate visibility, and establish spatial relationships between them.

Required observable result: The scene remains coherent, object identity is preserved, navigation behaves consistently, and the user can distinguish and manipulate every imported object.

Session 2 — Inspect and Diagnose Geometry

The user examines an imperfect scanned mesh containing irregular surfaces, disconnected components, openings, thin regions, and other geometric deficiencies.

They use Meshmixer’s analysis and inspection capabilities to understand the model’s condition.

They distinguish intentional geometric features from defects requiring correction.

Required observable result: The application presents meaningful geometric information, associates findings with the correct regions, and allows the user to make informed editing decisions.

Session 3 — Select and Modify Surface Regions

The user selects portions of the model using different selection modes, adjusts the selection, and performs local editing operations.

They smooth, deform, sculpt, erase, fill, refine, or otherwise modify selected regions using the tools available in the original application.

They adjust tool parameters, preview results, accept some operations, cancel others, and revisit earlier decisions.

Required observable result: Selection semantics, tool scope, parameter effects, previews, and committed changes correspond to the original application’s behavior. Unselected geometry is not unexpectedly altered.

Session 4 — Restructure and Combine Geometry

The user imports a second object and positions it relative to the first.

They transform, align, duplicate, separate, join, and combine meshes as the project requires.

They perform Boolean operations, cuts, extrusions, offsets, bridging, remeshing, and other relevant construction operations.

They use Meshmix-style insertion or assembly workflows where appropriate.

Required observable result: Each operation produces geometry that can be inspected, edited, and passed into subsequent operations. Object relationships and scene state remain intelligible throughout the workflow.

Make Solid workflow

The user selects the mesh they want to solidify. It may be one of several objects in the workspace. They open Make Solid, choose among Fast, Accurate, Sharp Edge Preserve, and Blocky, and adjust the parameters available for the chosen algorithm.

Each time the user presses Update, the application shows a preview for the current algorithm and settings. The user can inspect that preview, change algorithms or parameters, and press Update again. Previewing leaves the committed scene and unrelated objects intact. The application commits the full operation only when the user explicitly confirms it. Cancel discards the preview and leaves the source and the other objects intact.

The user inspects the accepted solid and uses it in the next operation in the project. The original executable governs algorithm and parameter behavior, the preview and confirmation sequence, and the resulting scene and geometry.

Session 5 — Sculpt and Refine the Assembly

The user treats the combined assembly as a developing sculptural object.

They refine transitions, modify proportions, smooth intersections, introduce local details, and alter surface characteristics.

They alternate between object-level operations and surface-level operations.

They repeatedly change viewpoints and tool settings, revisiting previously modified areas.

Required observable result: The user can move freely between different editing modes without losing geometry, selection integrity, object identity, or the ability to continue editing.

Session 6 — Repair and Prepare for Fabrication

The user evaluates the modified model for manufacturing suitability.

They inspect boundaries, surface defects, wall thickness, dimensions, and other properties relevant to physical fabrication.

They repair the model, create or modify hollow regions, introduce escape holes when appropriate, and generate support structures where the intended workflow requires them.

They evaluate the model’s orientation and relationship to the intended printing environment.

Required observable result: The resulting mesh possesses the geometric properties represented by the application. Repair and preparation operations have real consequences that remain valid when inspected independently.

Session 7 — Exercise Reversibility and State Management

During the project, the user deliberately changes their mind.

They undo and redo operations, cancel active tools, change parameters, alter selections, switch between objects, and return to earlier viewpoints.

They save the project, close the application, reopen it, and resume editing.

They repeat this process after substantial changes have accumulated.

Required observable result: The application preserves the state relationships necessary to continue meaningful work. History, project persistence, geometry, visibility, and relevant editing context behave according to the established reference contract.

Session 8 — Export and Verify the Result

The user exports the finished assembly in applicable Meshmixer-supported formats.

They reopen exported geometry in the reconstructed application and inspect it using independent mesh-processing or fabrication software.

They compare the exported geometry with the intended result, checking dimensions, orientation, topology, component relationships, and fabrication suitability.

Required observable result: Exported artifacts represent the actual edited geometry, not merely its viewport appearance. Supported formats remain interoperable with their intended consumers.

Session 9 — Return to an Earlier Project

After completing the initial project, the user returns to a saved intermediate version.

They change a substantial design decision, repeat part of the editing process, and generate a different finished result.

Required observable result: The application supports genuine iterative modeling rather than a single linear demonstration. Earlier work remains usable, editable, and trustworthy.

Reference Authority

The procedure is governed by the actual Meshmixer executable, its observed behavior, its supported workflows, and the user’s intended Linux-native replacement objective.

Equivalent geometric outcomes are acceptable where numerical differences are inherent to the algorithms, provided that relevant geometric properties, tool semantics, and downstream usability remain consistent.

Adequacy Benchmark

The functional anchor is adequate when an independent experienced user can follow the same complete project in the original and rebuilt applications and determine whether the Linux implementation provides equivalent practical capabilities.

A reconstruction that exposes the expected tools but cannot sustain the complete workflow does not satisfy the anchor.

Scope Boundary

This anchor does not prescribe software architecture, geometry-library wrappers, UI frameworks, internal state representations, or implementation tasks.

It establishes the user’s journey and the observable consequences required for the rebuilt application to qualify as a functional replacement.

⸻

Anchor III — Adversarial Examination

Identity

Name: The Six Hostile Examiners of the Linux Meshmixer Reconstruction

Purpose: Subject the completed, distributable application to independent evaluators whose combined expectations make superficial completeness, hidden incompatibilities, geometric unreliability, and operational fragility difficult to conceal.

The examiners are hostile in their standards of judgment, not necessarily in their behavior. They are authorized to discover failures independently and are not obligated to accept the implementation agent’s definition of success.

Examiner 1 — The Meshmixer Power User

Identity: A professional who has used the original Meshmixer extensively for years and possesses ingrained expectations about its tools, shortcuts, selection behavior, viewport interactions, and editing workflows.

Arrival conditions: They receive the finished Linux application, their own collection of existing Meshmixer projects, and access to the original application for comparison.

Authority: They may use the software without training, choose their own workflows, work in whatever order they prefer, and compare any operation against the original.

Expectations: The application must behave like Meshmixer in practice, not simply resemble it. Familiar operations must produce recognizable results, tool transitions must make sense, and common workflows must not require rediscovery or awkward substitutions.

Grounds for rejection: The user repeatedly encounters misleading controls, incompatible interaction semantics, missing essential capabilities, or workflow interruptions that make the application materially less useful than the original.

Survival condition: The user can complete demanding, self-selected projects using their established Meshmixer working habits, with differences limited to justified and documented departures from the reference.

Examiner 2 — The Computational Geometry Researcher

Identity: A specialist in computational geometry, topology, mesh processing, numerical methods, and geometric robustness.

Arrival conditions: They receive the compiled application, access to its supported geometry operations, and permission to introduce independently constructed meshes.

Authority: They may select degenerate, non-manifold, disconnected, highly detailed, unusually scaled, or numerically challenging geometry. They may independently analyze the resulting meshes and compare them with established mathematical expectations and the original application.

Expectations: Operations must have geometrically meaningful consequences. Numerical instability, unexpected topological changes, and algorithmic limitations must not be concealed behind plausible visual results.

Grounds for rejection: The application produces materially incorrect geometry, silently corrupts models, reports success when operations have failed, or cannot reliably connect available geometric algorithms to meaningful application behavior.

Survival condition: The application produces defensible geometric results across the examiner’s independently chosen cases and handles legitimate algorithmic limitations transparently without compromising unrelated data.

Examiner 3 — The Linux Distribution Maintainer

Identity: A demanding maintainer experienced in native Linux desktop applications, packaging, dependencies, graphics compatibility, desktop integration, and software distribution.

Arrival conditions: They receive only the distributable application and its public installation documentation, without access to the developer’s prepared workstation.

Authority: They may install the software on clean supported Linux environments, vary desktop configurations, inspect runtime dependencies, operate without network access, and examine installation and removal behavior.

Expectations: The application must be genuinely native, independently installable, compatible with its declared Linux environments, and suitable for ordinary desktop distribution.

Grounds for rejection: Undisclosed dependence on Wine or Windows components, fragile installation assumptions, missing runtime resources, unreliable desktop integration, or failure under supported Linux configurations.

Survival condition: The application installs, launches, operates, and uninstalls predictably across its declared support range without developer intervention or hidden compatibility requirements.

Examiner 4 — The Professional 3D-Printing Technician

Identity: A fabrication specialist who regularly receives imperfect models, repairs them, modifies them, and prepares them for actual production.

Arrival conditions: They receive the application, their normal assortment of problematic customer meshes, independent inspection software, and access to their established fabrication workflow.

Authority: They may choose unfamiliar production files, modify them according to actual customer requirements, export the results, inspect the geometry independently, and attempt downstream fabrication preparation.

Expectations: The application must produce geometrically usable artifacts. A model that looks repaired in the viewport but fails independent inspection or downstream processing is unacceptable.

Grounds for rejection: Misleading repair results, lost dimensional accuracy, unusable exported geometry, unreliable hollowing or support preparation, or failures that invalidate real fabrication work.

Survival condition: The technician can take realistic imperfect source geometry through modification and preparation to independently validated, production-usable output.

Examiner 5 — The Reliability and Performance Engineer

Identity: A software reliability specialist experienced in interactive graphical applications, resource-intensive computation, long-running sessions, and failure recovery.

Arrival conditions: They receive the production build, realistic and demanding project assets, and the ability to observe application behavior over extended periods.

Authority: They may conduct prolonged editing sessions, introduce complex scenes, repeat expensive operations, interrupt computations, exhaust available resources within realistic operating conditions, and examine the consequences of application termination or recovery.

Expectations: The application must remain trustworthy during sustained use. Computational demands must not routinely destroy unrelated work, destabilize the interface, or leave the user unable to determine what occurred.

Grounds for rejection: Reproducible data loss, uncontrolled resource consumption under supported conditions, recurring crashes, unrecoverable corruption, or an application that becomes unusable during ordinary demanding workloads.

Survival condition: The application withstands realistic extended operation, maintains integrity under computational stress, and handles failures or resource limitations in ways consistent with a dependable desktop editing tool.

Examiner 6 — The Software Provenance and Security Auditor

Identity: An independent auditor familiar with software licensing, supply-chain integrity, native desktop security, third-party libraries, and the legal risks of reconstructing proprietary applications.

Arrival conditions: They receive the distributed application, its accompanying license and attribution materials, its dependency disclosures, and appropriate access to implementation provenance records.

Authority: They may inspect the origin and licensing of incorporated algorithms and assets, investigate third-party dependencies, examine filesystem and process behavior, and challenge claims of lawful independent distribution.

Expectations: The reconstruction must have a defensible right to distribute its included components. Reusing publicly available algorithms must not be confused with unrestricted permission to copy code or proprietary assets.

Grounds for rejection: Unresolved license incompatibilities, unauthorized redistribution of proprietary components, misleading attribution, undisclosed high-risk dependencies, or material security problems arising from normal application operation.

Survival condition: The application has a credible and independently verifiable distribution basis, respects the obligations of incorporated components, and behaves consistently with the security expectations of native Linux desktop software.

⸻

Conditions of the Combined Examination

All six examiners receive the same release candidate, not individually prepared variants.

They are not restricted to scripted demonstrations, known sample files, or the implementation agent’s preferred workflows.

Each examiner may discover deficiencies that the project author did not anticipate. Findings may be challenged on evidentiary grounds, but cannot be dismissed merely because the corresponding behavior was absent from a development checklist.

The examinations must use actual operating software and independently inspectable outputs.

The examiners may share discoveries. A failure uncovered by one examiner may be investigated by another from a different perspective.

The implementation agent remains responsible for discovering and addressing whatever is necessary to satisfy the legitimate expectations of all six examiners.

Reference Authority

The examiners judge the application against the original Meshmixer’s established behavior, the approved native Linux operating contract, the requirements of real-world mesh editing and fabrication, applicable distribution obligations, and independently defensible technical standards.

The original application is authoritative for intended workflow behavior, but its historical defects do not excuse new failures or establish a requirement to reproduce known defects.

Adequacy Benchmark

The adversarial anchor succeeds in its purpose when the combined examination makes it impossible for a visually convincing but functionally incomplete reconstruction to be accepted as a production-ready Meshmixer replacement.

The application must survive all six independent judgments.

Passing a predetermined feature checklist does not override a material failure discovered by an examiner.

Scope Boundary

This anchor specifies who examines the application, the conditions under which they encounter it, the authority they possess, and the standards by which they may reject it.

# Development Notes

## Baseline

UE 5.6; C++ and Blueprint; Windows development. One runtime module, MachineBuilder. Current development increment: Commit 008 - Interactive Workshop.

## Architecture

The project maintains separate layers for part definitions, construction graphs, runtime damage, machine design data, persistence, experimental physics and interactive construction.

### Workshop modules

| Directory | Responsibility |
|---|---|
| Workshop/Camera | Workshop camera and input handling |
| Workshop/Core | Editing session, history, shared types and edit mathematics |
| Workshop/Placement | Placement mathematics |
| Workshop/UI | Workshop interface and user interaction |
| Workshop/Visuals | Visual representation of the active construction |
| Tests/Workshop | Workshop history, placement and session automation tests |

The workshop builds on the independent machine design and persistence foundations introduced in Commits 005 and 006. The runtime module uses UMG, Slate and SlateCore; unity compilation is disabled in its module rules.

### Part authoring

Machine part definitions support explicit editor-side import of static mesh sockets using the MB_ prefix. The importer updates attachment positions and rotations while preserving existing metadata and unrelated attachment points. Invalid or duplicate attachment names are rejected. Both the declaration and implementation of the import function are guarded by WITH_EDITOR.

### Workshop test assets

- BP_Workshop
- BP_WorkshopPawn
- DA_WorkshopCube
- Cube
- M_Debug_LocalAxes
- L_Workshop_Test

The workshop test level is configured as the default game and editor startup map.

## Build and verify

Use Visual Studio 2022 with compatible Unreal C++ tooling. Generate project files if needed. Close the editor before structural C++ changes. From the repository root in PowerShell (adjust the engine path):

```powershell
$project = (Resolve-Path '.\MachineBuilder.uproject').Path
$engine = 'C:\Program Files\Epic Games\UE_5.6'
$build = "$engine\Engine\Build\BatchFiles\Build.bat"

& $build MachineBuilderEditor Win64 Development "-Project=$project" -WaitMutex
if ($LASTEXITCODE -ne 0) { throw 'Editor build failed' }

& $build MachineBuilder Win64 Development "-Project=$project" -WaitMutex
if ($LASTEXITCODE -ne 0) { throw 'Game build failed' }
```

Open the editor and run the MachineBuilder automation suite. Verify test discovery and completion; a zero-test run is not success. The console command is `Automation RunTests MachineBuilder`.

## Verification history

| Development increment | Reported passing automation tests |
|---|---:|
| Commit 003 - Runtime Damage | 35 |
| Commit 005 - Machine Design | 141 |
| Commit 006 - Machine Design Persistence | 467 |
| Commit 007 - Physics Feasibility | 481 |
| Commit 008 - Interactive Workshop | 491 |

### Commit 008 final verification (2026-11-30)

| Check | Reported result |
|---|---|
| Win64 Development Editor build | Passed (6.42 s) |
| Win64 Development Game build | Passed (94.85 s) |
| Final automation regression | 491 tests, 0 failures, 0 skips (8.883 s) |
| Manual persistence checks | 18/18 passed |
| Integration checks | 15/15 passed |
| Final manual smoke checks | 8/8 passed |
| Packaging | Not verified |

The final smoke test also included the automation regression listed above; it is not counted as a separate manual check. The earlier integration checks covered catalogue selection, construction, socket connections, transformations, removal, editing history, construction statistics, save/load, backups and restoration across editor restarts.

Final manual smoke checks:

- Automatic opening of L_Workshop_Test.
- Successful workshop launch in Play.
- Catalogue and UI panels visible.
- Addition and connection of two parts.
- Undo/redo.
- Save construction.
- Load construction.
- No new errors reported in Output Log.

These are reported development verification results, not evidence of production readiness. The builds were incremental; successful Game compilation does not establish successful packaging or standalone runtime operation.

## Persistence

Machine design persistence supports versioned JSON documents, stable identities, validated restoration, missing-definition recovery, verified temporary-file writes and protected backups. The interactive workshop exposes save and load operations through its interface. Failed loads must preserve the active construction. Successful loads reset editing history. Backup restoration is explicit.

File publication currently supports Windows and assumes synchronous game-thread execution, a trusted storage directory and one writer.

## Physics direction

Commit 007 investigated rigid groups, joints, mass properties, collision mapping, structural splitting and wheeled mobility. Hybrid mechanical physics was selected as the future production direction. Experimental fixtures use PhysicsCore and ProceduralMeshComponent; the fixtures and topology analysis are not a shipping physics backend. Laboratory benchmarks measured simplified editor conditions, not production game performance.

## Current limitations

- Workshop graph connections do not yet establish production physical constraints.
- Functional machinery and complete runtime mechanical simulation remain outstanding.
- Visual damage remains mesh-based; damage is currently coupled to actor/visual orchestration.
- Complete repair, physical detachment and functional network simulation are not implemented.
- Runtime and campaign persistence remain outstanding.
- Automatic recovery and schema migration remain planned.
- Advanced wheeled, tracked and walking mobility require further development.
- The interactive workshop is a development prototype, not a released product.

## Development direction

The interactive workshop establishes the foundation for future integration with production mechanical physics and functional machine components. Further work must preserve the separation between machine design, workshop editing, runtime physics and per-part runtime state.

Detailed design, commercial planning and future engineering milestones are maintained separately. Future scope remains subject to validation.

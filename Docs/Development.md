# Development Notes

## Baseline
UE 5.6; C++ and Blueprint; Windows development. One runtime module, MachineBuilder. Commit 005 extends the implementation baseline from Commit 004 (`ee86766`).

## Build and verify
Use Visual Studio 2022 with compatible Unreal C++ tooling. Generate project files if needed. Close the editor before structural C++ changes. From the repository root in PowerShell (adjust the engine path):
```powershell
$project = (Resolve-Path '.\MachineBuilder.uproject').Path
$engine = 'C:\Program Files\Epic Games\UE_5.6'
& "$engine\Engine\Build\BatchFiles\Build.bat" MachineBuilderEditor Win64 Development "-Project=$project" -WaitMutex -architecture=x64
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
```
Open the editor and run the MachineBuilder automation tests. Verify discovery and completion; a zero-test run is not success. The baseline declares 141 tests across graph, hit records, runtime damage, integration, identity, catalogue, design, validation, operations, graph identity, adapter and definition validation. The final reported editor run passed all 141 with no failures or skips. Documentation changes have not rerun it.

## Current limitations
Graph connections do not establish physical constraints. Visual damage is mesh-based; no complete repair, detachment, functional network or campaign simulation is implemented. Damage is currently coupled to actor/visual orchestration. Design editing and standalone graph conversion are implemented in C++; they do not synchronize live actors. Next work focuses on persistence and workshop foundations. Future scope is subject to validation.

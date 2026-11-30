# Development Notes

## Baseline
UE 5.6; C++ and Blueprint; Windows development. One runtime module, MachineBuilder. Commit 006 extends the machine design foundation from Commit 005 (`1208d77`).

## Build and verify
Use Visual Studio 2022 with compatible Unreal C++ tooling. Generate project files if needed. Close the editor before structural C++ changes. From the repository root in PowerShell (adjust the engine path):
```powershell
$project = (Resolve-Path '.\MachineBuilder.uproject').Path
$engine = 'C:\Program Files\Epic Games\UE_5.6'
& "$engine\Engine\Build\BatchFiles\Build.bat" MachineBuilderEditor Win64 Development "-Project=$project" -WaitMutex -architecture=x64
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
```
Open the editor and run the MachineBuilder automation tests. Verify discovery and completion; a zero-test run is not success. The suite contains 467 tests covering the existing foundation and design persistence, including JSON validation, UTF-8, restoration, missing definitions, file storage and recovery. The final reported editor run passed all 467 with no failures or skips. Documentation changes have not rerun it.

## Current limitations
Graph connections do not establish physical constraints. Visual damage is mesh-based; no complete repair, detachment, functional network or campaign simulation is implemented. Damage is currently coupled to actor/visual orchestration. Design editing and standalone graph conversion are implemented in C++; they do not synchronize live actors. Design persistence is implemented in C++ with explicit main and backup loading. File publication currently supports Windows and assumes synchronous game-thread execution, a trusted storage directory and one writer. Automatic recovery, schema migration and runtime persistence remain planned. The next work evaluates modular physics feasibility before expanding the workshop. Future scope is subject to validation.


## Commit 007 - Implementation update

Commit 007 verification on UE 5.6 / Win64: reported 481 automation tests passing, zero failures or skips. Experimental physics fixtures use PhysicsCore and ProceduralMeshComponent. G1 benchmark measured editor frame times under simplified conditions, not production game performance. Laboratory classes are not a shipping backend. Next: interactive workshop; production physics and advanced mobility remain outstanding.

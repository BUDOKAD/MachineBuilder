# Machine Builder

Machine Builder is a modular machine construction game project built with Unreal Engine 5.6, C++ and Blueprint. It is currently in early development.

## Current technical foundation
- Part definitions and construction graph with nodes and connections.
- Actor-based part construction and static mesh representation.
- Independent per-part durability, damage resistance, damage stages, impact-angle evaluation and local hit records.
- Damage notifications exposed to Blueprint.

- Stable versioned part identities and an in-memory catalogue.
- Independent machine design model, structured validation and atomic editing commands.
- Conversion between design data and standalone graph representations.

- Versioned JSON machine design persistence with stable identities, validated restoration and missing-definition recovery.
- Verified temporary-file writes, protected backups and structured save/load diagnostics.

Commit 006 extends the foundation with 467 editor automation tests, with a reported passing run (0 failures and 0 skips). This is not a playable release. Modular physics, functional machinery and an interactive construction workshop are planned rather than implemented.

## Development
Requires Unreal Engine 5.6, Visual Studio 2022 with C++ tooling and Git on Windows. Open `MachineBuilder.uproject` or generate IDE project files, build `MachineBuilderEditor` (Win64 Development), and run the MachineBuilder automation suite in the editor. See [development notes](Docs/Development.md) and [changelog](CHANGELOG.md).

Detailed design and commercial planning are maintained separately. No open-source license is granted by this README. Third-party components remain subject to their respective terms.


## Commit 007 - Implementation update

Commit 007 completed a physics feasibility study and selected a hybrid approach using rigid groups and movable constraints. The experimental topology analyzer and laboratory fixtures are not a production physics backend. Reported regression: 481 passing automation tests. The next development increment is an interactive construction workshop. The project is not yet a playable MVP.

# Machine Builder

Machine Builder is a modular machine construction game project built with Unreal Engine 5.6, C++ and Blueprint. It is currently in early development.

## Current technical foundation
- Part definitions and construction graph with nodes and connections.
- Actor-based part construction and static mesh representation.
- Independent per-part durability, damage resistance, damage stages, impact-angle evaluation and local hit records.
- Damage notifications exposed to Blueprint.

The last implementation baseline is Commit 003 (`51a10df`), with 35 declared automation tests and a previously reported passing run. This is not a playable release. Modular physics, functional machinery and an interactive construction workshop are planned rather than implemented.

## Development
Requires Unreal Engine 5.6, Visual Studio 2022 with C++ tooling and Git on Windows. Open `MachineBuilder.uproject` or generate IDE project files, build `MachineBuilderEditor` (Win64 Development), and run the MachineBuilder automation suite in the editor. See [development notes](Docs/Development.md) and [changelog](CHANGELOG.md).

Detailed design and commercial planning are maintained separately. No open-source license is granted by this README. Third-party components remain subject to their respective terms.

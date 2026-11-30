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

## Interactive construction workshop

Commit 008 introduces an interactive workshop prototype with:

- Dedicated workshop camera and input handling.
- Searchable part catalogue, part selection and interactive placement.
- Socket-based connections, translation, rotation and removal.
- Undo/redo history and construction statistics (part count and total mass).
- Editor-side import of MB_ static mesh sockets.
- Named JSON saves, explicit backup loading and protection against destructive operations.
- Restoration of machine designs across editor sessions.

The workshop test level is `/Game/MachineBuilder/Workshop/L_Workshop_Test` and is configured as the default game and editor startup map.

## Physics direction

Commit 007 completed a physics feasibility study and selected a hybrid approach using rigid groups and movable constraints. Experimental topology analysis and laboratory fixtures are not a production physics backend. Functional machinery, production physics and advanced mobility remain outstanding.

## Verification

Commit 008 reported:

- Successful Win64 Development Editor and Game builds.
- Final automation regression: 491 tests, zero failures, zero skips (8.883 seconds).
- 18 passing manual persistence checks and 15 passing integration checks before the final build verification.
- Final smoke test: eight manual checks passed, plus the automation regression above.

Packaging has not been verified. The project includes an interactive construction prototype but is not yet a playable MVP or a released product.

## Development

Requires Unreal Engine 5.6, Visual Studio 2022 with C++ tooling and Git on Windows. Open `MachineBuilder.uproject` or generate IDE project files, build `MachineBuilderEditor` (Win64 Development), and run the MachineBuilder automation suite in the editor. Verify the Game target as well before closing major development increments.

See [development notes](Docs/Development.md) and [changelog](CHANGELOG.md).

Detailed design and commercial planning are maintained separately. No open-source license is granted by this README. Third-party components remain subject to their respective terms.

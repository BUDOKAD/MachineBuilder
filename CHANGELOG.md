# Changelog

This file records development increments, not released product versions.

## Commit 008 - Interactive Workshop (2026-11-30)

- Add an interactive machine construction workshop, dedicated pawn and camera controls.
- Add catalogue search and selection, interactive placement and socket-based connections.
- Add part translation, rotation, removal, undo and redo.
- Add construction statistics for part count and total mass.
- Add editor-only import of MB_ static mesh sockets while preserving existing attachment metadata and unrelated attachment points.
- Add workshop visualization, local-axis debugging assets, example structural part and dedicated test level.
- Integrate machine design persistence into the workshop UI with named JSON saves, protected backups and explicit backup loading.
- Validate save names, reject failed loads without replacing the active construction, protect active editing operations and require confirmation before loading.
- Reset editing history after successful loading; verify persistence across editor restarts.
- Add UMG, Slate and SlateCore dependencies; disable unity builds for the runtime module.
- Verify Win64 Development Editor and Game builds.
- Extend the automation suite to 491 tests; final reported run: 491 passed, zero failures, zero skips, 8.883 seconds.
- Complete 18 manual persistence checks, 15 integration checks and eight final manual smoke checks.
- Packaging, production physics, functional machinery and advanced mobility remain outstanding.

## Commit 007 - Physics Feasibility (b815927)

- Added experimental mechanical topology analysis and 14 automation tests.
- Investigated rigid groups, joints, mass properties, collision mapping, structural splitting and wheeled mobility.
- Selected hybrid mechanical physics as the future production direction.
- Completed 15 corrected laboratory benchmark configurations; reported 481 passing automation tests.
- Deferred walking and climbing development in favor of the interactive workshop.

## Commit 006 - Machine Design Persistence (fa16b82)

- Add versioned JSON serialization and validated restoration with stable design identities.
- Preserve unavailable part definition references with recovery warnings.
- Validate document syntax, fields, UTF-8 encoding and storage paths.
- Prepare and verify temporary documents before publication; protect existing backups and unsupported documents.
- Provide explicit backup loading and structured recovery diagnostics.
- Extend editor automation coverage to 467 tests, with a reported passing run (0 failures, 0 skips).
- Interactive construction, modular physics and runtime/campaign persistence remain planned at this increment.

## Commit 005 - 1208d77 (2026-11-29)

- Add stable versioned part identities and catalogue lookup.
- Add independent design data, validation reports and atomic editing commands.
- Preserve topology identifiers in standalone graph conversion.
- Harden definition validation and protect template identity.
- Extend automation coverage to 141 tests; reported passing run.
- Persistence, interactive workshop and live actor synchronization remain planned at this increment.

## Commit 004 - ee86766 (2026-11-29)

- Add project overview and development notes.
- Record current implementation baseline and testing status.
- Maintain detailed design, architecture and engineering planning separately from this public repository.
- No intended gameplay or source changes in this increment.

## Commit 003 - 51a10df (2026-11-29)

- Per-part runtime durability and damage processing, including resistance, stage transitions and impact-angle/ricochet evaluation.
- Actor integration, visual damage synchronization and Blueprint notifications.
- Existing graph and hit-record foundations retained; automation suite reached 35 declared tests, with a reported passing run.

Earlier history is available in Git. This summary does not reconstruct unverified earlier commit contents.

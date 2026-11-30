# Changelog

This file records development increments, not released product versions.

## Unreleased — machine design persistence (Commit 006)
- Add versioned JSON serialization and validated restoration with stable design identities.
- Preserve unavailable part definition references with recovery warnings.
- Validate document syntax, fields, UTF-8 encoding and storage paths.
- Prepare and verify temporary documents before publication; protect existing backups and unsupported documents.
- Provide explicit backup loading and structured recovery diagnostics.
- Extend editor automation coverage to 467 tests, with a reported passing run (0 failures, 0 skips).
- Interactive construction, modular physics and runtime/campaign persistence remain planned.

## Commit 005 — 1208d77 (2026-11-29)
- Add stable versioned part identities and catalogue lookup.
- Add independent design data, validation reports and atomic editing commands.
- Preserve topology identifiers in standalone graph conversion.
- Harden definition validation and protect template identity.
- Extend automation coverage to 141 tests; reported passing run.
- Persistence, interactive workshop and live actor synchronization remain planned.

## Commit 004 — ee86766 (2026-11-29)
- Add project overview and development notes.
- Record current implementation baseline and testing status.
- Maintain detailed design, architecture and engineering planning separately from this public repository.
- No intended gameplay or source changes in this increment.

## Commit 003 — 51a10df (2026-11-29)
- Per-part runtime durability and damage processing, including resistance, stage transitions and impact-angle/ricochet evaluation.
- Actor integration, visual damage synchronization and Blueprint notifications.
- Existing graph and hit-record foundations retained; automation suite reached 35 declared tests, with a reported passing run.

Earlier history is available in Git. This summary does not reconstruct unverified earlier commit contents.


## Commit 007 - Implementation update

### Commit 007 - Physics feasibility

- Added experimental mechanical topology analysis and 14 automation tests.
- Investigated rigid groups, joints, mass properties, collision mapping, structural splitting and wheeled mobility.
- Selected hybrid mechanical physics as the future production direction.
- Completed 15 corrected laboratory benchmark configurations; reported 481 passing automation tests.
- Deferred walking and climbing development in favor of the interactive workshop.

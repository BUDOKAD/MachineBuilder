
#include "Persistence/MachineDesignRestoration.h"

#include "Design/MachineDesignValidator.h"
#include "Catalogue/MachinePartRegistry.h"

FMachineDesignPersistenceResult
FMachineDesignRestoration::Restore(
    const FMachineDesignRestorationData& Data,
    const FMachinePartRegistry& Registry,
    FMachineDesign& OutDesign
)
{
    using FResult = FMachineDesignPersistenceResult;
    using EStatus = EMachineDesignPersistenceStatus;

    // =================================================
    // EXECUTION REQUIREMENTS
    // =================================================

    if (!IsInGameThread())
    {
        return FResult::MakeFailure(
            EStatus::InvalidExecutionThread,
            FText::FromString(
                TEXT("Design restoration requires the game thread.")
            )
        );
    }

    // =================================================
    // SCHEMA VERSION
    // =================================================

    if (Data.SchemaVersion !=
        FMachineDesign::CurrentSchemaVersion)
    {
        return FResult::MakeFailure(
            EStatus::UnsupportedSchemaVersion,
            FText::FromString(
                TEXT("Unsupported machine design schema version.")
            ),
            TEXT("$.design.schemaVersion")
        );
    }

    // =================================================
    // CONSTRUCT TEMPORARY DESIGN
    // =================================================

    // Do not use CreateNew().
    // Restoration must preserve the original identity.

    FMachineDesign Candidate;

    Candidate.SchemaVersion =
        Data.SchemaVersion;

    Candidate.Identity =
        Data.Identity;

    Candidate.ParentRevisionID =
        Data.ParentRevisionID;

    Candidate.DisplayName =
        Data.DisplayName;

    Candidate.Description =
        Data.Description;

    // =================================================
    // VALIDATE METADATA
    // =================================================

    const FMachineDesignValidationReport MetadataReport =
        FMachineDesignValidator::ValidateMetadata(
            Candidate
        );

    if (MetadataReport.HasErrors())
    {
        FResult Result = FResult::MakeFailure(
            EStatus::InvalidDesign,
            FText::FromString(
                TEXT("Restored design metadata is invalid.")
            ),
            TEXT("$.design")
        );

        Result.ValidationReport = MetadataReport;

        return Result;
    }

    // =================================================
    // RESTORE TOPOLOGY
    // =================================================

    Candidate.Nodes =
        Data.Nodes;

    Candidate.Connections =
        Data.Connections;

    // All persistent node and connection identifiers
    // are preserved exactly as supplied.
    //
    // No editing commands are executed here.
    // Existing unresolved definitions must survive
    // restoration without being replaced or removed.

    // =================================================
    // COMPLETE DESIGN VALIDATION
    // =================================================

    const FMachineDesignValidationReport Report =
        FMachineDesignValidator::Validate(
            Candidate,
            Registry
        );

    if (Report.HasErrors())
    {
        FResult Result = FResult::MakeFailure(
            EStatus::ValidationFailed,
            FText::FromString(
                TEXT("Restored design failed validation.")
            ),
            TEXT("$.design")
        );

        Result.ValidationReport = Report;

        return Result;
    }

    // Missing definitions may produce warnings.
    // Warnings do not prevent restoration.

    // =================================================
    // PREPARE FINAL RESULT
    // =================================================

    FResult Result = FResult::MakeSuccess(
        Candidate.GetNodeCount(),
        Candidate.GetConnectionCount(),

        // Restoration is independent of the serialized
        // document size. The deserializer will provide it.
        0,

        Report
    );

    if (!Result.IsSuccess())
    {
        return Result;
    }

    // =================================================
    // ATOMIC OUTPUT PUBLICATION
    // =================================================

    // Replace the output only after the complete
    // candidate has passed validation.

    OutDesign = MoveTemp(Candidate);

    return Result;
}

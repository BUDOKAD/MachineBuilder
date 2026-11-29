#include "Design/MachineDesignResolver.h"

#include "Design/MachineDesign.h"
#include "Design/MachineDesignValidator.h"

#include "Catalogue/MachinePartRegistry.h"

#define LOCTEXT_NAMESPACE "MachineDesignResolver"

FMachineDesignResolutionReport
FMachineDesignResolver::Evaluate(
    const FMachineDesign& Design,
    const FMachinePartRegistry& Registry
)
{
    using EState = EMachineDesignResolutionState;

    FMachineDesignResolutionReport Report;

    // =================================================
    // EXECUTION REQUIREMENTS
    // =================================================

    if (!IsInGameThread())
    {
        Report.State =
            EState::InvalidExecutionThread;

        Report.Message = LOCTEXT(
            "InvalidExecutionThread",
            "Design resolution requires the game thread."
        );

        return Report;
    }

    // =================================================
    // INITIAL REPORT
    // =================================================

    Report.TotalNodeCount =
        Design.GetNodeCount();

    // Map each missing definition identity to its
    // group in the diagnostic report.
    //
    // The report preserves the order of the first
    // occurrence of each missing identity.

    TMap<
        FMachinePartDefinitionIdentity,
        int32
    > MissingDefinitionIndices;

    // =================================================
    // CATALOGUE AVAILABILITY
    // =================================================

    for (const FMachineDesignNode& Node :
         Design.GetNodes())
    {
        const FMachinePartDefinitionIdentity& Identity =
            Node.DefinitionIdentity;

        // Invalid identities are not recoverable
        // through catalogue registration.

        if (!Identity.IsValid())
        {
            ++Report.InvalidIdentityNodeCount;

            continue;
        }

        // Exact GUID and version lookup.
        // Never search for replacement versions.

        if (Registry.ContainsDefinition(Identity))
        {
            ++Report.AvailableDefinitionNodeCount;

            continue;
        }

        ++Report.MissingDefinitionNodeCount;

        // Group all nodes requiring the same missing
        // part definition.

        int32 GroupIndex = INDEX_NONE;

        if (const int32* ExistingIndex =
            MissingDefinitionIndices.Find(Identity))
        {
            GroupIndex = *ExistingIndex;
        }
        else
        {
            FMachineMissingDefinition Entry;

            Entry.DefinitionIdentity =
                Identity;

            GroupIndex =
                Report.MissingDefinitions.Add(
                    MoveTemp(Entry)
                );

            MissingDefinitionIndices.Add(
                Identity,
                GroupIndex
            );
        }

        Report.MissingDefinitions[GroupIndex]
            .AffectedNodeIDs.Add(
                Node.DesignNodeID
            );
    }

    // =================================================
    // COMPLETE DESIGN VALIDATION
    // =================================================

    // Reuse the existing validator.
    //
    // A definition may be available but invalid.
    // Newly available definitions may also expose
    // previously undetectable connection errors.

    Report.ValidationReport =
        FMachineDesignValidator::Validate(
            Design,
            Registry
        );

    // =================================================
    // CLASSIFY RESOLUTION STATE
    // =================================================

    // Validation errors always take precedence
    // over missing definition warnings.

    if (Report.ValidationReport.HasErrors() ||
        Report.InvalidIdentityNodeCount > 0)
    {
        Report.State =
            EState::Invalid;

        Report.Message = LOCTEXT(
            "InvalidDesign",
            "The machine design contains validation errors."
        );

        return Report;
    }

    // A design without known errors can still
    // require unavailable catalogue definitions.

    if (Report.HasMissingDefinitions())
    {
        Report.State =
            EState::ValidUnresolved;

        Report.Message = FText::Format(
            LOCTEXT(
                "UnresolvedDesign",
                "The machine design requires {0} unavailable part definitions affecting {1} nodes."
            ),
            FText::AsNumber(
                Report.GetMissingDefinitionCount()
            ),
            FText::AsNumber(
                Report.MissingDefinitionNodeCount
            )
        );

        return Report;
    }

    // All required identities are available
    // and the complete design has no errors.

    Report.State =
        EState::ValidResolved;

    Report.Message = LOCTEXT(
        "ResolvedDesign",
        "All required part definitions are available and the design has no validation errors."
    );

    return Report;
}

#undef LOCTEXT_NAMESPACE
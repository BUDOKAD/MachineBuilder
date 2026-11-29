#pragma once

#include "CoreMinimal.h"
#include "Identity/MachineIdentityTypes.h"
#include "Design/MachineDesignValidationTypes.h"
#include "MachineDesignResolutionTypes.generated.h"

/**
 * Current resolution state of a machine design
 * against a specific part registry.
 *
 * Resolution does not imply physical or functional
 * readiness of a machine.
 */
UENUM(BlueprintType)
enum class EMachineDesignResolutionState : uint8
{
    NotEvaluated,
    InvalidExecutionThread,
    Invalid,
    ValidUnresolved,
    ValidResolved
};

/**
 * Groups all design nodes requiring the same
 * unavailable part definition identity.
 */
USTRUCT(BlueprintType)
struct MACHINEBUILDER_API FMachineMissingDefinition
{
    GENERATED_BODY()

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Resolution"
    )
    FMachinePartDefinitionIdentity DefinitionIdentity;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Resolution"
    )
    TArray<FGuid> AffectedNodeIDs;

    int32 GetAffectedNodeCount() const
    {
        return AffectedNodeIDs.Num();
    }
};

/**
 * Read-only diagnostic snapshot of catalogue
 * availability and design validation.
 *
 * Must be recalculated after changes to the design
 * or part registry.
 */
USTRUCT(BlueprintType)
struct MACHINEBUILDER_API FMachineDesignResolutionReport
{
    GENERATED_BODY()

public:

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Resolution"
    )
    EMachineDesignResolutionState State =
        EMachineDesignResolutionState::NotEvaluated;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Resolution"
    )
    FText Message;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Resolution"
    )
    int32 TotalNodeCount = 0;

    // Nodes with a valid identity and an available
    // registry definition. Availability alone does
    // not guarantee that the definition is valid.
    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Resolution"
    )
    int32 AvailableDefinitionNodeCount = 0;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Resolution"
    )
    int32 MissingDefinitionNodeCount = 0;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Resolution"
    )
    int32 InvalidIdentityNodeCount = 0;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Resolution"
    )
    TArray<FMachineMissingDefinition> MissingDefinitions;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Resolution"
    )
    FMachineDesignValidationReport ValidationReport;

    bool WasEvaluated() const
    {
        return
            State ==
                EMachineDesignResolutionState::Invalid ||
            State ==
                EMachineDesignResolutionState::ValidUnresolved ||
            State ==
                EMachineDesignResolutionState::ValidResolved;
    }

    bool IsValidDesign() const
    {
        return
            State ==
                EMachineDesignResolutionState::ValidUnresolved ||
            State ==
                EMachineDesignResolutionState::ValidResolved;
    }

    bool IsFullyResolved() const
    {
        return
            State ==
                EMachineDesignResolutionState::ValidResolved;
    }

    bool HasMissingDefinitions() const
    {
        return !MissingDefinitions.IsEmpty();
    }

    bool HasValidationErrors() const
    {
        return ValidationReport.HasErrors();
    }

    int32 GetMissingDefinitionCount() const
    {
        return MissingDefinitions.Num();
    }

    const FMachineMissingDefinition* FindMissingDefinition(
        const FMachinePartDefinitionIdentity& Identity
    ) const
    {
        return MissingDefinitions.FindByPredicate(
            [&Identity](
                const FMachineMissingDefinition& Entry
            )
            {
                return Entry.DefinitionIdentity == Identity;
            }
        );
    }
};
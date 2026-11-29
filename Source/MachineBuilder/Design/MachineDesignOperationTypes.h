
#pragma once

#include "CoreMinimal.h"
#include "Design/MachineDesignValidationTypes.h"
#include "MachineDesignOperationTypes.generated.h"

/**
 * Describes the outcome of a design transaction.
 */
UENUM(BlueprintType)
enum class EMachineDesignOperationStatus : uint8
{
    NotExecuted,
    Success,
    EmptyTransaction,
    InvalidDesign,
    InvalidCommand,
    InvalidTarget,
    DuplicateIdentifier,
    MissingDefinition,
    ValidationFailed
};

/**
 * Result of executing one or more design commands.
 */
USTRUCT(BlueprintType)
struct MACHINEBUILDER_API FMachineDesignOperationResult
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Design|Operation")
    EMachineDesignOperationStatus Status =
        EMachineDesignOperationStatus::NotExecuted;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Design|Operation")
    FText Message;

    // INDEX_NONE indicates that no specific command
    // was identified as the cause of failure.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Design|Operation")
    int32 FailedCommandIndex = INDEX_NONE;

    // Number of commands committed to the original design.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Design|Operation")
    int32 AppliedCommandCount = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Design|Operation")
    FMachineDesignValidationReport ValidationReport;

    bool IsSuccess() const
    {
        return Status ==
            EMachineDesignOperationStatus::Success;
    }
};

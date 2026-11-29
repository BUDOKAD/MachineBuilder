
#pragma once

#include "CoreMinimal.h"
#include "Design/MachineDesign.h"
#include "Design/MachineDesignCommandTypes.h"
#include "Design/MachineDesignOperationTypes.h"

class FMachinePartRegistry;

/**
 * Controlled editing API for machine designs.
 *
 * All modifications are executed on a temporary candidate.
 * The original design is modified only after successful
 * execution and validation of the entire transaction.
 *
 * Must be executed on the game thread.
 */
class MACHINEBUILDER_API FMachineDesignOperations
{
public:

    /**
     * Executes a single design command atomically.
     */
    static FMachineDesignOperationResult ExecuteCommand(
        FMachineDesign& Design,
        const FMachineDesignCommand& Command,
        const FMachinePartRegistry& Registry
    );

    /**
     * Executes multiple design commands as one transaction.
     */
    static FMachineDesignOperationResult ExecuteTransaction(
        FMachineDesign& Design,
        const TArray<FMachineDesignCommand>& Commands,
        const FMachinePartRegistry& Registry
    );

private:

    /**
     * Applies a command to a temporary candidate.
     *
     * Does not commit modifications to the original design.
     */
    static bool ApplyCommand(
        FMachineDesign& Candidate,
        const FMachineDesignCommand& Command,
        const FMachinePartRegistry& Registry,
        FMachineDesignOperationResult& OutResult
    );

    static bool Fail(
        FMachineDesignOperationResult& OutResult,
        EMachineDesignOperationStatus Status,
        const FText& Message
    );
};

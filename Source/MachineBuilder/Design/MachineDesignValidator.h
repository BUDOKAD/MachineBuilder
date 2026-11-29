
#pragma once

#include "CoreMinimal.h"
#include "Design/MachineDesign.h"
#include "Design/MachineDesignValidationTypes.h"

class FMachinePartRegistry;

/**
 * Read-only validator for machine design data.
 *
 * Does not modify designs or part definitions.
 * Does not require actors or a world.
 *
 * Registry-dependent validation must run
 * on the game thread.
 */
class MACHINEBUILDER_API FMachineDesignValidator
{
public:

    static FMachineDesignValidationReport Validate(
        const FMachineDesign& Design,
        const FMachinePartRegistry& Registry
    );

    static FMachineDesignValidationReport ValidateMetadata(
        const FMachineDesign& Design
    );

    static FMachineDesignValidationReport ValidateTopology(
        const TArray<FMachineDesignNode>& Nodes,
        const TArray<FMachineDesignConnection>& Connections,
        const FMachinePartRegistry& Registry
    );

private:

    static bool IsValidNodeTransform(
        const FTransform& Transform
    );

    static bool IsValidConnectionType(
        EConnectionType ConnectionType
    );
};

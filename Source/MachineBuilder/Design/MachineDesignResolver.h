#pragma once

#include "CoreMinimal.h"
#include "Design/MachineDesignResolutionTypes.h"

struct FMachineDesign;
class FMachinePartRegistry;

/**
 * Evaluates machine design resolution against
 * the current part catalogue.
 *
 * Does not modify designs, definitions or registry.
 * Does not load assets.
 * Does not replace missing definition versions.
 * Does not construct runtime graphs or actors.
 *
 * All evaluations must execute on the game thread.
 */
class MACHINEBUILDER_API FMachineDesignResolver
{
public:

    static FMachineDesignResolutionReport Evaluate(
        const FMachineDesign& Design,
        const FMachinePartRegistry& Registry
    );
};
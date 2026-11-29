
#pragma once

#include "CoreMinimal.h"
#include "Persistence/MachineDesignPersistenceTypes.h"

struct FMachineDesign;
class FMachinePartRegistry;

/**
 * Serializes an independent machine design into
 * the versioned Machine Builder JSON format.
 *
 * Does not perform file operations.
 * Does not modify the source design.
 *
 * The output string remains unchanged on failure.
 * Missing catalogue definitions are non-fatal warnings.
 *
 * Must execute on the game thread.
 */
class MACHINEBUILDER_API FMachineDesignSerializer
{
public:

    static FMachineDesignPersistenceResult Serialize(
        const FMachineDesign& Design,
        const FMachinePartRegistry& Registry,
        FString& OutJson
    );
};

#pragma once

#include "CoreMinimal.h"
#include "Persistence/MachineDesignPersistenceTypes.h"

struct FMachineDesign;
class FMachinePartRegistry;

/**
 * Restores an existing machine design from a versioned
 * Machine Builder JSON document.
 *
 * Validates document syntax, schema, field values
 * and complete design topology.
 *
 * Preserves all persistent identifiers.
 * Missing catalogue definitions are non-fatal warnings.
 *
 * Does not perform file operations.
 * Does not modify the output design on failure.
 *
 * Must execute on the game thread.
 */
class MACHINEBUILDER_API FMachineDesignDeserializer
{
public:

    static FMachineDesignPersistenceResult Deserialize(
        const FString& Json,
        const FMachinePartRegistry& Registry,
        FMachineDesign& OutDesign
    );
};
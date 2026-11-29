
#pragma once

#include "CoreMinimal.h"
#include "Design/MachineDesign.h"
#include "Persistence/MachineDesignPersistenceTypes.h"

class FMachinePartRegistry;

/**
 * Temporary data used to restore an existing design.
 *
 * This structure is not a validated machine design.
 * Its contents must be validated before publication.
 *
 * Does not generate or replace persistent identifiers.
 */
struct MACHINEBUILDER_API FMachineDesignRestorationData
{
    int32 SchemaVersion =
        FMachineDesign::CurrentSchemaVersion;

    FMachineDesignIdentity Identity;

    FGuid ParentRevisionID;

    FString DisplayName;

    FString Description;

    TArray<FMachineDesignNode> Nodes;

    TArray<FMachineDesignConnection> Connections;
};

/**
 * Controlled restoration of an existing machine design.
 *
 * Preserves all supplied persistent identifiers.
 * Does not resolve missing definitions by substitution.
 * Does not construct runtime actors or machine graphs.
 *
 * Missing catalogue definitions are non-fatal warnings.
 *
 * The output design remains unchanged on failure.
 *
 * Must execute on the game thread.
 */
class MACHINEBUILDER_API FMachineDesignRestoration
{
public:

    static FMachineDesignPersistenceResult Restore(
        const FMachineDesignRestorationData& Data,
        const FMachinePartRegistry& Registry,
        FMachineDesign& OutDesign
    );
};

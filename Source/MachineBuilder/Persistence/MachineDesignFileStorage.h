#pragma once

#include "CoreMinimal.h"
#include "Persistence/MachineDesignPersistenceTypes.h"

struct FMachineDesign;
class FMachinePartRegistry;

/**
 * High-level machine design persistence API.
 *
 * Coordinates serialization, temporary file preparation,
 * backup creation, file replacement and loading.
 *
 * Accepts validated storage base names rather than
 * arbitrary filesystem paths.
 *
 * Loading a backup does not modify the main file.
 *
 * Missing catalogue definitions may produce warnings
 * without preventing successful persistence.
 *
 * Must execute on the game thread.
 *
 * Assumes a single writer and trusted storage directory.
 * File replacement is currently supported on Windows.
 */
class MACHINEBUILDER_API FMachineDesignFileStorage
{
public:

    /**
     * Saves a machine design.
     *
     * If an existing main file is present, its contents
     * are preserved as a backup before replacement.
     *
     * A successfully prepared temporary file may remain
     * available for recovery if the commit fails.
     */
    static FMachineDesignPersistenceResult Save(
        const FString& BaseName,
        const FMachineDesign& Design,
        const FMachinePartRegistry& Registry
    );

    /**
     * Loads the primary machine design document.
     *
     * Does not automatically fall back to the backup.
     * Output remains unchanged on failure.
     */
    static FMachineDesignPersistenceResult Load(
        const FString& BaseName,
        const FMachinePartRegistry& Registry,
        FMachineDesign& OutDesign
    );

    /**
     * Loads the previous saved version from backup.
     *
     * Does not modify the primary file or the backup.
     * Output remains unchanged on failure.
     */
    static FMachineDesignPersistenceResult LoadBackup(
        const FString& BaseName,
        const FMachinePartRegistry& Registry,
        FMachineDesign& OutDesign
    );
};
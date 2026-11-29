#pragma once

#include "CoreMinimal.h"
#include "Persistence/MachineDesignPersistenceTypes.h"

struct FMachineDesign;
class FMachinePartRegistry;

/**
 * Reads primary and backup machine design documents.
 *
 * Validates storage filenames, file size, UTF-8 encoding
 * and the complete JSON document.
 *
 * Missing catalogue definitions are non-fatal.
 *
 * Does not create, modify or delete files.
 * Does not automatically fall back to backup files.
 *
 * Output design remains unchanged on failure.
 * Must execute on the game thread.
 */
class MACHINEBUILDER_API FMachineDesignFileReader
{
public:

    static FMachineDesignPersistenceResult Load(
        const FString& BaseName,
        const FMachinePartRegistry& Registry,
        FMachineDesign& OutDesign
    );

    static FMachineDesignPersistenceResult LoadBackup(
        const FString& BaseName,
        const FMachinePartRegistry& Registry,
        FMachineDesign& OutDesign
    );

private:

    static FMachineDesignPersistenceResult LoadInternal(
        const FString& BaseName,
        const FMachinePartRegistry& Registry,
        FMachineDesign& OutDesign,
        bool bLoadBackup
    );

    static FMachineDesignPersistenceResult ReadBytes(
        const FString& FilePath,
        TArray<uint8>& OutBytes
    );
};
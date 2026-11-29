#pragma once

#include "CoreMinimal.h"
#include "Persistence/MachineDesignPersistenceTypes.h"
#include "Persistence/MachineDesignFilePaths.h"

struct FMachineDesign;
class FMachinePartRegistry;

/**
 * Prepares and verifies temporary machine design files.
 *
 * Does not replace existing design files.
 * Does not create or replace backup files.
 *
 * On success, the caller assumes responsibility
 * for the prepared temporary file.
 *
 * On failure, the writer attempts to remove
 * its own temporary file.
 *
 * Output paths remain unchanged on failure.
 *
 * Must execute on the game thread.
 */
class MACHINEBUILDER_API FMachineDesignFileWriter
{
public:

    static FMachineDesignPersistenceResult PrepareTemporaryFile(
        const FString& BaseName,
        const FMachineDesign& Design,
        const FMachinePartRegistry& Registry,
        FMachineDesignFilePathSet& OutPaths
    );

private:

    static FMachineDesignPersistenceResult WriteTemporaryBytes(
        const FMachineDesignFilePathSet& Paths,
        const TArray<uint8>& Bytes
    );

    static FMachineDesignPersistenceResult VerifyTemporaryBytes(
        const FString& FilePath,
        const TArray<uint8>& ExpectedBytes
    );
};
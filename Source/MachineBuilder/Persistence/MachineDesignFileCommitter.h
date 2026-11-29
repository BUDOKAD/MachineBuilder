#pragma once

#include "CoreMinimal.h"
#include "Persistence/MachineDesignPersistenceTypes.h"
#include "Persistence/MachineDesignFilePaths.h"

/**
 * Commits a previously prepared machine design file.
 *
 * Validates the prepared document before modifying
 * the main file or its backup.
 *
 * Preserves the previous valid main file byte-for-byte
 * as a backup before attempting replacement.
 *
 * Corrupted main documents are never copied to backup.
 * Existing backups are preserved in this situation.
 *
 * Unsupported or indeterminate existing main documents
 * are protected from replacement.
 *
 * Accepts paths produced by MachineDesignFileWriter.
 * Does not accept arbitrary filesystem destinations.
 *
 * On success, the prepared temporary file is consumed.
 *
 * On failure, the caller remains responsible for the
 * prepared temporary file, if it still exists.
 *
 * A retained temporary file is not necessarily valid
 * and must be inspected before recovery or retry.
 *
 * Assumes a single writer and a trusted storage directory.
 * Must execute on the game thread.
 */
class MACHINEBUILDER_API FMachineDesignFileCommitter
{
public:

    static FMachineDesignPersistenceResult CommitPreparedFile(
        const FString& BaseName,
        const FMachineDesignFilePathSet& PreparedPaths
    );

private:

    static bool ValidatePreparedPaths(
        const FString& BaseName,
        const FMachineDesignFilePathSet& PreparedPaths,
        FString& OutError
    );

    static FMachineDesignPersistenceResult PrepareBackup(
        const FMachineDesignFilePathSet& Paths
    );
};
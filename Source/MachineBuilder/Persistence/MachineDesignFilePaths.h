#pragma once

#include "CoreMinimal.h"
#include "Persistence/MachineDesignPersistenceTypes.h"

/**
 * Paths associated with a single machine design
 * storage operation.
 *
 * Temporary paths are unique to each operation.
 * This structure does not own any files.
 */
struct MACHINEBUILDER_API FMachineDesignFilePathSet
{
    FString RootDirectory;

    FString FileName;

    FString DesignFilePath;

    FString BackupFilePath;

    FString TemporaryFilePath;

    FString TemporaryBackupFilePath;
};

/**
 * Validates machine design storage names and builds
 * paths inside the project's dedicated save directory.
 *
 * Accepts base filenames, not arbitrary filesystem paths.
 *
 * Does not perform filesystem operations.
 * Output remains unchanged on failure.
 */
class MACHINEBUILDER_API FMachineDesignFilePaths
{
public:

    static constexpr int32 MaxBaseNameLength = 64;

    static constexpr int32 MaxFullPathLength = 259;

    static FString GetStorageDirectory();

    static bool ValidateBaseName(
        const FString& BaseName,
        FString& OutError
    );

    static FMachineDesignPersistenceResult BuildPaths(
        const FString& BaseName,
        FMachineDesignFilePathSet& OutPaths
    );

private:

    static bool IsAllowedCharacter(TCHAR Character);

    static bool IsReservedDeviceName(
        const FString& BaseName
    );
};
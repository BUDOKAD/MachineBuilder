#include "Persistence/MachineDesignFileStorage.h"

#include "Persistence/MachineDesignFilePaths.h"
#include "Persistence/MachineDesignFileWriter.h"
#include "Persistence/MachineDesignFileCommitter.h"
#include "Persistence/MachineDesignFileReader.h"

#include "Design/MachineDesign.h"
#include "Catalogue/MachinePartRegistry.h"

#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformFile.h"

namespace MachineDesignFileStoragePrivate
{
    using FResult = FMachineDesignPersistenceResult;
    using EStatus = EMachineDesignPersistenceStatus;

    static FResult Fail(
        EStatus Status,
        const FString& Message)
    {
        return FResult::MakeFailure(
            Status,
            FText::FromString(Message)
        );
    }
}

// =========================================================
// SAVE MACHINE DESIGN
// =========================================================

FMachineDesignPersistenceResult
FMachineDesignFileStorage::Save(
    const FString& BaseName,
    const FMachineDesign& Design,
    const FMachinePartRegistry& Registry)
{
    using namespace MachineDesignFileStoragePrivate;

    // ---------------------------------------------
    // EXECUTION REQUIREMENTS
    // ---------------------------------------------

    if (!IsInGameThread())
    {
        return Fail(
            EStatus::InvalidExecutionThread,
            TEXT("Machine design saving requires the game thread.")
        );
    }

#if !PLATFORM_WINDOWS

    // Reject unsupported platforms before creating
    // any temporary files.

    return Fail(
        EStatus::FileReplaceFailed,
        TEXT("Machine design file saving is not supported on this platform.")
    );

#endif

    // ---------------------------------------------
    // PREPARE VERIFIED TEMPORARY DOCUMENT
    // ---------------------------------------------

    FMachineDesignFilePathSet Paths;

    FResult PrepareResult =
        FMachineDesignFileWriter::PrepareTemporaryFile(
            BaseName,
            Design,
            Registry,
            Paths
        );

    if (!PrepareResult.IsSuccess())
    {
        return PrepareResult;
    }

    // ---------------------------------------------
    // BACKUP AND COMMIT
    // ---------------------------------------------

    FResult CommitResult =
        FMachineDesignFileCommitter::CommitPreparedFile(
            BaseName,
            Paths
        );

    if (!CommitResult.IsSuccess())
    {
        IPlatformFile& PlatformFile =
            FPlatformFileManager::Get().GetPlatformFile();

        // Retain the verified temporary file
        // if replacement fails.
        //
        // Never automatically overwrite or delete
        // the main document during failure handling.

        if (PlatformFile.FileExists(
                *Paths.TemporaryFilePath))
        {
            CommitResult.Message = FText::FromString(
                FString::Printf(
                    TEXT("%s Prepared document retained for recovery: %s"),
                    *CommitResult.Message.ToString(),
                    *Paths.TemporaryFilePath
                )
            );
        }

        // A retained document may require additional
        // validation before it can be recovered.

        if (PlatformFile.FileExists(
                *Paths.TemporaryFilePath))
        {
            CommitResult.RecoveryFilePath =
                Paths.TemporaryFilePath;
        }

        return CommitResult;
    }

    // ---------------------------------------------
    // PUBLISH FINAL SUCCESS RESULT
    // ---------------------------------------------

    // Use the original preparation result to preserve:
    //
    // - SuccessWithWarnings
    // - Validation report
    // - Node count
    // - Connection count
    // - Serialized JSON payload size
    //
    // Replace the temporary path with the final
    // committed document path.

    // Preserve warnings produced during either
    // document preparation or file replacement.

    if (CommitResult.HasWarnings())
    {
        PrepareResult.Status =
            EStatus::SuccessWithWarnings;
    }

    PrepareResult.FilePath =
        CommitResult.FilePath;

    PrepareResult.bBackupUpdated =
        CommitResult.bBackupUpdated;

    PrepareResult.bBackupPreserved =
        CommitResult.bBackupPreserved;

    PrepareResult.Message =
        FText::FromString(
            FString::Printf(
                TEXT("%s %s"),
                *CommitResult.Message.ToString(),
                *PrepareResult.Message.ToString()
            )
        );

    return PrepareResult;
}

// =========================================================
// LOAD PRIMARY MACHINE DESIGN
// =========================================================

FMachineDesignPersistenceResult
FMachineDesignFileStorage::Load(
    const FString& BaseName,
    const FMachinePartRegistry& Registry,
    FMachineDesign& OutDesign)
{
    return FMachineDesignFileReader::Load(
        BaseName,
        Registry,
        OutDesign
    );
}

// =========================================================
// LOAD BACKUP MACHINE DESIGN
// =========================================================

FMachineDesignPersistenceResult
FMachineDesignFileStorage::LoadBackup(
    const FString& BaseName,
    const FMachinePartRegistry& Registry,
    FMachineDesign& OutDesign)
{
    return FMachineDesignFileReader::LoadBackup(
        BaseName,
        Registry,
        OutDesign
    );
}
#include "Persistence/MachineDesignFileCommitter.h"

#include "Persistence/MachineDesignJsonSchema.h"
#include "Persistence/MachineDesignDocumentInspector.h"

#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformFile.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace MachineDesignFileCommitterPrivate
{
    using FResult = FMachineDesignPersistenceResult;
    using EStatus = EMachineDesignPersistenceStatus;
    using FSchema = FMachineDesignJsonSchema;

    static FResult Fail(
        EStatus Status,
        const FString& Message,
        const FString& FilePath = FString())
    {
        FResult Result =
            FResult::MakeFailure(
                Status,
                FText::FromString(Message)
            );

        Result.FilePath = FilePath;

        return Result;
    }

    static FResult Success(
        const FString& Message,
        const FString& FilePath,
        int64 Size)
    {
        FResult Result;

        Result.Status = EStatus::Success;

        Result.Message =
            FText::FromString(Message);

        Result.FilePath = FilePath;

        Result.JsonSizeBytes = Size;

        return Result;
    }

    // =================================================
    // NATIVE FILE REPLACEMENT
    // =================================================

    static bool MoveWithinStorage(
        const FString& Source,
        const FString& Destination,
        bool bReplaceExisting,
        FString& OutError)
    {
        OutError.Reset();

#if PLATFORM_WINDOWS

        DWORD Flags = MOVEFILE_WRITE_THROUGH;

        if (bReplaceExisting)
        {
            Flags |= MOVEFILE_REPLACE_EXISTING;
        }

        FString NativeSource = Source;
        FString NativeDestination = Destination;

        NativeSource.ReplaceInline(
            TEXT("/"),
            TEXT("\\")
        );

        NativeDestination.ReplaceInline(
            TEXT("/"),
            TEXT("\\")
        );

        // No MOVEFILE_COPY_ALLOWED.
        // Do not silently fall back to copy and delete.

        if (::MoveFileExW(
                *NativeSource,
                *NativeDestination,
                Flags) == 0)
        {
            const DWORD ErrorCode =
                ::GetLastError();

            OutError = FString::Printf(
                TEXT("Native file replacement failed. Windows error: %lu."),
                static_cast<unsigned long>(ErrorCode)
            );

            return false;
        }

        return true;

#else

        OutError =
            TEXT("Native file replacement is not implemented on this platform.");

        return false;

#endif
    }

    // =================================================
    // BOUNDED FILE READING
    // =================================================

    static bool ReadBoundedBytes(
        IPlatformFile& PlatformFile,
        const FString& Path,
        TArray<uint8>& OutBytes,
        FString& OutError)
    {
        OutError.Reset();

        TUniquePtr<IFileHandle> Handle(
            PlatformFile.OpenRead(
                *Path,
                false
            )
        );

        if (!Handle)
        {
            OutError =
                TEXT("Unable to open source file.");

            return false;
        }

        const int64 Size =
            Handle->Size();

        if (Size < 0 ||
            Size > FSchema::MaxJsonSizeBytes ||
            Size > MAX_int32)
        {
            OutError =
                TEXT("Source file has an unsupported size.");

            return false;
        }

        TArray<uint8> Candidate;

        Candidate.SetNumUninitialized(
            static_cast<int32>(Size)
        );

        if (Size > 0 &&
            !Handle->Read(
                Candidate.GetData(),
                Size))
        {
            OutError =
                TEXT("Unable to read complete source file.");

            return false;
        }

        if (Handle->Tell() != Size ||
            Handle->Size() != Size)
        {
            OutError =
                TEXT("Source file changed during reading.");

            return false;
        }

        Handle.Reset();

        OutBytes = MoveTemp(Candidate);

        return true;
    }

    // =================================================
    // TEMPORARY BACKUP VERIFICATION
    // =================================================

    static bool VerifyBytes(
        IPlatformFile& PlatformFile,
        const FString& Path,
        const TArray<uint8>& Expected,
        FString& OutError)
    {
        OutError.Reset();

        TUniquePtr<IFileHandle> Handle(
            PlatformFile.OpenRead(
                *Path,
                false
            )
        );

        if (!Handle)
        {
            OutError =
                TEXT("Unable to reopen temporary backup.");

            return false;
        }

        const int64 Size =
            static_cast<int64>(
                Expected.Num()
            );

        if (Handle->Size() != Size)
        {
            OutError =
                TEXT("Temporary backup size mismatch.");

            return false;
        }

        constexpr int32 ChunkSize =
            64 * 1024;

        TArray<uint8> Buffer;

        Buffer.SetNumUninitialized(
            ChunkSize
        );

        int64 Offset = 0;

        while (Offset < Size)
        {
            const int64 Count =
                FMath::Min<int64>(
                    Size - Offset,
                    ChunkSize
                );

            if (!Handle->Read(
                    Buffer.GetData(),
                    Count))
            {
                OutError =
                    TEXT("Unable to verify backup bytes.");

                return false;
            }

            if (FMemory::Memcmp(
                    Buffer.GetData(),
                    Expected.GetData() + Offset,
                    static_cast<SIZE_T>(Count)) != 0)
            {
                OutError =
                    TEXT("Temporary backup content mismatch.");

                return false;
            }

            Offset += Count;
        }

        if (Handle->Tell() != Size ||
            Handle->Size() != Size)
        {
            OutError =
                TEXT("Temporary backup changed during verification.");

            return false;
        }

        return true;
    }

    // =================================================
    // CLEANUP
    // =================================================

    static void CleanupOwnedFile(
        IPlatformFile& PlatformFile,
        const FString& Path,
        FResult& Result)
    {
        if (PlatformFile.FileExists(*Path) &&
            !PlatformFile.DeleteFile(*Path))
        {
            Result.Message = FText::FromString(
                FString::Printf(
                    TEXT("%s Cleanup failed: %s"),
                    *Result.Message.ToString(),
                    *Path
                )
            );
        }
    }
}

// =========================================================
// PREPARED PATH VALIDATION
// =========================================================

bool FMachineDesignFileCommitter::ValidatePreparedPaths(
    const FString& BaseName,
    const FMachineDesignFilePathSet& PreparedPaths,
    FString& OutError)
{
    OutError.Reset();

    FMachineDesignFilePathSet Expected;

    const FMachineDesignPersistenceResult PathResult =
        FMachineDesignFilePaths::BuildPaths(
            BaseName,
            Expected
        );

    if (!PathResult.IsSuccess())
    {
        OutError =
            PathResult.Message.ToString();

        return false;
    }

    // Validate all stable paths against the canonical
    // paths generated by the existing path system.

    if (PreparedPaths.RootDirectory !=
            Expected.RootDirectory ||
        PreparedPaths.FileName !=
            Expected.FileName ||
        PreparedPaths.DesignFilePath !=
            Expected.DesignFilePath ||
        PreparedPaths.BackupFilePath !=
            Expected.BackupFilePath)
    {
        OutError =
            TEXT("Prepared paths do not match canonical storage paths.");

        return false;
    }

    const FString Prefix =
        Expected.DesignFilePath +
        TEXT(".");

    const FString Suffix =
        TEXT(".tmp");

    const FString& Temporary =
        PreparedPaths.TemporaryFilePath;

    if (!Temporary.StartsWith(
            Prefix,
            ESearchCase::CaseSensitive) ||
        !Temporary.EndsWith(
            Suffix,
            ESearchCase::CaseSensitive))
    {
        OutError =
            TEXT("Invalid prepared temporary file path.");

        return false;
    }

    // Exactly 32 hexadecimal GUID characters.

    const int32 ExpectedLength =
        Prefix.Len() +
        32 +
        Suffix.Len();

    if (Temporary.Len() != ExpectedLength)
    {
        OutError =
            TEXT("Invalid temporary operation identifier length.");

        return false;
    }

    const FString OperationID =
        Temporary.Mid(
            Prefix.Len(),
            32
        );

    FGuid ParsedID;

    if (!FGuid::ParseExact(
            OperationID,
            EGuidFormats::Digits,
            ParsedID) ||
        !ParsedID.IsValid())
    {
        OutError =
            TEXT("Invalid temporary operation GUID.");

        return false;
    }

    const FString CanonicalOperationID =
        ParsedID.ToString(
            EGuidFormats::Digits
        ).ToLower();

    if (!OperationID.Equals(
            CanonicalOperationID,
            ESearchCase::CaseSensitive))
    {
        OutError =
            TEXT("Temporary operation GUID is not canonical.");

        return false;
    }

    const FString ExpectedTemporary =
        Expected.DesignFilePath +
        TEXT(".") +
        CanonicalOperationID +
        TEXT(".tmp");

    const FString ExpectedTemporaryBackup =
        Expected.BackupFilePath +
        TEXT(".") +
        CanonicalOperationID +
        TEXT(".tmp");

    if (!Temporary.Equals(
            ExpectedTemporary,
            ESearchCase::CaseSensitive) ||
        !PreparedPaths.TemporaryBackupFilePath.Equals(
            ExpectedTemporaryBackup,
            ESearchCase::CaseSensitive))
    {
        OutError =
            TEXT("Temporary paths do not belong to the same operation.");

        return false;
    }

    if (Temporary.Len() >
            FMachineDesignFilePaths::MaxFullPathLength ||
        PreparedPaths.TemporaryBackupFilePath.Len() >
            FMachineDesignFilePaths::MaxFullPathLength)
    {
        OutError =
            TEXT("Prepared temporary path is too long.");

        return false;
    }

    return true;
}

// =========================================================
// BACKUP PREPARATION AND COMMIT
// =========================================================

FMachineDesignPersistenceResult
FMachineDesignFileCommitter::PrepareBackup(
    const FMachineDesignFilePathSet& Paths)
{
    using namespace MachineDesignFileCommitterPrivate;

    IPlatformFile& PlatformFile =
        FPlatformFileManager::Get().GetPlatformFile();

    const FString& TemporaryBackup =
        Paths.TemporaryBackupFilePath;

    // Never overwrite a pre-existing temporary entry.

    if (PlatformFile.FileExists(*TemporaryBackup) ||
        PlatformFile.DirectoryExists(*TemporaryBackup))
    {
        return Fail(
            EStatus::FileBackupFailed,
            TEXT("Temporary backup path is already occupied."),
            TemporaryBackup
        );
    }

    // ---------------------------------------------
    // READ PREVIOUS MAIN FILE
    // ---------------------------------------------

    TArray<uint8> OriginalBytes;

    FString Error;

    if (!ReadBoundedBytes(
            PlatformFile,
            Paths.DesignFilePath,
            OriginalBytes,
            Error))
    {
        return Fail(
            EStatus::FileBackupFailed,
            Error,
            Paths.DesignFilePath
        );
    }

    // ---------------------------------------------
    // INSPECT EXISTING DOCUMENT
    // ---------------------------------------------

    const FMachineDesignDocumentInspection Inspection =
        FMachineDesignDocumentInspector::Inspect(
            OriginalBytes
        );

    if (Inspection.RequiresProtection())
    {
        FResult Result =
            Inspection.Diagnostic;

        Result.FilePath =
            Paths.DesignFilePath;

        Result.Message = FText::FromString(
            FString::Printf(
                TEXT("Existing machine design is protected from replacement. %s"),
                *Inspection.Diagnostic.Message.ToString()
            )
        );

        return Result;
    }

    if (Inspection.IsCorrupted())
    {
        // Never replace an existing backup with
        // bytes from a corrupted main document.

        const bool bBackupExists =
            PlatformFile.FileExists(
                *Paths.BackupFilePath
            );

        FResult Result;

        Result.Status =
            EStatus::SuccessWithWarnings;

        Result.FilePath =
            Paths.DesignFilePath;

        Result.FieldPath =
            Inspection.Diagnostic.FieldPath;

        Result.bBackupPreserved =
            bBackupExists;

        Result.Message = FText::FromString(
            FString::Printf(
                TEXT("%s Existing main document failed inspection: %s"),
                bBackupExists
                    ? TEXT("Existing backup preserved.")
                    : TEXT("Backup creation skipped."),
                *Inspection.Diagnostic.Message.ToString()
            )
        );

        return Result;
    }

    // Preserve validated previous contents byte-for-byte.
    // Do not normalize or rewrite old JSON.

    TUniquePtr<IFileHandle> Handle(
        PlatformFile.OpenWrite(
            *TemporaryBackup,
            false,
            false
        )
    );

    if (!Handle)
    {
        return Fail(
            EStatus::FileBackupFailed,
            TEXT("Unable to create temporary backup."),
            TemporaryBackup
        );
    }

    auto FailAndCleanup = [&](
        const FString& Message)
    {
        Handle.Reset();

        FResult Result =
            Fail(
                EStatus::FileBackupFailed,
                Message,
                TemporaryBackup
            );

        CleanupOwnedFile(
            PlatformFile,
            TemporaryBackup,
            Result
        );

        return Result;
    };

    // ---------------------------------------------
    // WRITE BACKUP
    // ---------------------------------------------

    const int64 Size =
        static_cast<int64>(
            OriginalBytes.Num()
        );

    if (Size > 0 &&
        !Handle->Write(
            OriginalBytes.GetData(),
            Size))
    {
        return FailAndCleanup(
            TEXT("Unable to write complete temporary backup.")
        );
    }

    if (Handle->Tell() != Size)
    {
        return FailAndCleanup(
            TEXT("Temporary backup write position is incorrect.")
        );
    }

    if (!Handle->Flush(true))
    {
        return FailAndCleanup(
            TEXT("Unable to flush temporary backup.")
        );
    }

    Handle.Reset();

    // ---------------------------------------------
    // VERIFY BACKUP CONTENTS
    // ---------------------------------------------

    if (!VerifyBytes(
            PlatformFile,
            TemporaryBackup,
            OriginalBytes,
            Error))
    {
        return FailAndCleanup(Error);
    }

    // ---------------------------------------------
    // PUBLISH BACKUP
    // ---------------------------------------------

    const bool bBackupExists =
        PlatformFile.FileExists(
            *Paths.BackupFilePath
        );

    if (!MoveWithinStorage(
            TemporaryBackup,
            Paths.BackupFilePath,
            bBackupExists,
            Error))
    {
        return FailAndCleanup(Error);
    }

    FResult Result =
        Success(
            TEXT("Previous machine design backed up successfully."),
            Paths.BackupFilePath,
            Size
        );

    Result.bBackupUpdated = true;

    return Result;
}

// =========================================================
// PUBLIC COMMIT API
// =========================================================

FMachineDesignPersistenceResult
FMachineDesignFileCommitter::CommitPreparedFile(
    const FString& BaseName,
    const FMachineDesignFilePathSet& PreparedPaths)
{
    using namespace MachineDesignFileCommitterPrivate;

    // ---------------------------------------------
    // EXECUTION REQUIREMENTS
    // ---------------------------------------------

    if (!IsInGameThread())
    {
        return Fail(
            EStatus::InvalidExecutionThread,
            TEXT("Machine design file commit requires the game thread.")
        );
    }

    FString Error;

    if (!ValidatePreparedPaths(
            BaseName,
            PreparedPaths,
            Error))
    {
        return Fail(
            EStatus::InvalidFilePath,
            Error
        );
    }

#if !PLATFORM_WINDOWS

    return Fail(
        EStatus::FileReplaceFailed,
        TEXT("Machine design file commit is not supported on this platform."),
        PreparedPaths.DesignFilePath
    );

#endif

    IPlatformFile& PlatformFile =
        FPlatformFileManager::Get().GetPlatformFile();

    // ---------------------------------------------
    // REJECT DIRECTORY COLLISIONS
    // ---------------------------------------------

    if (PlatformFile.DirectoryExists(
            *PreparedPaths.DesignFilePath) ||
        PlatformFile.DirectoryExists(
            *PreparedPaths.BackupFilePath) ||
        PlatformFile.DirectoryExists(
            *PreparedPaths.TemporaryFilePath))
    {
        return Fail(
            EStatus::InvalidFilePath,
            TEXT("A machine design storage path refers to a directory."),
            PreparedPaths.DesignFilePath
        );
    }

    // ---------------------------------------------
    // CHECK PREPARED TEMPORARY FILE
    // ---------------------------------------------

    if (!PlatformFile.FileExists(
            *PreparedPaths.TemporaryFilePath))
    {
        return Fail(
            EStatus::FileNotFound,
            TEXT("Prepared temporary design file was not found."),
            PreparedPaths.TemporaryFilePath
        );
    }

    if (PlatformFile.FileExists(
            *PreparedPaths.TemporaryBackupFilePath) ||
        PlatformFile.DirectoryExists(
            *PreparedPaths.TemporaryBackupFilePath))
    {
        return Fail(
            EStatus::FileBackupFailed,
            TEXT("Temporary backup path is already occupied."),
            PreparedPaths.TemporaryBackupFilePath
        );
    }

    const int64 PreparedSize =
        PlatformFile.FileSize(
            *PreparedPaths.TemporaryFilePath
        );

    if (PreparedSize < 0)
    {
        return Fail(
            EStatus::FileReadFailed,
            TEXT("Unable to determine prepared file size."),
            PreparedPaths.TemporaryFilePath
        );
    }

    if (PreparedSize == 0)
    {
        return Fail(
            EStatus::InvalidJson,
            TEXT("Prepared temporary file is empty."),
            PreparedPaths.TemporaryFilePath
        );
    }

    if (PreparedSize > FSchema::MaxJsonSizeBytes)
    {
        return Fail(
            EStatus::LimitExceeded,
            TEXT("Prepared temporary file exceeds the size limit."),
            PreparedPaths.TemporaryFilePath
        );
    }

    // ---------------------------------------------
    // INSPECT PREPARED DOCUMENT
    // ---------------------------------------------

    {
        TArray<uint8> PreparedBytes;

        if (!ReadBoundedBytes(
                PlatformFile,
                PreparedPaths.TemporaryFilePath,
                PreparedBytes,
                Error))
        {
            return Fail(
                EStatus::FileReadFailed,
                FString::Printf(
                    TEXT("Unable to inspect prepared document. %s"),
                    *Error
                ),
                PreparedPaths.TemporaryFilePath
            );
        }

        // Detect a size change between the initial
        // file check and the bounded read.

        if (static_cast<int64>(PreparedBytes.Num()) !=
                PreparedSize)
        {
            return Fail(
                EStatus::FileReadFailed,
                TEXT("Prepared document size changed before inspection."),
                PreparedPaths.TemporaryFilePath
            );
        }

        const FMachineDesignDocumentInspection Inspection =
            FMachineDesignDocumentInspector::Inspect(
                PreparedBytes
            );

        if (!Inspection.IsValidDocument())
        {
            FResult Result =
                Inspection.Diagnostic;

            Result.FilePath =
                PreparedPaths.TemporaryFilePath;

            Result.Message = FText::FromString(
                FString::Printf(
                    TEXT("Prepared document rejected before commit. %s"),
                    *Inspection.Diagnostic.Message.ToString()
                )
            );

            return Result;
        }

        // The inspected document is valid.
        //
        // Release temporary inspection memory before
        // reading and processing the previous main file.
    }

    // ---------------------------------------------
    // CHECK EXISTING MAIN FILE
    // ---------------------------------------------

    const bool bMainExists =
        PlatformFile.FileExists(
            *PreparedPaths.DesignFilePath
        );

    // ---------------------------------------------
    // PRESERVE PREVIOUS VERSION
    // ---------------------------------------------

    FResult BackupResult;

    bool bBackupPublished = false;
    bool bBackupSkipped = false;

    if (bMainExists)
    {
        BackupResult =
            PrepareBackup(
                PreparedPaths
            );

        if (!BackupResult.IsSuccess())
        {
            // Do not attempt main file replacement.

            return BackupResult;
        }

        bBackupSkipped =
            BackupResult.Status ==
                EStatus::SuccessWithWarnings;

        bBackupPublished =
            !bBackupSkipped;
    }

    // ---------------------------------------------
    // PUBLISH NEW MAIN FILE
    // ---------------------------------------------

    if (!MoveWithinStorage(
            PreparedPaths.TemporaryFilePath,
            PreparedPaths.DesignFilePath,
            bMainExists,
            Error))
    {
        if (bBackupPublished)
        {
            Error +=
                TEXT(" The previous main file was backed up before replacement was attempted.");
        }
        else if (bBackupSkipped)
        {
            Error += FString::Printf(
                TEXT(" %s"),
                *BackupResult.Message.ToString()
            );
        }

        FResult Result =
            Fail(
                EStatus::FileReplaceFailed,
                Error,
                PreparedPaths.DesignFilePath
            );

        Result.bBackupUpdated =
            BackupResult.bBackupUpdated;

        Result.bBackupPreserved =
            BackupResult.bBackupPreserved;

        return Result;
    }

    // ---------------------------------------------
    // SUCCESS
    // ---------------------------------------------

    if (bBackupSkipped)
    {
        FResult Result =
            Success(
                FString::Printf(
                    TEXT("Machine design replaced successfully. %s"),
                    *BackupResult.Message.ToString()
                ),
                PreparedPaths.DesignFilePath,
                PreparedSize
            );

        Result.Status =
            EStatus::SuccessWithWarnings;

        Result.bBackupUpdated =
            BackupResult.bBackupUpdated;

        Result.bBackupPreserved =
            BackupResult.bBackupPreserved;

        return Result;
    }

    FResult Result =
        Success(
            bMainExists
                ? TEXT("Machine design replaced and previous version backed up.")
                : TEXT("Machine design saved successfully."),
            PreparedPaths.DesignFilePath,
            PreparedSize
        );

    Result.bBackupUpdated =
        BackupResult.bBackupUpdated;

    Result.bBackupPreserved =
        BackupResult.bBackupPreserved;

    return Result;
}
#include "Persistence/MachineDesignFileWriter.h"

#include "Persistence/MachineDesignSerializer.h"
#include "Persistence/MachineDesignUtf8Codec.h"
#include "Persistence/MachineDesignJsonSchema.h"

#include "Design/MachineDesign.h"
#include "Catalogue/MachinePartRegistry.h"

#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformFile.h"

namespace MachineDesignFileWriterPrivate
{
    using FResult = FMachineDesignPersistenceResult;
    using EStatus = EMachineDesignPersistenceStatus;
    using FSchema = FMachineDesignJsonSchema;

    // =================================================
    // ERROR HANDLING
    // =================================================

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

    // =================================================
    // TEMPORARY FILE CLEANUP
    // =================================================

    static void CleanupTemporaryFile(
        IPlatformFile& PlatformFile,
        const FString& FilePath,
        FResult& Result)
    {
        if (!PlatformFile.FileExists(*FilePath))
        {
            return;
        }

        if (!PlatformFile.DeleteFile(*FilePath))
        {
            Result.Message = FText::FromString(
                FString::Printf(
                    TEXT("%s Temporary file cleanup failed: %s"),
                    *Result.Message.ToString(),
                    *FilePath
                )
            );
        }
    }
}

// =========================================================
// TEMPORARY FILE VERIFICATION
// =========================================================

FMachineDesignPersistenceResult
FMachineDesignFileWriter::VerifyTemporaryBytes(
    const FString& FilePath,
    const TArray<uint8>& ExpectedBytes)
{
    using namespace MachineDesignFileWriterPrivate;

    IPlatformFile& PlatformFile =
        FPlatformFileManager::Get().GetPlatformFile();

    // ---------------------------------------------
    // OPEN WRITTEN FILE
    // ---------------------------------------------

    TUniquePtr<IFileHandle> Handle(
        PlatformFile.OpenRead(
            *FilePath,
            false
        )
    );

    if (!Handle)
    {
        return Fail(
            EStatus::FileReadFailed,
            TEXT("Unable to reopen temporary design file."),
            FilePath
        );
    }

    // ---------------------------------------------
    // VERIFY FILE SIZE
    // ---------------------------------------------

    const int64 ExpectedSize =
        static_cast<int64>(
            ExpectedBytes.Num()
        );

    const int64 ActualSize =
        Handle->Size();

    if (ActualSize != ExpectedSize)
    {
        return Fail(
            EStatus::FileWriteFailed,
            TEXT("Temporary design file size does not match expected size."),
            FilePath
        );
    }

    // ---------------------------------------------
    // PREPARE VERIFICATION BUFFER
    // ---------------------------------------------

    // Compare file contents in bounded chunks.
    // Avoid allocating a second complete document.

    constexpr int32 ChunkSize =
        64 * 1024;

    TArray<uint8> Buffer;

    Buffer.SetNumUninitialized(
        ChunkSize
    );

    int64 Offset = 0;

    // ---------------------------------------------
    // VERIFY EVERY WRITTEN BYTE
    // ---------------------------------------------

    while (Offset < ExpectedSize)
    {
        const int64 Remaining =
            ExpectedSize - Offset;

        const int64 BytesToRead =
            FMath::Min<int64>(
                Remaining,
                ChunkSize
            );

        if (!Handle->Read(
                Buffer.GetData(),
                BytesToRead))
        {
            return Fail(
                EStatus::FileReadFailed,
                TEXT("Unable to verify temporary design file contents."),
                FilePath
            );
        }

        if (FMemory::Memcmp(
                Buffer.GetData(),
                ExpectedBytes.GetData() + Offset,
                static_cast<SIZE_T>(BytesToRead)
            ) != 0)
        {
            return Fail(
                EStatus::FileWriteFailed,
                FString::Printf(
                    TEXT("Temporary design file contents differ from expected bytes in chunk at offset %lld."),
                    static_cast<long long>(Offset)
                ),
                FilePath
            );
        }

        Offset += BytesToRead;
    }

    // ---------------------------------------------
    // FINAL HANDLE VERIFICATION
    // ---------------------------------------------

    if (Handle->Tell() != ExpectedSize ||
        Handle->Size() != ExpectedSize)
    {
        return Fail(
            EStatus::FileReadFailed,
            TEXT("Temporary file changed during verification."),
            FilePath
        );
    }

    Handle.Reset();

    // ---------------------------------------------
    // SUCCESS RESULT
    // ---------------------------------------------

    FResult Result;

    Result.Status =
        EStatus::Success;

    Result.Message =
        FText::FromString(
            TEXT("Temporary design file verified successfully.")
        );

    Result.FilePath =
        FilePath;

    Result.JsonSizeBytes =
        ExpectedSize;

    return Result;
}

// =========================================================
// TEMPORARY FILE WRITING
// =========================================================

FMachineDesignPersistenceResult
FMachineDesignFileWriter::WriteTemporaryBytes(
    const FMachineDesignFilePathSet& Paths,
    const TArray<uint8>& Bytes)
{
    using namespace MachineDesignFileWriterPrivate;

    IPlatformFile& PlatformFile =
        FPlatformFileManager::Get().GetPlatformFile();

    const FString& FilePath =
        Paths.TemporaryFilePath;

    // ---------------------------------------------
    // VALIDATE BUFFER
    // ---------------------------------------------

    if (Bytes.IsEmpty())
    {
        return Fail(
            EStatus::InvalidJson,
            TEXT("Cannot write an empty machine design document."),
            FilePath
        );
    }

    if (static_cast<int64>(Bytes.Num()) >
        FSchema::MaxJsonSizeBytes)
    {
        return Fail(
            EStatus::LimitExceeded,
            TEXT("Machine design document exceeds the maximum file size."),
            FilePath
        );
    }

    // ---------------------------------------------
    // CREATE STORAGE DIRECTORY
    // ---------------------------------------------

    if (!PlatformFile.DirectoryExists(
            *Paths.RootDirectory))
    {
        if (!PlatformFile.CreateDirectoryTree(
                *Paths.RootDirectory))
        {
            return Fail(
                EStatus::FileWriteFailed,
                TEXT("Unable to create machine design storage directory."),
                FilePath
            );
        }
    }

    // ---------------------------------------------
    // REJECT EXISTING TEMPORARY ENTRIES
    // ---------------------------------------------

    if (PlatformFile.FileExists(*FilePath) ||
        PlatformFile.DirectoryExists(*FilePath))
    {
        return Fail(
            EStatus::FileWriteFailed,
            TEXT("Temporary design file path is already occupied."),
            FilePath
        );
    }

    // ---------------------------------------------
    // OPEN TEMPORARY FILE
    // ---------------------------------------------

    TUniquePtr<IFileHandle> Handle(
        PlatformFile.OpenWrite(
            *FilePath,
            false,
            false
        )
    );

    if (!Handle)
    {
        return Fail(
            EStatus::FileWriteFailed,
            TEXT("Unable to open temporary design file for writing."),
            FilePath
        );
    }

    // The temporary file is now owned by this
    // operation under the single-writer assumption.

    auto FailAndCleanup = [&](
        EStatus Status,
        const FString& Message)
    {
        Handle.Reset();

        FResult Result =
            Fail(
                Status,
                Message,
                FilePath
            );

        CleanupTemporaryFile(
            PlatformFile,
            FilePath,
            Result
        );

        return Result;
    };

    // ---------------------------------------------
    // WRITE COMPLETE DOCUMENT
    // ---------------------------------------------

    const int64 ExpectedSize =
        static_cast<int64>(
            Bytes.Num()
        );

    if (!Handle->Write(
            Bytes.GetData(),
            ExpectedSize))
    {
        return FailAndCleanup(
            EStatus::FileWriteFailed,
            TEXT("Unable to write complete temporary design document.")
        );
    }

    // ---------------------------------------------
    // VERIFY WRITE POSITION
    // ---------------------------------------------

    if (Handle->Tell() != ExpectedSize)
    {
        return FailAndCleanup(
            EStatus::FileWriteFailed,
            TEXT("Temporary design file write position is incorrect.")
        );
    }

    // ---------------------------------------------
    // FLUSH WRITE BUFFERS
    // ---------------------------------------------

    if (!Handle->Flush(true))
    {
        return FailAndCleanup(
            EStatus::FileWriteFailed,
            TEXT("Unable to flush temporary design file.")
        );
    }

    // Release the write handle before reopening
    // the file for verification.

    Handle.Reset();

    // ---------------------------------------------
    // VERIFY PERSISTED CONTENTS
    // ---------------------------------------------

    FResult VerificationResult =
        VerifyTemporaryBytes(
            FilePath,
            Bytes
        );

    if (!VerificationResult.IsSuccess())
    {
        CleanupTemporaryFile(
            PlatformFile,
            FilePath,
            VerificationResult
        );

        return VerificationResult;
    }

    // ---------------------------------------------
    // SUCCESS
    // ---------------------------------------------

    return VerificationResult;
}

// =========================================================
// PUBLIC TEMPORARY FILE PREPARATION API
// =========================================================

FMachineDesignPersistenceResult
FMachineDesignFileWriter::PrepareTemporaryFile(
    const FString& BaseName,
    const FMachineDesign& Design,
    const FMachinePartRegistry& Registry,
    FMachineDesignFilePathSet& OutPaths)
{
    using namespace MachineDesignFileWriterPrivate;

    // ---------------------------------------------
    // EXECUTION REQUIREMENTS
    // ---------------------------------------------

    if (!IsInGameThread())
    {
        return Fail(
            EStatus::InvalidExecutionThread,
            TEXT("Machine design file preparation requires the game thread.")
        );
    }

    // ---------------------------------------------
    // BUILD STORAGE PATHS
    // ---------------------------------------------

    FMachineDesignFilePathSet CandidatePaths;

    const FResult PathResult =
        FMachineDesignFilePaths::BuildPaths(
            BaseName,
            CandidatePaths
        );

    if (!PathResult.IsSuccess())
    {
        return PathResult;
    }

    // ---------------------------------------------
    // SERIALIZE DESIGN
    // ---------------------------------------------

    FString Json;

    FResult Result =
        FMachineDesignSerializer::Serialize(
            Design,
            Registry,
            Json
        );

    Result.FilePath =
        CandidatePaths.DesignFilePath;

    if (!Result.IsSuccess())
    {
        return Result;
    }

    // ---------------------------------------------
    // STRICT UTF-8 ENCODING
    // ---------------------------------------------

    TArray<uint8> Bytes;

    FResult EncodeResult =
        FMachineDesignUtf8Codec::Encode(
            Json,
            Bytes
        );

    EncodeResult.FilePath =
        CandidatePaths.DesignFilePath;

    if (!EncodeResult.IsSuccess())
    {
        return EncodeResult;
    }

    // Verify consistency between the serialization
    // and encoding layers.

    if (EncodeResult.JsonSizeBytes !=
            Result.JsonSizeBytes ||
        EncodeResult.JsonSizeBytes !=
            static_cast<int64>(Bytes.Num()))
    {
        return Fail(
            EStatus::InvalidEncoding,
            TEXT("Serialized JSON size does not match encoded UTF-8 size."),
            CandidatePaths.DesignFilePath
        );
    }

    // Release the original text before file I/O.

    Json.Empty();

    // ---------------------------------------------
    // PREPARE TEMPORARY FILE
    // ---------------------------------------------

    const FResult WriteResult =
        WriteTemporaryBytes(
            CandidatePaths,
            Bytes
        );

    if (!WriteResult.IsSuccess())
    {
        return WriteResult;
    }

    // ---------------------------------------------
    // PRESERVE SERIALIZATION RESULT
    // ---------------------------------------------

    // Preserve SuccessWithWarnings, validation
    // diagnostics and design element counts.

    Result.FilePath =
        CandidatePaths.TemporaryFilePath;

    Result.Message =
        FText::FromString(
            FString::Printf(
                TEXT("Temporary machine design file prepared and verified. %s"),
                *Result.Message.ToString()
            )
        );

    // ---------------------------------------------
    // ATOMIC OUTPUT PUBLICATION
    // ---------------------------------------------

    OutPaths =
        MoveTemp(CandidatePaths);

    return Result;
}
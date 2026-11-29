#include "Persistence/MachineDesignFileReader.h"

#include "Persistence/MachineDesignFilePaths.h"
#include "Persistence/MachineDesignJsonSchema.h"
#include "Persistence/MachineDesignUtf8Codec.h"
#include "Persistence/MachineDesignDeserializer.h"

#include "Design/MachineDesign.h"
#include "Catalogue/MachinePartRegistry.h"

#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformFile.h"

namespace MachineDesignFileReaderPrivate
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
}

// =========================================================
// BOUNDED FILE READING
// =========================================================

FMachineDesignPersistenceResult
FMachineDesignFileReader::ReadBytes(
    const FString& FilePath,
    TArray<uint8>& OutBytes)
{
    using namespace MachineDesignFileReaderPrivate;

    IPlatformFile& PlatformFile =
        FPlatformFileManager::Get().GetPlatformFile();

    // ---------------------------------------------
    // REJECT DIRECTORY PATHS
    // ---------------------------------------------

    if (PlatformFile.DirectoryExists(*FilePath))
    {
        return Fail(
            EStatus::InvalidFilePath,
            TEXT("The machine design path refers to a directory."),
            FilePath
        );
    }

    // ---------------------------------------------
    // OPEN FILE HANDLE
    // ---------------------------------------------

    // Read the size and contents using the same
    // file handle.
    //
    // Do not explicitly allow concurrent writing.

    TUniquePtr<IFileHandle> Handle(
        PlatformFile.OpenRead(
            *FilePath,
            false
        )
    );

    if (!Handle)
    {
        if (!PlatformFile.FileExists(*FilePath))
        {
            return Fail(
                EStatus::FileNotFound,
                TEXT("Machine design file was not found."),
                FilePath
            );
        }

        return Fail(
            EStatus::FileReadFailed,
            TEXT("Unable to open machine design file for reading."),
            FilePath
        );
    }

    // ---------------------------------------------
    // VALIDATE FILE SIZE
    // ---------------------------------------------

    const int64 FileSize =
        Handle->Size();

    if (FileSize < 0)
    {
        return Fail(
            EStatus::FileReadFailed,
            TEXT("Unable to determine machine design file size."),
            FilePath
        );
    }

    // Reject oversized files before allocating
    // the input buffer.

    if (FileSize > FSchema::MaxJsonSizeBytes ||
        FileSize > MAX_int32)
    {
        return Fail(
            EStatus::LimitExceeded,
            FString::Printf(
                TEXT("Machine design file exceeds the maximum size of %lld bytes."),
                static_cast<long long>(
                    FSchema::MaxJsonSizeBytes
                )
            ),
            FilePath
        );
    }

    // ---------------------------------------------
    // PREPARE TEMPORARY BYTE BUFFER
    // ---------------------------------------------

    TArray<uint8> Candidate;

    Candidate.SetNumUninitialized(
        static_cast<int32>(FileSize)
    );

    // ---------------------------------------------
    // READ COMPLETE FILE
    // ---------------------------------------------

    if (FileSize > 0)
    {
        if (!Handle->Read(
            Candidate.GetData(),
            FileSize))
        {
            return Fail(
                EStatus::FileReadFailed,
                TEXT("Unable to read the complete machine design file."),
                FilePath
            );
        }
    }

    // ---------------------------------------------
    // VERIFY FILE SIZE AND POSITION
    // ---------------------------------------------

    if (Handle->Tell() != FileSize ||
        Handle->Size() != FileSize)
    {
        return Fail(
            EStatus::FileReadFailed,
            TEXT("Machine design file size or read position changed unexpectedly."),
            FilePath
        );
    }

    // Release the handle before decoding and parsing.

    Handle.Reset();

    // ---------------------------------------------
    // PREPARE RESULT
    // ---------------------------------------------

    FResult Result;

    Result.Status =
        EStatus::Success;

    Result.Message =
        FText::FromString(
            TEXT("Machine design file bytes read successfully.")
        );

    Result.FilePath =
        FilePath;

    // Raw file size, including any optional BOM.
    // The public Load result will report JSON
    // payload size instead.

    Result.JsonSizeBytes =
        FileSize;

    // ---------------------------------------------
    // ATOMIC OUTPUT PUBLICATION
    // ---------------------------------------------

    OutBytes = MoveTemp(Candidate);

    return Result;
}

// =========================================================
// PUBLIC FILE LOADING API
// =========================================================

FMachineDesignPersistenceResult
FMachineDesignFileReader::Load(
    const FString& BaseName,
    const FMachinePartRegistry& Registry,
    FMachineDesign& OutDesign)
{
    return LoadInternal(
        BaseName,
        Registry,
        OutDesign,
        false
    );
}

FMachineDesignPersistenceResult
FMachineDesignFileReader::LoadBackup(
    const FString& BaseName,
    const FMachinePartRegistry& Registry,
    FMachineDesign& OutDesign)
{
    return LoadInternal(
        BaseName,
        Registry,
        OutDesign,
        true
    );
}

FMachineDesignPersistenceResult
FMachineDesignFileReader::LoadInternal(
    const FString& BaseName,
    const FMachinePartRegistry& Registry,
    FMachineDesign& OutDesign,
    bool bLoadBackup)
{
    using namespace MachineDesignFileReaderPrivate;

    // ---------------------------------------------
    // EXECUTION REQUIREMENTS
    // ---------------------------------------------

    if (!IsInGameThread())
    {
        return Fail(
            EStatus::InvalidExecutionThread,
            TEXT("Machine design file loading requires the game thread.")
        );
    }

    // ---------------------------------------------
    // VALIDATE AND BUILD STORAGE PATHS
    // ---------------------------------------------

    FMachineDesignFilePathSet Paths;

    const FResult PathResult =
        FMachineDesignFilePaths::BuildPaths(
            BaseName,
            Paths
        );

    if (!PathResult.IsSuccess())
    {
        return PathResult;
    }

    // ---------------------------------------------
    // SELECT DOCUMENT SOURCE
    // ---------------------------------------------

    const FString& SourcePath =
        bLoadBackup
            ? Paths.BackupFilePath
            : Paths.DesignFilePath;

    // ---------------------------------------------
    // READ RAW FILE BYTES
    // ---------------------------------------------

    TArray<uint8> Bytes;

    const FResult ReadResult =
        ReadBytes(
            SourcePath,
            Bytes
        );

    if (!ReadResult.IsSuccess())
    {
        return ReadResult;
    }

    // ---------------------------------------------
    // STRICT UTF-8 DECODING
    // ---------------------------------------------

    FString Json;

    FResult DecodeResult =
        FMachineDesignUtf8Codec::Decode(
            Bytes,
            Json
        );

    DecodeResult.FilePath =
        SourcePath;

    if (!DecodeResult.IsSuccess())
    {
        return DecodeResult;
    }

    // Release raw file bytes before parsing JSON
    // to reduce peak memory usage.

    Bytes.Empty();

    // ---------------------------------------------
    // DESERIALIZE TEMPORARY DESIGN
    // ---------------------------------------------

    FMachineDesign Candidate;

    FResult Result =
        FMachineDesignDeserializer::Deserialize(
            Json,
            Registry,
            Candidate
        );

    Result.FilePath =
        SourcePath;

    if (!Result.IsSuccess())
    {
        return Result;
    }

    // ---------------------------------------------
    // VERIFY JSON PAYLOAD SIZE
    // ---------------------------------------------

    if (Result.JsonSizeBytes !=
        DecodeResult.JsonSizeBytes)
    {
        return Fail(
            EStatus::InvalidEncoding,
            TEXT("Decoded JSON payload size does not match the deserialization result."),
            SourcePath
        );
    }

    // ---------------------------------------------
    // ATOMIC OUTPUT PUBLICATION
    // ---------------------------------------------

    // Publish only after every storage, encoding
    // and design validation step has succeeded.
    //
    // Preserve SuccessWithWarnings and the complete
    // validation report from deserialization.

    OutDesign = MoveTemp(Candidate);

    return Result;
}
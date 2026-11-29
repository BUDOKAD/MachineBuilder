#include "Persistence/MachineDesignFilePaths.h"

#include "Misc/Paths.h"

namespace MachineDesignFilePathsPrivate
{
    using FResult = FMachineDesignPersistenceResult;
    using EStatus = EMachineDesignPersistenceStatus;

    static FResult Fail(const FString& Message)
    {
        return FResult::MakeFailure(
            EStatus::InvalidFilePath,
            FText::FromString(Message)
        );
    }
}

// =========================================================
// STORAGE DIRECTORY
// =========================================================

FString FMachineDesignFilePaths::GetStorageDirectory()
{
    FString Directory =
        FPaths::ConvertRelativePathToFull(
            FPaths::Combine(
                FPaths::ProjectSavedDir(),
                TEXT("MachineDesigns")
            )
        );

    FPaths::NormalizeDirectoryName(Directory);

    return Directory;
}

// =========================================================
// ALLOWED CHARACTERS
// =========================================================

bool FMachineDesignFilePaths::IsAllowedCharacter(
    TCHAR Character)
{
    const bool bUppercase =
        Character >= TEXT('A') &&
        Character <= TEXT('Z');

    const bool bLowercase =
        Character >= TEXT('a') &&
        Character <= TEXT('z');

    const bool bDigit =
        Character >= TEXT('0') &&
        Character <= TEXT('9');

    return
        bUppercase ||
        bLowercase ||
        bDigit ||
        Character == TEXT(' ') ||
        Character == TEXT('_') ||
        Character == TEXT('-');
}

// =========================================================
// RESERVED WINDOWS DEVICE NAMES
// =========================================================

bool FMachineDesignFilePaths::IsReservedDeviceName(
    const FString& BaseName)
{
    const FString Upper = BaseName.ToUpper();

    if (Upper == TEXT("CON") ||
        Upper == TEXT("PRN") ||
        Upper == TEXT("AUX") ||
        Upper == TEXT("NUL"))
    {
        return true;
    }

    // Conservatively reject COM0-COM9 and LPT0-LPT9.

    if (Upper.Len() == 4 &&
        (
            Upper.StartsWith(TEXT("COM")) ||
            Upper.StartsWith(TEXT("LPT"))
        ))
    {
        const TCHAR Digit = Upper[3];

        if (Digit >= TEXT('0') &&
            Digit <= TEXT('9'))
        {
            return true;
        }
    }

    return false;
}

// =========================================================
// BASE NAME VALIDATION
// =========================================================

bool FMachineDesignFilePaths::ValidateBaseName(
    const FString& BaseName,
    FString& OutError)
{
    OutError.Reset();

    // ---------------------------------------------
    // EMPTY NAME
    // ---------------------------------------------

    if (BaseName.IsEmpty())
    {
        OutError =
            TEXT("Machine design filename must not be empty.");

        return false;
    }

    // ---------------------------------------------
    // NAME LENGTH
    // ---------------------------------------------

    if (BaseName.Len() > MaxBaseNameLength)
    {
        OutError = FString::Printf(
            TEXT("Machine design filename exceeds %d characters."),
            MaxBaseNameLength
        );

        return false;
    }

    // ---------------------------------------------
    // LEADING AND TRAILING SPACES
    // ---------------------------------------------

    if (BaseName[0] == TEXT(' ') ||
        BaseName[BaseName.Len() - 1] == TEXT(' '))
    {
        OutError =
            TEXT("Machine design filename must not begin or end with a space.");

        return false;
    }

    // ---------------------------------------------
    // CHARACTER ALLOWLIST
    // ---------------------------------------------

    for (int32 Index = 0;
         Index < BaseName.Len();
         ++Index)
    {
        if (!IsAllowedCharacter(BaseName[Index]))
        {
            OutError = FString::Printf(
                TEXT("Machine design filename contains an unsupported character at index %d."),
                Index
            );

            return false;
        }
    }

    // ---------------------------------------------
    // RESERVED DEVICE NAMES
    // ---------------------------------------------

    if (IsReservedDeviceName(BaseName))
    {
        OutError =
            TEXT("Machine design filename uses a reserved device name.");

        return false;
    }

    return true;
}

// =========================================================
// STORAGE PATH CONSTRUCTION
// =========================================================

FMachineDesignPersistenceResult
FMachineDesignFilePaths::BuildPaths(
    const FString& BaseName,
    FMachineDesignFilePathSet& OutPaths)
{
    using namespace MachineDesignFilePathsPrivate;

    // ---------------------------------------------
    // VALIDATE INPUT
    // ---------------------------------------------

    FString Error;

    if (!ValidateBaseName(BaseName, Error))
    {
        return Fail(Error);
    }

    // ---------------------------------------------
    // BUILD TEMPORARY PATH SET
    // ---------------------------------------------

    FMachineDesignFilePathSet Candidate;

    Candidate.RootDirectory =
        GetStorageDirectory();

    if (Candidate.RootDirectory.IsEmpty() ||
        FPaths::IsRelative(Candidate.RootDirectory))
    {
        return Fail(
            TEXT("Machine design storage directory is invalid.")
        );
    }

    Candidate.FileName =
        BaseName + TEXT(".mbdesign.json");

    Candidate.DesignFilePath =
        FPaths::Combine(
            Candidate.RootDirectory,
            Candidate.FileName
        );

    Candidate.BackupFilePath =
        Candidate.DesignFilePath +
        TEXT(".bak");

    // Generate a unique identifier for this operation.

    const FString OperationID =
        FGuid::NewGuid().ToString(
            EGuidFormats::Digits
        ).ToLower();

    Candidate.TemporaryFilePath =
        Candidate.DesignFilePath +
        TEXT(".") +
        OperationID +
        TEXT(".tmp");

    Candidate.TemporaryBackupFilePath =
        Candidate.BackupFilePath +
        TEXT(".") +
        OperationID +
        TEXT(".tmp");

    // ---------------------------------------------
    // PATH NORMALIZATION
    // ---------------------------------------------

    FPaths::NormalizeFilename(
        Candidate.DesignFilePath
    );

    FPaths::NormalizeFilename(
        Candidate.BackupFilePath
    );

    FPaths::NormalizeFilename(
        Candidate.TemporaryFilePath
    );

    FPaths::NormalizeFilename(
        Candidate.TemporaryBackupFilePath
    );

    // ---------------------------------------------
    // FULL PATH VALIDATION
    // ---------------------------------------------

    const FString* Paths[] =
    {
        &Candidate.DesignFilePath,
        &Candidate.BackupFilePath,
        &Candidate.TemporaryFilePath,
        &Candidate.TemporaryBackupFilePath
    };

    for (const FString* Path : Paths)
    {
        // All generated files must remain in the
        // dedicated machine design storage directory.

        FString ParentDirectory =
            FPaths::GetPath(*Path);

        FPaths::NormalizeDirectoryName(
            ParentDirectory
        );

        if (!ParentDirectory.Equals(
                Candidate.RootDirectory,
                ESearchCase::CaseSensitive))
        {
            return Fail(
                TEXT("Generated path is outside the machine design storage directory.")
            );
        }

        // Conservative path length restriction
        // for Windows compatibility.

        if (Path->Len() > MaxFullPathLength)
        {
            return Fail(
                TEXT("Generated machine design path exceeds the supported path length.")
            );
        }
    }

    // ---------------------------------------------
    // PREPARE RESULT
    // ---------------------------------------------

    FResult Result;

    Result.Status = EStatus::Success;

    Result.Message = FText::FromString(
        TEXT("Machine design file paths generated successfully.")
    );

    Result.FilePath =
        Candidate.DesignFilePath;

    // ---------------------------------------------
    // ATOMIC OUTPUT PUBLICATION
    // ---------------------------------------------

    OutPaths = MoveTemp(Candidate);

    return Result;
}
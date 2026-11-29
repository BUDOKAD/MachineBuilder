#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"

#include "Persistence/MachineDesignFilePaths.h"
#include "Persistence/MachineDesignPersistenceTypes.h"

namespace MachineDesignFilePathsTests
{
    using FPathsAPI = FMachineDesignFilePaths;
    using FPathSet = FMachineDesignFilePathSet;
    using FResult = FMachineDesignPersistenceResult;
    using EStatus = EMachineDesignPersistenceStatus;

    // =================================================
    // VALIDATION HELPERS
    // =================================================

    static void ExpectValid(
        FAutomationTestBase& Test,
        const FString& BaseName)
    {
        FString Error =
            TEXT("Previous diagnostic");

        const bool bValid =
            FPathsAPI::ValidateBaseName(
                BaseName,
                Error
            );

        Test.TestTrue(
            FString::Printf(
                TEXT("Valid filename accepted: %s"),
                *BaseName
            ),
            bValid
        );

        Test.TestTrue(
            TEXT("Successful validation clears error"),
            Error.IsEmpty()
        );
    }

    static void ExpectInvalid(
        FAutomationTestBase& Test,
        const FString& BaseName)
    {
        FString Error;

        const bool bValid =
            FPathsAPI::ValidateBaseName(
                BaseName,
                Error
            );

        Test.TestFalse(
            FString::Printf(
                TEXT("Invalid filename rejected: %s"),
                *BaseName
            ),
            bValid
        );

        Test.TestFalse(
            TEXT("Validation provides diagnostic"),
            Error.IsEmpty()
        );

        FPathSet Paths;

        const FResult Result =
            FPathsAPI::BuildPaths(
                BaseName,
                Paths
            );

        Test.TestFalse(
            TEXT("Invalid filename cannot generate paths"),
            Result.IsSuccess()
        );

        Test.TestTrue(
            TEXT("Expected InvalidFilePath status"),
            Result.Status == EStatus::InvalidFilePath
        );

        Test.TestFalse(
            TEXT("Failure includes diagnostic message"),
            Result.Message.IsEmpty()
        );

        Test.TestTrue(
            TEXT("No design path is published"),
            Paths.DesignFilePath.IsEmpty()
        );
    }

    // =================================================
    // PATH SET COMPARISON
    // =================================================

    static bool PathSetsMatch(
        const FPathSet& A,
        const FPathSet& B)
    {
        return
            A.RootDirectory == B.RootDirectory &&
            A.FileName == B.FileName &&
            A.DesignFilePath == B.DesignFilePath &&
            A.BackupFilePath == B.BackupFilePath &&
            A.TemporaryFilePath == B.TemporaryFilePath &&
            A.TemporaryBackupFilePath ==
                B.TemporaryBackupFilePath;
    }

    // =================================================
    // PATH CONSTRUCTION HELPER
    // =================================================

    static bool BuildValidPaths(
        FAutomationTestBase& Test,
        const FString& BaseName,
        FPathSet& OutPaths)
    {
        const FResult Result =
            FPathsAPI::BuildPaths(
                BaseName,
                OutPaths
            );

        if (!Test.TestTrue(
            TEXT("Path generation succeeds"),
            Result.IsSuccess()))
        {
            Test.AddError(
                Result.Message.ToString()
            );

            return false;
        }

        Test.TestTrue(
            TEXT("Expected Success status"),
            Result.Status == EStatus::Success
        );

        Test.TestEqual(
            TEXT("Result reports generated design path"),
            Result.FilePath,
            OutPaths.DesignFilePath
        );

        Test.TestFalse(
            TEXT("Path generation has no warnings"),
            Result.HasWarnings()
        );

        return true;
    }
}

#define MB_FILE_PATH_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineFilePaths##TestName##Test, \
        "MachineBuilder.Persistence.FilePaths." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineFilePaths##TestName##Test::RunTest( \
        const FString& Parameters \
    )

// =========================================================
// 01 - SIMPLE NAME
// =========================================================

MB_FILE_PATH_TEST(ValidateSimpleName)
{
    using namespace MachineDesignFilePathsTests;

    ExpectValid(*this, TEXT("Machine"));
    ExpectValid(*this, TEXT("ScoutVehicle"));
    ExpectValid(*this, TEXT("A"));
    ExpectValid(*this, TEXT("z"));

    return true;
}

// =========================================================
// 02 - INTERNAL SPACES
// =========================================================

MB_FILE_PATH_TEST(ValidateNameWithSpaces)
{
    using namespace MachineDesignFilePathsTests;

    ExpectValid(*this, TEXT("Heavy Transport"));
    ExpectValid(*this, TEXT("Scout Vehicle Mk 2"));
    ExpectValid(*this, TEXT("Machine  Prototype"));

    return true;
}

// =========================================================
// 03 - DIGITS
// =========================================================

MB_FILE_PATH_TEST(ValidateNameWithDigits)
{
    using namespace MachineDesignFilePathsTests;

    ExpectValid(*this, TEXT("Machine001"));
    ExpectValid(*this, TEXT("1234567890"));
    ExpectValid(*this, TEXT("0"));
    ExpectValid(*this, TEXT("2026Prototype"));

    return true;
}

// =========================================================
// 04 - UNDERSCORES
// =========================================================

MB_FILE_PATH_TEST(ValidateNameWithUnderscores)
{
    using namespace MachineDesignFilePathsTests;

    ExpectValid(*this, TEXT("Tank_Mk2"));
    ExpectValid(*this, TEXT("Heavy_Transport_01"));
    ExpectValid(*this, TEXT("_Machine"));
    ExpectValid(*this, TEXT("Machine_"));

    return true;
}

// =========================================================
// 05 - HYPHENS
// =========================================================

MB_FILE_PATH_TEST(ValidateNameWithHyphens)
{
    using namespace MachineDesignFilePathsTests;

    ExpectValid(*this, TEXT("Machine-001"));
    ExpectValid(*this, TEXT("Heavy-Transport"));
    ExpectValid(*this, TEXT("Mk-2_Prototype"));

    return true;
}

// =========================================================
// 06 - MAXIMUM NAME LENGTH
// =========================================================

MB_FILE_PATH_TEST(ValidateMaximumLength)
{
    using namespace MachineDesignFilePathsTests;

    const FString Name =
        FString::ChrN(
            FPathsAPI::MaxBaseNameLength,
            TEXT('A')
        );

    TestEqual(
        TEXT("Name uses exact permitted length"),
        Name.Len(),
        FPathsAPI::MaxBaseNameLength
    );

    ExpectValid(*this, Name);

    return true;
}

// =========================================================
// 07 - EMPTY NAME
// =========================================================

MB_FILE_PATH_TEST(RejectEmptyName)
{
    using namespace MachineDesignFilePathsTests;

    ExpectInvalid(*this, FString());
    ExpectInvalid(*this, TEXT(""));
    ExpectInvalid(*this, TEXT(" "));
    ExpectInvalid(*this, TEXT("   "));

    return true;
}

// =========================================================
// 08 - OVERSIZED NAME
// =========================================================

MB_FILE_PATH_TEST(RejectOversizedName)
{
    using namespace MachineDesignFilePathsTests;

    ExpectInvalid(
        *this,
        FString::ChrN(
            FPathsAPI::MaxBaseNameLength + 1,
            TEXT('A')
        )
    );

    ExpectInvalid(
        *this,
        FString::ChrN(
            1024,
            TEXT('B')
        )
    );

    return true;
}

// =========================================================
// 09 - LEADING SPACE
// =========================================================

MB_FILE_PATH_TEST(RejectLeadingSpace)
{
    using namespace MachineDesignFilePathsTests;

    ExpectInvalid(*this, TEXT(" Machine"));
    ExpectInvalid(*this, TEXT("  Machine"));

    return true;
}

// =========================================================
// 10 - TRAILING SPACE
// =========================================================

MB_FILE_PATH_TEST(RejectTrailingSpace)
{
    using namespace MachineDesignFilePathsTests;

    ExpectInvalid(*this, TEXT("Machine "));
    ExpectInvalid(*this, TEXT("Machine  "));

    return true;
}

// =========================================================
// 11 - RELATIVE PATH TRAVERSAL
// =========================================================

MB_FILE_PATH_TEST(RejectRelativeTraversal)
{
    using namespace MachineDesignFilePathsTests;

    const TCHAR* Cases[] =
    {
        TEXT("."),
        TEXT(".."),
        TEXT("../Machine"),
        TEXT("..\\Machine"),
        TEXT("../../Machine"),
        TEXT("..\\..\\Machine"),
        TEXT("Folder/../Machine"),
        TEXT("Folder\\..\\Machine"),
        TEXT("%2e%2e%2fMachine"),
        TEXT("%2E%2E%5CMachine")
    };

    for (const TCHAR* Name : Cases)
    {
        ExpectInvalid(*this, Name);
    }

    return true;
}

// =========================================================
// 12 - ABSOLUTE PATHS
// =========================================================

MB_FILE_PATH_TEST(RejectAbsolutePath)
{
    using namespace MachineDesignFilePathsTests;

    const TCHAR* Cases[] =
    {
        TEXT("C:\\Machine"),
        TEXT("C:/Machine"),
        TEXT("D:\\Saved\\Machine"),
        TEXT("/Machine"),
        TEXT("/tmp/Machine"),
        TEXT("\\Machine"),
        TEXT("C:Machine")
    };

    for (const TCHAR* Name : Cases)
    {
        ExpectInvalid(*this, Name);
    }

    return true;
}

// =========================================================
// 13 - NETWORK AND DEVICE PATHS
// =========================================================

MB_FILE_PATH_TEST(RejectNetworkPath)
{
    using namespace MachineDesignFilePathsTests;

    const TCHAR* Cases[] =
    {
        TEXT("\\\\Server\\Share\\Machine"),
        TEXT("//Server/Share/Machine"),
        TEXT("\\\\?\\C:\\Machine"),
        TEXT("\\\\.\\PhysicalDrive0"),
        TEXT("\\\\?\\UNC\\Server\\Share\\Machine")
    };

    for (const TCHAR* Name : Cases)
    {
        ExpectInvalid(*this, Name);
    }

    return true;
}

// =========================================================
// 14 - DIRECTORY SEPARATORS
// =========================================================

MB_FILE_PATH_TEST(RejectDirectorySeparators)
{
    using namespace MachineDesignFilePathsTests;

    ExpectInvalid(*this, TEXT("Folder/Machine"));
    ExpectInvalid(*this, TEXT("Folder\\Machine"));
    ExpectInvalid(*this, TEXT("Machine/"));
    ExpectInvalid(*this, TEXT("Machine\\"));

    return true;
}

// =========================================================
// 15 - FILE EXTENSIONS AND DOTS
// =========================================================

MB_FILE_PATH_TEST(RejectFileExtensions)
{
    using namespace MachineDesignFilePathsTests;

    const TCHAR* Cases[] =
    {
        TEXT("Machine.json"),
        TEXT("Machine.mbdesign.json"),
        TEXT("Machine.exe"),
        TEXT("Machine.tmp"),
        TEXT("Machine.bak"),
        TEXT("Machine."),
        TEXT(".Machine"),
        TEXT("Machine.."),
        TEXT("Machine.v2")
    };

    for (const TCHAR* Name : Cases)
    {
        ExpectInvalid(*this, Name);
    }

    return true;
}

// =========================================================
// 16 - RESERVED DEVICE NAMES
// =========================================================

MB_FILE_PATH_TEST(RejectReservedDeviceNames)
{
    using namespace MachineDesignFilePathsTests;

    const TCHAR* ReservedNames[] =
    {
        TEXT("CON"),
        TEXT("PRN"),
        TEXT("AUX"),
        TEXT("NUL"),
        TEXT("con"),
        TEXT("PrN"),
        TEXT("aUx"),
        TEXT("NuL")
    };

    for (const TCHAR* Name : ReservedNames)
    {
        ExpectInvalid(*this, Name);
    }

    for (int32 Digit = 0; Digit <= 9; ++Digit)
    {
        ExpectInvalid(
            *this,
            FString::Printf(
                TEXT("COM%d"),
                Digit
            )
        );

        ExpectInvalid(
            *this,
            FString::Printf(
                TEXT("LPT%d"),
                Digit
            )
        );

        ExpectInvalid(
            *this,
            FString::Printf(
                TEXT("com%d"),
                Digit
            )
        );

        ExpectInvalid(
            *this,
            FString::Printf(
                TEXT("lpt%d"),
                Digit
            )
        );
    }

    // Similar names that are not device names
    // must remain valid.

    ExpectValid(*this, TEXT("CONSTRUCTION"));
    ExpectValid(*this, TEXT("COM10"));
    ExpectValid(*this, TEXT("LPT10"));
    ExpectValid(*this, TEXT("NUL_Machine"));
    ExpectValid(*this, TEXT("AUX-System"));

    return true;
}

// =========================================================
// 17 - UNSUPPORTED CHARACTERS
// =========================================================

MB_FILE_PATH_TEST(RejectUnsupportedCharacters)
{
    using namespace MachineDesignFilePathsTests;

    const TCHAR* Cases[] =
    {
        TEXT("Machine*"),
        TEXT("Machine?"),
        TEXT("Machine<"),
        TEXT("Machine>"),
        TEXT("Machine|"),
        TEXT("Machine\""),
        TEXT("Machine:Stream"),
        TEXT("Machine%20"),
        TEXT("Machine@Home"),
        TEXT("Machine#1"),
        TEXT("Machine+1"),
        TEXT("Machine=1"),
        TEXT("Machine;1"),
        TEXT("Machine&1"),
        TEXT("Machine(1)"),
        TEXT("Machine[1]"),
        TEXT("Machine{1}"),

        // Unicode is supported in design metadata,
        // but not in storage base names.

        TEXT("\u0141\u00F3d\u017A"),
        TEXT("\u65E5\u672C\u8A9E"),
        TEXT("Machine\U0001F680")
    };

    for (const TCHAR* Name : Cases)
    {
        ExpectInvalid(*this, Name);
    }

    return true;
}

// =========================================================
// 18 - CONTROL CHARACTERS
// =========================================================

MB_FILE_PATH_TEST(RejectControlCharacters)
{
    using namespace MachineDesignFilePathsTests;

    for (int32 Code = 1; Code <= 31; ++Code)
    {
        FString Name = TEXT("Machine");

        Name.AppendChar(
            static_cast<TCHAR>(Code)
        );

        Name += TEXT("Prototype");

        ExpectInvalid(*this, Name);
    }

    FString DeleteCharacter =
        TEXT("Machine");

    DeleteCharacter.AppendChar(
        static_cast<TCHAR>(127)
    );

    ExpectInvalid(*this, DeleteCharacter);

    return true;
}

// =========================================================
// 19 - EMBEDDED NULL
// =========================================================

MB_FILE_PATH_TEST(RejectEmbeddedNull)
{
    using namespace MachineDesignFilePathsTests;

    FString Name =
        TEXT("MachinePrototype");

    Name.GetCharArray().Insert(
        TCHAR(0),
        7
    );

    TestTrue(
        TEXT("Fixture contains an embedded NUL"),
        Name[7] == TCHAR(0)
    );

    ExpectInvalid(*this, Name);

    return true;
}

// =========================================================
// 20 - DEFAULT STORAGE PATHS
// =========================================================

MB_FILE_PATH_TEST(BuildDefaultStoragePaths)
{
    using namespace MachineDesignFilePathsTests;

    FPathSet Paths;

    if (!BuildValidPaths(
        *this,
        TEXT("HeavyTransport"),
        Paths))
    {
        return false;
    }

    FString ExpectedRoot =
        FPaths::ConvertRelativePathToFull(
            FPaths::Combine(
                FPaths::ProjectSavedDir(),
                TEXT("MachineDesigns")
            )
        );

    FPaths::NormalizeDirectoryName(
        ExpectedRoot
    );

    TestEqual(
        TEXT("Storage directory is under Saved"),
        Paths.RootDirectory,
        ExpectedRoot
    );

    TestEqual(
        TEXT("Expected canonical filename"),
        Paths.FileName,
        FString(TEXT("HeavyTransport.mbdesign.json"))
    );

    FString ExpectedDesignPath =
        FPaths::Combine(
            ExpectedRoot,
            Paths.FileName
        );

    FPaths::NormalizeFilename(
        ExpectedDesignPath
    );

    TestEqual(
        TEXT("Expected design file path"),
        Paths.DesignFilePath,
        ExpectedDesignPath
    );

    TestFalse(
        TEXT("Storage directory is absolute"),
        FPaths::IsRelative(Paths.RootDirectory)
    );

    TestFalse(
        TEXT("Design file path is absolute"),
        FPaths::IsRelative(Paths.DesignFilePath)
    );

    TestEqual(
        TEXT("Storage directory leaf name"),
        FPaths::GetCleanFilename(
            Paths.RootDirectory
        ),
        FString(TEXT("MachineDesigns"))
    );

    return true;
}

// =========================================================
// 21 - BACKUP AND TEMPORARY BACKUP PATHS
// =========================================================

MB_FILE_PATH_TEST(BuildBackupPath)
{
    using namespace MachineDesignFilePathsTests;

    FPathSet Paths;

    if (!BuildValidPaths(
        *this,
        TEXT("ScoutVehicle"),
        Paths))
    {
        return false;
    }

    TestEqual(
        TEXT("Backup uses canonical design path"),
        Paths.BackupFilePath,
        Paths.DesignFilePath + TEXT(".bak")
    );

    TestTrue(
        TEXT("Temporary file begins with design path"),
        Paths.TemporaryFilePath.StartsWith(
            Paths.DesignFilePath + TEXT("."),
            ESearchCase::CaseSensitive
        )
    );

    TestTrue(
        TEXT("Temporary backup begins with backup path"),
        Paths.TemporaryBackupFilePath.StartsWith(
            Paths.BackupFilePath + TEXT("."),
            ESearchCase::CaseSensitive
        )
    );

    TestTrue(
        TEXT("Temporary file has tmp suffix"),
        Paths.TemporaryFilePath.EndsWith(
            TEXT(".tmp"),
            ESearchCase::CaseSensitive
        )
    );

    TestTrue(
        TEXT("Temporary backup has tmp suffix"),
        Paths.TemporaryBackupFilePath.EndsWith(
            TEXT(".tmp"),
            ESearchCase::CaseSensitive
        )
    );

    const FString OperationID =
        Paths.TemporaryFilePath.Mid(
            Paths.DesignFilePath.Len() + 1,
            32
        );

    FGuid ParsedID;

    TestTrue(
        TEXT("Operation identifier is a valid GUID"),
        FGuid::ParseExact(
            OperationID,
            EGuidFormats::Digits,
            ParsedID
        )
    );

    TestTrue(
        TEXT("Operation GUID is nonzero"),
        ParsedID.IsValid()
    );

    TestEqual(
        TEXT("Temporary backup uses the same operation GUID"),
        Paths.TemporaryBackupFilePath,
        Paths.BackupFilePath +
            TEXT(".") +
            OperationID +
            TEXT(".tmp")
    );

    return true;
}

// =========================================================
// 22 - UNIQUE TEMPORARY PATHS
// =========================================================

MB_FILE_PATH_TEST(GenerateUniqueTemporaryPaths)
{
    using namespace MachineDesignFilePathsTests;

    TSet<FString> TemporaryPaths;

    FString ExpectedDesign;
    FString ExpectedBackup;

    constexpr int32 OperationCount = 64;

    for (int32 Index = 0;
         Index < OperationCount;
         ++Index)
    {
        FPathSet Paths;

        if (!BuildValidPaths(
            *this,
            TEXT("RepeatedMachine"),
            Paths))
        {
            return false;
        }

        if (Index == 0)
        {
            ExpectedDesign =
                Paths.DesignFilePath;

            ExpectedBackup =
                Paths.BackupFilePath;
        }

        TestEqual(
            TEXT("Main design path remains stable"),
            Paths.DesignFilePath,
            ExpectedDesign
        );

        TestEqual(
            TEXT("Backup path remains stable"),
            Paths.BackupFilePath,
            ExpectedBackup
        );

        TestFalse(
            TEXT("Temporary path has not been used"),
            TemporaryPaths.Contains(
                Paths.TemporaryFilePath
            )
        );

        TemporaryPaths.Add(
            Paths.TemporaryFilePath
        );

        TestFalse(
            TEXT("Temporary backup path has not been used"),
            TemporaryPaths.Contains(
                Paths.TemporaryBackupFilePath
            )
        );

        TemporaryPaths.Add(
            Paths.TemporaryBackupFilePath
        );
    }

    TestEqual(
        TEXT("All temporary paths are distinct"),
        TemporaryPaths.Num(),
        OperationCount * 2
    );

    return true;
}

// =========================================================
// 23 - STORAGE DIRECTORY CONTAINMENT
// =========================================================

MB_FILE_PATH_TEST(VerifyStorageDirectoryContainment)
{
    using namespace MachineDesignFilePathsTests;

    const TCHAR* Names[] =
    {
        TEXT("Machine"),
        TEXT("Heavy Transport"),
        TEXT("Tank_Mk2"),
        TEXT("Prototype-001"),
        TEXT("123456")
    };

    for (const TCHAR* Name : Names)
    {
        FPathSet Paths;

        if (!BuildValidPaths(
            *this,
            Name,
            Paths))
        {
            return false;
        }

        const FString* GeneratedPaths[] =
        {
            &Paths.DesignFilePath,
            &Paths.BackupFilePath,
            &Paths.TemporaryFilePath,
            &Paths.TemporaryBackupFilePath
        };

        TSet<FString> UniquePaths;

        for (const FString* Path : GeneratedPaths)
        {
            FString Parent =
                FPaths::GetPath(*Path);

            FPaths::NormalizeDirectoryName(
                Parent
            );

            TestEqual(
                TEXT("Path belongs to the storage directory"),
                Parent,
                Paths.RootDirectory
            );

            TestFalse(
                TEXT("Generated path is absolute"),
                FPaths::IsRelative(*Path)
            );

            TestTrue(
                TEXT("Generated path respects length limit"),
                Path->Len() <=
                    FPathsAPI::MaxFullPathLength
            );

            UniquePaths.Add(*Path);
        }

        TestEqual(
            TEXT("All generated file paths are distinct"),
            UniquePaths.Num(),
            4
        );
    }

    return true;
}

// =========================================================
// 24 - OUTPUT ATOMICITY
// =========================================================

MB_FILE_PATH_TEST(PreserveOutputOnFailure)
{
    using namespace MachineDesignFilePathsTests;

    FPathSet Paths;

    if (!BuildValidPaths(
        *this,
        TEXT("OriginalMachine"),
        Paths))
    {
        return false;
    }

    const FPathSet Before = Paths;

    const TCHAR* InvalidNames[] =
    {
        TEXT(""),
        TEXT("../Machine"),
        TEXT("C:\\Machine"),
        TEXT("CON"),
        TEXT("Machine.json"),
        TEXT("Machine "),
        TEXT("Machine*")
    };

    for (const TCHAR* Name : InvalidNames)
    {
        const FResult Failed =
            FPathsAPI::BuildPaths(
                Name,
                Paths
            );

        TestFalse(
            TEXT("Invalid path generation fails"),
            Failed.IsSuccess()
        );

        TestTrue(
            TEXT("Expected InvalidFilePath status"),
            Failed.Status ==
                EStatus::InvalidFilePath
        );

        TestTrue(
            TEXT("Previous path set remains unchanged"),
            PathSetsMatch(
                Before,
                Paths
            )
        );
    }

    // A subsequent valid operation must still succeed.

    if (!BuildValidPaths(
        *this,
        TEXT("ReplacementMachine"),
        Paths))
    {
        return false;
    }

    TestEqual(
        TEXT("Successful retry publishes new filename"),
        Paths.FileName,
        FString(
            TEXT("ReplacementMachine.mbdesign.json")
        )
    );

    TestFalse(
        TEXT("Successful retry replaces previous paths"),
        PathSetsMatch(
            Before,
            Paths
        )
    );

    TestEqual(
        TEXT("Storage directory remains stable"),
        Paths.RootDirectory,
        Before.RootDirectory
    );

    return true;
}

#undef MB_FILE_PATH_TEST

#endif
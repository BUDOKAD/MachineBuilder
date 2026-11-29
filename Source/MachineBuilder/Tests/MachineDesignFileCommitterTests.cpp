#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS

#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"

#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformFile.h"
#include "Windows/WindowsHWrapper.h"

#include "Persistence/MachineDesignFileCommitter.h"
#include "Persistence/MachineDesignFileWriter.h"
#include "Persistence/MachineDesignFileReader.h"
#include "Persistence/MachineDesignFilePaths.h"
#include "Persistence/MachineDesignJsonSchema.h"
#include "Persistence/MachineDesignRestoration.h"

#include "Design/MachineDesign.h"
#include "Catalogue/MachinePartRegistry.h"

namespace MachineDesignFileCommitterTests
{
    using FCommitter = FMachineDesignFileCommitter;
    using FWriter = FMachineDesignFileWriter;
    using FReader = FMachineDesignFileReader;

    using FResult = FMachineDesignPersistenceResult;
    using FPathSet = FMachineDesignFilePathSet;
    using FSchema = FMachineDesignJsonSchema;

    using EStatus = EMachineDesignPersistenceStatus;

    // =================================================
    // TEST FIXTURE
    // =================================================

    struct FFixture
    {
        IPlatformFile& PlatformFile;

        FString BaseName;
        FString Error;

        FPathSet InitialPaths;
        FPathSet PreparedPaths;

        FMachinePartRegistry Registry;

        FMachineDesign Design;

        FResult PrepareResult;
        FResult CommitResult;

        TArray<FString> OwnedFiles;
        TArray<FString> OwnedDirectories;

        bool bReady = false;

        FFixture()
            : PlatformFile(
                FPlatformFileManager::Get().GetPlatformFile()
            )
        {
            BaseName =
                TEXT("MBTest_Commit_") +
                FGuid::NewGuid().ToString(
                    EGuidFormats::Digits
                );

            const FResult PathResult =
                FMachineDesignFilePaths::BuildPaths(
                    BaseName,
                    InitialPaths
                );

            if (!PathResult.IsSuccess())
            {
                Error = PathResult.Message.ToString();
                return;
            }

            if (EntryExists(InitialPaths.DesignFilePath) ||
                EntryExists(InitialPaths.BackupFilePath))
            {
                Error = TEXT("Test filename collision.");
                return;
            }

            if (!PlatformFile.DirectoryExists(
                    *InitialPaths.RootDirectory))
            {
                if (!PlatformFile.CreateDirectoryTree(
                        *InitialPaths.RootDirectory))
                {
                    Error = TEXT(
                        "Unable to create test storage directory."
                    );

                    return;
                }
            }

            Design = FMachineDesign::CreateNew(
                TEXT("Committer Test Machine")
            );

            bReady = true;
        }

        ~FFixture()
        {
            // Never remove the shared storage directory.
            // Only clean up entries created by this fixture.

            for (const FString& Path : OwnedFiles)
            {
                if (PlatformFile.FileExists(*Path))
                {
                    if (!PlatformFile.DeleteFile(*Path))
                    {
                        UE_LOG(
                            LogTemp,
                            Error,
                            TEXT("Committer test cleanup failed: %s"),
                            *Path
                        );
                    }
                }
            }

            for (const FString& Path : OwnedDirectories)
            {
                if (PlatformFile.DirectoryExists(*Path))
                {
                    if (!PlatformFile.DeleteDirectory(*Path))
                    {
                        UE_LOG(
                            LogTemp,
                            Error,
                            TEXT("Test directory cleanup failed: %s"),
                            *Path
                        );
                    }
                }
            }
        }

        bool EntryExists(const FString& Path) const
        {
            return
                PlatformFile.FileExists(*Path) ||
                PlatformFile.DirectoryExists(*Path);
        }

        bool PrepareVersion(const FString& Name)
        {
            Design = FMachineDesign::CreateNew(Name);

            return PrepareCurrentDesign();
        }

        bool PrepareCurrentDesign()
        {
            PrepareResult =
                FWriter::PrepareTemporaryFile(
                    BaseName,
                    Design,
                    Registry,
                    PreparedPaths
                );

            if (!PrepareResult.IsSuccess())
            {
                Error =
                    PrepareResult.Message.ToString();

                return false;
            }

            OwnedFiles.AddUnique(
                PreparedPaths.TemporaryFilePath
            );

            return true;
        }

        FResult AttemptCommit(
            const FString& Name,
            const FPathSet& Paths)
        {
            // Canonical destinations were checked for
            // collisions during fixture construction.

            OwnedFiles.AddUnique(
                InitialPaths.DesignFilePath
            );

            OwnedFiles.AddUnique(
                InitialPaths.BackupFilePath
            );

            if (!PreparedPaths.TemporaryBackupFilePath.IsEmpty())
            {
                OwnedFiles.AddUnique(
                    PreparedPaths.TemporaryBackupFilePath
                );
            }

            return FCommitter::CommitPreparedFile(
                Name,
                Paths
            );
        }

        bool Commit()
        {
            CommitResult =
                AttemptCommit(
                    BaseName,
                    PreparedPaths
                );

            if (!CommitResult.IsSuccess())
            {
                Error =
                    CommitResult.Message.ToString();

                return false;
            }

            return true;
        }

        bool ReadBytes(
            const FString& Path,
            TArray<uint8>& OutBytes)
        {
            if (!FFileHelper::LoadFileToArray(
                    OutBytes,
                    *Path))
            {
                Error = FString::Printf(
                    TEXT("Unable to read test file: %s"),
                    *Path
                );

                return false;
            }

            return true;
        }

        bool ReadMain(TArray<uint8>& OutBytes)
        {
            return ReadBytes(
                InitialPaths.DesignFilePath,
                OutBytes
            );
        }

        bool ReadBackup(TArray<uint8>& OutBytes)
        {
            return ReadBytes(
                InitialPaths.BackupFilePath,
                OutBytes
            );
        }

        bool ReadTemporary(TArray<uint8>& OutBytes)
        {
            return ReadBytes(
                PreparedPaths.TemporaryFilePath,
                OutBytes
            );
        }

        bool WriteOwnedFile(
            const FString& Path,
            const TArray<uint8>& Bytes)
        {
            if (PlatformFile.DirectoryExists(*Path))
            {
                Error = TEXT(
                    "Cannot write to a directory."
                );

                return false;
            }

            if (PlatformFile.FileExists(*Path) &&
                !OwnedFiles.Contains(Path))
            {
                Error = TEXT(
                    "Unexpected test file collision."
                );

                return false;
            }

            TUniquePtr<IFileHandle> Handle(
                PlatformFile.OpenWrite(
                    *Path,
                    false,
                    false
                )
            );

            if (!Handle)
            {
                Error = TEXT(
                    "Unable to open test file."
                );

                return false;
            }

            OwnedFiles.AddUnique(Path);

            if (Bytes.Num() > 0 &&
                !Handle->Write(
                    Bytes.GetData(),
                    Bytes.Num()))
            {
                Error = TEXT(
                    "Unable to write test file."
                );

                return false;
            }

            if (!Handle->Flush(true))
            {
                Error = TEXT(
                    "Unable to flush test file."
                );

                return false;
            }

            return true;
        }

        bool CreateOwnedDirectory(
            const FString& Path)
        {
            if (EntryExists(Path))
            {
                Error = TEXT(
                    "Test directory path is occupied."
                );

                return false;
            }

            if (!PlatformFile.CreateDirectory(*Path))
            {
                Error = TEXT(
                    "Unable to create test directory."
                );

                return false;
            }

            OwnedDirectories.AddUnique(Path);

            return true;
        }

        bool CreateOversizedFile(
            const FString& Path)
        {
            if (EntryExists(Path) &&
                !OwnedFiles.Contains(Path))
            {
                Error = TEXT(
                    "Unexpected oversized file collision."
                );

                return false;
            }

            if (PlatformFile.DirectoryExists(*Path))
            {
                Error = TEXT(
                    "Oversized file path is a directory."
                );

                return false;
            }

            TUniquePtr<IFileHandle> Handle(
                PlatformFile.OpenWrite(
                    *Path,
                    false,
                    false
                )
            );

            if (!Handle)
            {
                Error = TEXT(
                    "Unable to create oversized file."
                );

                return false;
            }

            OwnedFiles.AddUnique(Path);

            TArray<uint8> Chunk;

            Chunk.Init(
                0x41,
                64 * 1024
            );

            int64 Remaining =
                FSchema::MaxJsonSizeBytes + 1;

            while (Remaining > 0)
            {
                const int64 Count =
                    FMath::Min<int64>(
                        Remaining,
                        Chunk.Num()
                    );

                if (!Handle->Write(
                        Chunk.GetData(),
                        Count))
                {
                    Error = TEXT(
                        "Oversized file write failed."
                    );

                    return false;
                }

                Remaining -= Count;
            }

            if (!Handle->Flush(true))
            {
                Error = TEXT(
                    "Oversized file flush failed."
                );

                return false;
            }

            Handle.Reset();

            return PlatformFile.FileSize(*Path) ==
                FSchema::MaxJsonSizeBytes + 1;
        }
    };

    // =================================================
    // RESULT VERIFICATION
    // =================================================

    static void CheckSuccess(
        FAutomationTestBase& Test,
        FFixture& Fixture)
    {
        Test.TestTrue(
            TEXT("Commit succeeds"),
            Fixture.CommitResult.IsSuccess()
        );

        Test.TestTrue(
            TEXT("Expected Success status"),
            Fixture.CommitResult.Status ==
                EStatus::Success
        );

        Test.TestTrue(
            TEXT("Main design file exists"),
            Fixture.PlatformFile.FileExists(
                *Fixture.PreparedPaths.DesignFilePath
            )
        );

        Test.TestFalse(
            TEXT("Prepared temporary file is consumed"),
            Fixture.EntryExists(
                Fixture.PreparedPaths.TemporaryFilePath
            )
        );

        Test.TestFalse(
            TEXT("Temporary backup is absent"),
            Fixture.EntryExists(
                Fixture.PreparedPaths.TemporaryBackupFilePath
            )
        );

        Test.TestEqual(
            TEXT("Result reports canonical main path"),
            Fixture.CommitResult.FilePath,
            Fixture.PreparedPaths.DesignFilePath
        );

        Test.TestEqual(
            TEXT("Result reports physical file size"),
            Fixture.CommitResult.JsonSizeBytes,
            Fixture.PlatformFile.FileSize(
                *Fixture.PreparedPaths.DesignFilePath
            )
        );
    }

    static void CheckFailure(
        FAutomationTestBase& Test,
        const FResult& Result,
        EStatus Expected)
    {
        Test.TestFalse(
            TEXT("Commit fails"),
            Result.IsSuccess()
        );

        Test.TestTrue(
            TEXT("Expected failure status"),
            Result.Status == Expected
        );

        Test.TestFalse(
            TEXT("Failure includes a diagnostic"),
            Result.Message.IsEmpty()
        );

        if (Result.Status != Expected)
        {
            Test.AddError(
                FString::Printf(
                    TEXT("Expected status %d, received %d: %s"),
                    static_cast<int32>(Expected),
                    static_cast<int32>(Result.Status),
                    *Result.Message.ToString()
                )
            );
        }
    }

    static void CheckUncommitted(
        FAutomationTestBase& Test,
        const FFixture& Fixture)
    {
        Test.TestFalse(
            TEXT("Main file has not been created"),
            Fixture.EntryExists(
                Fixture.InitialPaths.DesignFilePath
            )
        );

        Test.TestFalse(
            TEXT("Backup file has not been created"),
            Fixture.EntryExists(
                Fixture.InitialPaths.BackupFilePath
            )
        );

        Test.TestTrue(
            TEXT("Prepared temporary file remains available"),
            Fixture.PlatformFile.FileExists(
                *Fixture.PreparedPaths.TemporaryFilePath
            )
        );
    }
}

#define MB_COMMITTER_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineFileCommitter##TestName##Test, \
        "MachineBuilder.Persistence.FileCommitter." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineFileCommitter##TestName##Test::RunTest( \
        const FString& Parameters \
    )

#define MB_COMMITTER_FIXTURE() \
    using namespace MachineDesignFileCommitterTests; \
    FFixture Fixture; \
    if (!Fixture.bReady) \
    { \
        AddError(Fixture.Error); \
        return false; \
    }

#define MB_COMMITTER_REQUIRE(Expression) \
    if (!TestTrue(TEXT(#Expression), (Expression))) \
    { \
        if (!Fixture.Error.IsEmpty()) \
        { \
            AddError(Fixture.Error); \
        } \
        return false; \
    }

// =========================================================
// 01 - FIRST SAVE
// =========================================================

MB_COMMITTER_TEST(CommitFirstSave)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version A"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    CheckSuccess(*this, Fixture);

    TestEqual(
        TEXT("Committed size matches prepared size"),
        Fixture.CommitResult.JsonSizeBytes,
        Fixture.PrepareResult.JsonSizeBytes
    );

    return true;
}

// =========================================================
// 02 - CONSUME TEMPORARY FILE
// =========================================================

MB_COMMITTER_TEST(ConsumeTemporaryFile)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    const FString TemporaryPath =
        Fixture.PreparedPaths.TemporaryFilePath;

    TestTrue(
        TEXT("Temporary file exists before commit"),
        Fixture.PlatformFile.FileExists(
            *TemporaryPath
        )
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TestFalse(
        TEXT("Temporary file no longer exists"),
        Fixture.EntryExists(TemporaryPath)
    );

    TestTrue(
        TEXT("Main file exists after commit"),
        Fixture.PlatformFile.FileExists(
            *Fixture.PreparedPaths.DesignFilePath
        )
    );

    return true;
}

// =========================================================
// 03 - FIRST SAVE WITHOUT BACKUP
// =========================================================

MB_COMMITTER_TEST(PreserveFirstSaveWithoutBackup)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TestFalse(
        TEXT("First save does not create a backup"),
        Fixture.EntryExists(
            Fixture.InitialPaths.BackupFilePath
        )
    );

    TestFalse(
        TEXT("First save does not leave temporary backup"),
        Fixture.EntryExists(
            Fixture.PreparedPaths.TemporaryBackupFilePath
        )
    );

    return true;
}

// =========================================================
// 04 - REPLACE EXISTING DESIGN
// =========================================================

MB_COMMITTER_TEST(ReplaceExistingDesign)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version A"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> OldBytes;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(OldBytes)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version B"))
    );

    TArray<uint8> ExpectedNewBytes;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(ExpectedNewBytes)
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    CheckSuccess(*this, Fixture);

    TArray<uint8> NewBytes;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(NewBytes)
    );

    TestTrue(
        TEXT("Main file contains the prepared version"),
        NewBytes == ExpectedNewBytes
    );

    TestFalse(
        TEXT("Previous main contents were replaced"),
        NewBytes == OldBytes
    );

    return true;
}

// =========================================================
// 05 - BACKUP PREVIOUS DESIGN
// =========================================================

MB_COMMITTER_TEST(CreateBackupOfPreviousDesign)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version A"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> Original;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(Original)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version B"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> Backup;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(Backup)
    );

    TestTrue(
        TEXT("Backup contains exact previous main file"),
        Backup == Original
    );

    return true;
}

// =========================================================
// 06 - REPLACE EXISTING BACKUP
// =========================================================

MB_COMMITTER_TEST(ReplaceExistingBackup)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version A"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version B"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> PreviousBackup;
    TArray<uint8> PreviousMain;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(PreviousBackup)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(PreviousMain)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version C"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> NewBackup;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(NewBackup)
    );

    TestTrue(
        TEXT("Backup now contains version B"),
        NewBackup == PreviousMain
    );

    TestFalse(
        TEXT("Backup no longer contains version A"),
        NewBackup == PreviousBackup
    );

    return true;
}

// =========================================================
// 07 - EXACT BACKUP BYTES
// =========================================================

MB_COMMITTER_TEST(PreserveExactBackupBytes)
{
    MB_COMMITTER_FIXTURE();

    // Prepare and commit a valid previous document.

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version A"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> Original;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(Original)
    );

    // Prepare and commit the next document version.

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version B"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> Backup;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(Backup)
    );

    TestTrue(
        TEXT("Previous valid document bytes are preserved without modification"),
        Backup == Original
    );

    return true;
}

// =========================================================
// BACKUP PROTECTION - CORRUPTED MAIN WITHOUT BACKUP
// =========================================================

MB_COMMITTER_TEST(SkipBackupOfCorruptedMain)
{
    MB_COMMITTER_FIXTURE();

    const TArray<uint8> CorruptedBytes =
    {
        0xEF, 0xBB, 0xBF,
        0x7B, 0x0D, 0x0A,
        0xFF, 0x00, 0x7D
    };

    MB_COMMITTER_REQUIRE(
        Fixture.WriteOwnedFile(
            Fixture.InitialPaths.DesignFilePath,
            CorruptedBytes
        )
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    TArray<uint8> Expected;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(Expected)
    );

    const FResult Result =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Fixture.PreparedPaths
        );

    TestTrue(
        TEXT("Replacement succeeds"),
        Result.IsSuccess()
    );

    TestTrue(
        TEXT("Replacement reports a warning"),
        Result.Status == EStatus::SuccessWithWarnings
    );

    TestFalse(
        TEXT("Corrupted document is not copied to backup"),
        Fixture.EntryExists(
            Fixture.InitialPaths.BackupFilePath
        )
    );

    TArray<uint8> Actual;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(Actual)
    );

    TestTrue(
        TEXT("Valid prepared document replaces corrupted main"),
        Actual == Expected
    );

    TestFalse(
        TEXT("Prepared temporary file is consumed"),
        Fixture.EntryExists(
            Fixture.PreparedPaths.TemporaryFilePath
        )
    );

    return true;
}

// =========================================================
// 08 - EXACT NEW DOCUMENT BYTES
// =========================================================

MB_COMMITTER_TEST(PreserveExactNewDesignBytes)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    TArray<uint8> Expected;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(Expected)
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> Actual;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(Actual)
    );

    TestTrue(
        TEXT("Committed file is byte-identical to prepared file"),
        Actual == Expected
    );

    return true;
}

// =========================================================
// 09 - THREE SEQUENTIAL VERSIONS
// =========================================================

MB_COMMITTER_TEST(CommitThreeSequentialVersions)
{
    MB_COMMITTER_FIXTURE();

    TArray<uint8> A;
    TArray<uint8> B;
    TArray<uint8> C;

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version A"))
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(A)
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version B"))
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(B)
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> BackupAfterB;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(BackupAfterB)
    );

    TestTrue(
        TEXT("Backup after version B contains A"),
        BackupAfterB == A
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version C"))
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(C)
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> FinalMain;
    TArray<uint8> FinalBackup;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(FinalMain)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(FinalBackup)
    );

    TestTrue(
        TEXT("Final main contains version C"),
        FinalMain == C
    );

    TestTrue(
        TEXT("Final backup contains version B"),
        FinalBackup == B
    );

    TestFalse(
        TEXT("Final backup does not contain version A"),
        FinalBackup == A
    );

    CheckSuccess(*this, Fixture);

    return true;
}

// =========================================================
// 10 - UNICODE DOCUMENT
// =========================================================

MB_COMMITTER_TEST(PreserveUnicodeDocument)
{
    MB_COMMITTER_FIXTURE();

    const FString UnicodeName =
        TEXT("Za\u017C\u00F3\u0142\u0107 ")
        TEXT("\u65E5\u672C\u8A9E ")
        TEXT("\U0001F680");

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(UnicodeName)
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    FMachineDesign Loaded;

    const FResult Result =
        FReader::Load(
            Fixture.BaseName,
            Fixture.Registry,
            Loaded
        );

    if (!TestTrue(
        TEXT("Committed Unicode document loads"),
        Result.IsSuccess()))
    {
        AddError(Result.Message.ToString());
        return false;
    }

    TestTrue(
        TEXT("Unicode display name is preserved"),
        Loaded.GetDisplayName().Equals(
            UnicodeName,
            ESearchCase::CaseSensitive
        )
    );

    TestTrue(
        TEXT("Design identity is preserved"),
        Loaded.GetIdentity() ==
            Fixture.Design.GetIdentity()
    );

    return true;
}

// =========================================================
// 11 - INVALID BASE NAME
// =========================================================

MB_COMMITTER_TEST(RejectInvalidBaseName)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    const FResult Result =
        Fixture.AttemptCommit(
            TEXT("../Invalid"),
            Fixture.PreparedPaths
        );

    CheckFailure(
        *this,
        Result,
        EStatus::InvalidFilePath
    );

    CheckUncommitted(*this, Fixture);

    return true;
}

// =========================================================
// 12 - MODIFIED MAIN PATH
// =========================================================

MB_COMMITTER_TEST(RejectModifiedMainPath)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    FPathSet Modified =
        Fixture.PreparedPaths;

    Modified.DesignFilePath +=
        TEXT(".invalid");

    const FResult Result =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Modified
        );

    CheckFailure(
        *this,
        Result,
        EStatus::InvalidFilePath
    );

    CheckUncommitted(*this, Fixture);

    return true;
}

// =========================================================
// 13 - MODIFIED BACKUP PATH
// =========================================================

MB_COMMITTER_TEST(RejectModifiedBackupPath)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    FPathSet Modified =
        Fixture.PreparedPaths;

    Modified.BackupFilePath =
        Modified.DesignFilePath;

    const FResult Result =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Modified
        );

    CheckFailure(
        *this,
        Result,
        EStatus::InvalidFilePath
    );

    CheckUncommitted(*this, Fixture);

    return true;
}

// =========================================================
// 14 - MODIFIED TEMPORARY PATH
// =========================================================

MB_COMMITTER_TEST(RejectModifiedTemporaryPath)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    FPathSet Modified =
        Fixture.PreparedPaths;

    Modified.TemporaryFilePath +=
        TEXT(".invalid");

    const FResult Result =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Modified
        );

    CheckFailure(
        *this,
        Result,
        EStatus::InvalidFilePath
    );

    CheckUncommitted(*this, Fixture);

    return true;
}

// =========================================================
// 15 - MISMATCHED OPERATION GUID
// =========================================================

MB_COMMITTER_TEST(RejectMismatchedOperationGUID)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    FPathSet Modified =
        Fixture.PreparedPaths;

    Modified.TemporaryBackupFilePath =
        Modified.BackupFilePath +
        TEXT(".") +
        FGuid::NewGuid().ToString(
            EGuidFormats::Digits
        ).ToLower() +
        TEXT(".tmp");

    const FResult Result =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Modified
        );

    CheckFailure(
        *this,
        Result,
        EStatus::InvalidFilePath
    );

    CheckUncommitted(*this, Fixture);

    return true;
}

// =========================================================
// 16 - MISSING TEMPORARY FILE
// =========================================================

MB_COMMITTER_TEST(RejectMissingTemporaryFile)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PlatformFile.DeleteFile(
            *Fixture.PreparedPaths.TemporaryFilePath
        )
    );

    const FResult Result =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Fixture.PreparedPaths
        );

    CheckFailure(
        *this,
        Result,
        EStatus::FileNotFound
    );

    TestFalse(
        TEXT("Main file remains absent"),
        Fixture.EntryExists(
            Fixture.InitialPaths.DesignFilePath
        )
    );

    TestFalse(
        TEXT("Backup remains absent"),
        Fixture.EntryExists(
            Fixture.InitialPaths.BackupFilePath
        )
    );

    return true;
}

// =========================================================
// 17 - EMPTY TEMPORARY FILE
// =========================================================

MB_COMMITTER_TEST(RejectEmptyTemporaryFile)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    MB_COMMITTER_REQUIRE(
        Fixture.WriteOwnedFile(
            Fixture.PreparedPaths.TemporaryFilePath,
            {}
        )
    );

    const FResult Result =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Fixture.PreparedPaths
        );

    CheckFailure(
        *this,
        Result,
        EStatus::InvalidJson
    );

    CheckUncommitted(*this, Fixture);

    return true;
}

// =========================================================
// 18 - OVERSIZED TEMPORARY FILE
// =========================================================

MB_COMMITTER_TEST(RejectOversizedTemporaryFile)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    MB_COMMITTER_REQUIRE(
        Fixture.CreateOversizedFile(
            Fixture.PreparedPaths.TemporaryFilePath
        )
    );

    const FResult Result =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Fixture.PreparedPaths
        );

    CheckFailure(
        *this,
        Result,
        EStatus::LimitExceeded
    );

    CheckUncommitted(*this, Fixture);

    return true;
}

// =========================================================
// 19 - MAIN DIRECTORY COLLISION
// =========================================================

MB_COMMITTER_TEST(RejectMainDirectoryCollision)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    MB_COMMITTER_REQUIRE(
        Fixture.CreateOwnedDirectory(
            Fixture.InitialPaths.DesignFilePath
        )
    );

    const FResult Result =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Fixture.PreparedPaths
        );

    CheckFailure(
        *this,
        Result,
        EStatus::InvalidFilePath
    );

    TestTrue(
        TEXT("Existing directory remains unchanged"),
        Fixture.PlatformFile.DirectoryExists(
            *Fixture.InitialPaths.DesignFilePath
        )
    );

    TestTrue(
        TEXT("Temporary file remains available"),
        Fixture.PlatformFile.FileExists(
            *Fixture.PreparedPaths.TemporaryFilePath
        )
    );

    TestFalse(
        TEXT("No backup was created"),
        Fixture.EntryExists(
            Fixture.InitialPaths.BackupFilePath
        )
    );

    return true;
}

// =========================================================
// 20 - BACKUP DIRECTORY COLLISION
// =========================================================

MB_COMMITTER_TEST(RejectBackupDirectoryCollision)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version A"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> Before;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(Before)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version B"))
    );

    MB_COMMITTER_REQUIRE(
        Fixture.CreateOwnedDirectory(
            Fixture.InitialPaths.BackupFilePath
        )
    );

    const FResult Result =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Fixture.PreparedPaths
        );

    CheckFailure(
        *this,
        Result,
        EStatus::InvalidFilePath
    );

    TArray<uint8> After;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(After)
    );

    TestTrue(
        TEXT("Previous main file remains byte-identical"),
        Before == After
    );

    TestTrue(
        TEXT("Backup directory remains untouched"),
        Fixture.PlatformFile.DirectoryExists(
            *Fixture.InitialPaths.BackupFilePath
        )
    );

    TestTrue(
        TEXT("Prepared file remains available"),
        Fixture.PlatformFile.FileExists(
            *Fixture.PreparedPaths.TemporaryFilePath
        )
    );

    return true;
}

// =========================================================
// 21 - TEMPORARY BACKUP COLLISION
// =========================================================

MB_COMMITTER_TEST(RejectTemporaryBackupCollision)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version A"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> Original;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(Original)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version B"))
    );

    const TArray<uint8> CollisionBytes =
    {
        0xDE, 0xAD, 0xBE, 0xEF
    };

    MB_COMMITTER_REQUIRE(
        Fixture.WriteOwnedFile(
            Fixture.PreparedPaths.TemporaryBackupFilePath,
            CollisionBytes
        )
    );

    const FResult Result =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Fixture.PreparedPaths
        );

    CheckFailure(
        *this,
        Result,
        EStatus::FileBackupFailed
    );

    TArray<uint8> ActualCollisionBytes;
    TArray<uint8> ActualMain;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBytes(
            Fixture.PreparedPaths.TemporaryBackupFilePath,
            ActualCollisionBytes
        )
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(ActualMain)
    );

    TestTrue(
        TEXT("Colliding file is not overwritten"),
        ActualCollisionBytes == CollisionBytes
    );

    TestTrue(
        TEXT("Original main file remains unchanged"),
        ActualMain == Original
    );

    TestTrue(
        TEXT("Prepared file remains available"),
        Fixture.PlatformFile.FileExists(
            *Fixture.PreparedPaths.TemporaryFilePath
        )
    );

    return true;
}

// =========================================================
// 22 - PRESERVE MAIN WHEN BACKUP FAILS
// =========================================================

MB_COMMITTER_TEST(PreserveMainWhenBackupFails)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.CreateOversizedFile(
            Fixture.InitialPaths.DesignFilePath
        )
    );

    const TArray<uint8> PreviousBackup =
    {
        0x41, 0x42, 0x43, 0x44
    };

    MB_COMMITTER_REQUIRE(
        Fixture.WriteOwnedFile(
            Fixture.InitialPaths.BackupFilePath,
            PreviousBackup
        )
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    TArray<uint8> PreparedBefore;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(PreparedBefore)
    );

    const FResult Result =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Fixture.PreparedPaths
        );

    CheckFailure(
        *this,
        Result,
        EStatus::FileBackupFailed
    );

    TestEqual(
        TEXT("Original oversized file was not replaced"),
        Fixture.PlatformFile.FileSize(
            *Fixture.InitialPaths.DesignFilePath
        ),
        static_cast<int64>(
            FSchema::MaxJsonSizeBytes + 1
        )
    );

    TArray<uint8> MainAfter;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(MainAfter)
    );

    bool bOriginalPreserved =
        MainAfter.Num() ==
            FSchema::MaxJsonSizeBytes + 1;

    for (uint8 Byte : MainAfter)
    {
        if (Byte != 0x41)
        {
            bOriginalPreserved = false;
            break;
        }
    }

    TestTrue(
        TEXT("All original main file bytes are preserved"),
        bOriginalPreserved
    );

    TArray<uint8> BackupAfter;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(BackupAfter)
    );

    TestTrue(
        TEXT("Previous backup remains unchanged"),
        BackupAfter == PreviousBackup
    );

    TArray<uint8> PreparedAfter;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(PreparedAfter)
    );

    TestTrue(
        TEXT("Prepared file remains byte-identical"),
        PreparedAfter == PreparedBefore
    );

    TestFalse(
        TEXT("No temporary backup remains"),
        Fixture.EntryExists(
            Fixture.PreparedPaths.TemporaryBackupFilePath
        )
    );

    return true;
}

// =========================================================
// 23 - REPEATED COMMIT
// =========================================================

MB_COMMITTER_TEST(RejectRepeatedCommit)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> Before;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(Before)
    );

    const FResult Result =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Fixture.PreparedPaths
        );

    CheckFailure(
        *this,
        Result,
        EStatus::FileNotFound
    );

    TArray<uint8> After;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(After)
    );

    TestTrue(
        TEXT("Previously committed main file is unchanged"),
        Before == After
    );

    TestFalse(
        TEXT("Repeated commit does not create backup"),
        Fixture.EntryExists(
            Fixture.InitialPaths.BackupFilePath
        )
    );

    return true;
}

// =========================================================
// 24 - LOAD COMMITTED DESIGN
// =========================================================

MB_COMMITTER_TEST(LoadCommittedDesign)
{
    MB_COMMITTER_FIXTURE();

    FMachineDesignRestorationData Data;

    Data.SchemaVersion =
        FMachineDesign::CurrentSchemaVersion;

    Data.Identity.MachineDesignID =
        FGuid::NewGuid();

    Data.Identity.RevisionID =
        FGuid::NewGuid();

    Data.ParentRevisionID =
        FGuid::NewGuid();

    Data.DisplayName =
        TEXT("Persistent Machine");

    Data.Description =
        TEXT("Complete metadata persistence test.");

    const FResult RestoreResult =
        FMachineDesignRestoration::Restore(
            Data,
            Fixture.Registry,
            Fixture.Design
        );

    if (!TestTrue(
        TEXT("Test design restoration succeeds"),
        RestoreResult.IsSuccess()))
    {
        AddError(
            RestoreResult.Message.ToString()
        );

        return false;
    }

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    FMachineDesign Loaded =
        FMachineDesign::CreateNew(
            TEXT("Previous Output")
        );

    const FResult LoadResult =
        FReader::Load(
            Fixture.BaseName,
            Fixture.Registry,
            Loaded
        );

    if (!TestTrue(
        TEXT("Committed design loads successfully"),
        LoadResult.IsSuccess()))
    {
        AddError(
            LoadResult.Message.ToString()
        );

        return false;
    }

    TestTrue(
        TEXT("Machine and revision identities are preserved"),
        Loaded.GetIdentity() ==
            Fixture.Design.GetIdentity()
    );

    TestTrue(
        TEXT("Parent revision identity is preserved"),
        Loaded.GetParentRevisionID() ==
            Fixture.Design.GetParentRevisionID()
    );

    TestEqual(
        TEXT("Schema version is preserved"),
        Loaded.GetSchemaVersion(),
        Fixture.Design.GetSchemaVersion()
    );

    TestEqual(
        TEXT("Display name is preserved"),
        Loaded.GetDisplayName(),
        Fixture.Design.GetDisplayName()
    );

    TestEqual(
        TEXT("Description is preserved"),
        Loaded.GetDescription(),
        Fixture.Design.GetDescription()
    );

    TestEqual(
        TEXT("Node count is preserved"),
        Loaded.GetNodeCount(),
        Fixture.Design.GetNodeCount()
    );

    TestEqual(
        TEXT("Connection count is preserved"),
        Loaded.GetConnectionCount(),
        Fixture.Design.GetConnectionCount()
    );

    TestEqual(
        TEXT("Load reports canonical file path"),
        LoadResult.FilePath,
        Fixture.InitialPaths.DesignFilePath
    );

    TestEqual(
        TEXT("Loaded document size matches committed size"),
        LoadResult.JsonSizeBytes,
        Fixture.CommitResult.JsonSizeBytes
    );

    return true;
}


// =========================================================
// 25 - NATIVE REPLACEMENT FAILURE AND RETRY
// =========================================================

MB_COMMITTER_TEST(PreserveDataOnNativeReplacementFailure)
{
    MB_COMMITTER_FIXTURE();

    // ---------------------------------------------
    // SAVE VERSION A
    // ---------------------------------------------

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version A"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    // ---------------------------------------------
    // SAVE VERSION B
    // ---------------------------------------------

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version B"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> VersionA;
    TArray<uint8> VersionB;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(VersionA)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(VersionB)
    );

    // ---------------------------------------------
    // PREPARE VERSION C
    // ---------------------------------------------

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version C"))
    );

    TArray<uint8> VersionC;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(VersionC)
    );

    TestTrue(
        TEXT("All three document versions are distinct"),
        VersionA != VersionB &&
        VersionB != VersionC &&
        VersionA != VersionC
    );

    // ---------------------------------------------
    // LOCK EXISTING MAIN FILE
    // ---------------------------------------------

    FString NativePath =
        Fixture.InitialPaths.DesignFilePath;

    NativePath.ReplaceInline(
        TEXT("/"),
        TEXT("\\")
    );

    struct FScopedNativeFileLock
    {
        HANDLE Handle = INVALID_HANDLE_VALUE;

        ~FScopedNativeFileLock()
        {
            Release();
        }

        bool IsValid() const
        {
            return Handle != INVALID_HANDLE_VALUE;
        }

        void Release()
        {
            if (IsValid())
            {
                ::CloseHandle(Handle);

                Handle = INVALID_HANDLE_VALUE;
            }
        }
    };

    FScopedNativeFileLock Lock;

    // Permit other read handles, but do not permit
    // deletion or replacement of the main file.

    Lock.Handle = ::CreateFileW(
        *NativePath,
        GENERIC_READ,
        FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );

    if (!Lock.IsValid())
    {
        const DWORD ErrorCode =
            ::GetLastError();

        AddError(
            FString::Printf(
                TEXT("Unable to acquire native test lock. Windows error: %lu."),
                static_cast<unsigned long>(ErrorCode)
            )
        );

        return false;
    }

    // ---------------------------------------------
    // ATTEMPT COMMIT WHILE MAIN FILE IS LOCKED
    // ---------------------------------------------

    const FResult Failed =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Fixture.PreparedPaths
        );

    // Release the native handle before inspecting
    // the resulting files and retrying the operation.

    Lock.Release();

    CheckFailure(
        *this,
        Failed,
        EStatus::FileReplaceFailed
    );

    if (Failed.Status != EStatus::FileReplaceFailed)
    {
        return false;
    }

    // ---------------------------------------------
    // VERIFY MAIN FILE SURVIVED
    // ---------------------------------------------

    TArray<uint8> MainAfterFailure;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(MainAfterFailure)
    );

    TestTrue(
        TEXT("Main file remains byte-identical to version B"),
        MainAfterFailure == VersionB
    );

    // ---------------------------------------------
    // VERIFY BACKUP WAS COMMITTED BEFORE FAILURE
    // ---------------------------------------------

    TArray<uint8> BackupAfterFailure;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(BackupAfterFailure)
    );

    TestTrue(
        TEXT("Backup now contains version B"),
        BackupAfterFailure == VersionB
    );

    TestTrue(
        TEXT("Backup publication completed before main replacement failed"),
        BackupAfterFailure != VersionA
    );

    // ---------------------------------------------
    // VERIFY PREPARED DOCUMENT SURVIVED
    // ---------------------------------------------

    TArray<uint8> TemporaryAfterFailure;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(
            TemporaryAfterFailure
        )
    );

    TestTrue(
        TEXT("Prepared version C remains byte-identical"),
        TemporaryAfterFailure == VersionC
    );

    TestFalse(
        TEXT("Temporary backup has been consumed"),
        Fixture.EntryExists(
            Fixture.PreparedPaths.TemporaryBackupFilePath
        )
    );

    TestEqual(
        TEXT("Failure reports the main document path"),
        Failed.FilePath,
        Fixture.InitialPaths.DesignFilePath
    );

    // ---------------------------------------------
    // RETRY WITHOUT PREPARING A NEW DOCUMENT
    // ---------------------------------------------

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    CheckSuccess(*this, Fixture);

    // ---------------------------------------------
    // VERIFY FINAL MAIN AND BACKUP
    // ---------------------------------------------

    TArray<uint8> FinalMain;
    TArray<uint8> FinalBackup;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(FinalMain)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(FinalBackup)
    );

    TestTrue(
        TEXT("Successful retry publishes version C"),
        FinalMain == VersionC
    );

    TestTrue(
        TEXT("Successful retry preserves version B as backup"),
        FinalBackup == VersionB
    );

    TestFalse(
        TEXT("Prepared temporary file is consumed after retry"),
        Fixture.EntryExists(
            Fixture.PreparedPaths.TemporaryFilePath
        )
    );

    return true;
}

// =========================================================
// BACKUP PROTECTION 01
// PRESERVE VALID BACKUP ON CORRUPTED MAIN
// =========================================================

MB_COMMITTER_TEST(PreserveValidBackupOnCorruptedMain)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version A"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> VersionA;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(VersionA)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version B"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    const TArray<uint8> CorruptedMain =
    {
        0xFF, 0x00, 0x7B
    };

    MB_COMMITTER_REQUIRE(
        Fixture.WriteOwnedFile(
            Fixture.InitialPaths.DesignFilePath,
            CorruptedMain
        )
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version C"))
    );

    TArray<uint8> VersionC;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(VersionC)
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TestTrue(
        TEXT("Replacement reports a warning"),
        Fixture.CommitResult.Status ==
            EStatus::SuccessWithWarnings
    );

    TestTrue(
        TEXT("Existing backup preservation is reported"),
        Fixture.CommitResult.bBackupPreserved
    );

    TestFalse(
        TEXT("Backup was not updated"),
        Fixture.CommitResult.bBackupUpdated
    );

    TArray<uint8> ActualMain;
    TArray<uint8> ActualBackup;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(ActualMain)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(ActualBackup)
    );

    TestTrue(
        TEXT("Main contains complete version C"),
        ActualMain == VersionC
    );

    TestTrue(
        TEXT("Valid backup A remains byte-identical"),
        ActualBackup == VersionA
    );

    TestFalse(
        TEXT("Prepared temporary file is consumed"),
        Fixture.EntryExists(
            Fixture.PreparedPaths.TemporaryFilePath
        )
    );

    return true;
}

// =========================================================
// BACKUP PROTECTION 02
// PRESERVE EXISTING CORRUPTED BACKUP
// =========================================================

MB_COMMITTER_TEST(PreserveCorruptedBackupOnCorruptedMain)
{
    MB_COMMITTER_FIXTURE();

    const TArray<uint8> CorruptedMain =
    {
        0xFF, 0x01
    };

    const TArray<uint8> CorruptedBackup =
    {
        0xFF, 0x02
    };

    MB_COMMITTER_REQUIRE(
        Fixture.WriteOwnedFile(
            Fixture.InitialPaths.DesignFilePath,
            CorruptedMain
        )
    );

    MB_COMMITTER_REQUIRE(
        Fixture.WriteOwnedFile(
            Fixture.InitialPaths.BackupFilePath,
            CorruptedBackup
        )
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Replacement"))
    );

    TArray<uint8> ExpectedMain;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(ExpectedMain)
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TestTrue(
        TEXT("Replacement reports a warning"),
        Fixture.CommitResult.Status ==
            EStatus::SuccessWithWarnings
    );

    TestTrue(
        TEXT("Existing backup was preserved"),
        Fixture.CommitResult.bBackupPreserved
    );

    TestFalse(
        TEXT("Existing backup was not updated"),
        Fixture.CommitResult.bBackupUpdated
    );

    TArray<uint8> ActualMain;
    TArray<uint8> ActualBackup;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(ActualMain)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(ActualBackup)
    );

    TestTrue(
        TEXT("Existing backup remains unchanged"),
        ActualBackup == CorruptedBackup
    );

    TestTrue(
        TEXT("Valid replacement becomes the main file"),
        ActualMain == ExpectedMain
    );

    return true;
}

// =========================================================
// BACKUP PROTECTION 03
// REPLACE CORRUPTED BACKUP WITH VALID MAIN
// =========================================================

MB_COMMITTER_TEST(ReplaceCorruptedBackupWithValidMain)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version A"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> VersionA;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(VersionA)
    );

    const TArray<uint8> CorruptedBackup =
    {
        0xFF, 0x00
    };

    MB_COMMITTER_REQUIRE(
        Fixture.WriteOwnedFile(
            Fixture.InitialPaths.BackupFilePath,
            CorruptedBackup
        )
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version B"))
    );

    TArray<uint8> VersionB;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(VersionB)
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    CheckSuccess(*this, Fixture);

    TestTrue(
        TEXT("Backup publication is reported"),
        Fixture.CommitResult.bBackupUpdated
    );

    TestFalse(
        TEXT("Corrupted backup was not preserved"),
        Fixture.CommitResult.bBackupPreserved
    );

    TArray<uint8> ActualMain;
    TArray<uint8> ActualBackup;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(ActualMain)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(ActualBackup)
    );

    TestTrue(
        TEXT("Backup contains valid version A"),
        ActualBackup == VersionA
    );

    TestTrue(
        TEXT("Main contains valid version B"),
        ActualMain == VersionB
    );

    return true;
}

// =========================================================
// BACKUP PROTECTION 04
// SKIP BACKUP OF EMPTY MAIN
// =========================================================

MB_COMMITTER_TEST(SkipBackupOfEmptyMain)
{
    MB_COMMITTER_FIXTURE();

    const TArray<uint8> EmptyBytes;

    MB_COMMITTER_REQUIRE(
        Fixture.WriteOwnedFile(
            Fixture.InitialPaths.DesignFilePath,
            EmptyBytes
        )
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Replacement"))
    );

    TArray<uint8> ExpectedMain;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(ExpectedMain)
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TestTrue(
        TEXT("Empty previous main produces a warning"),
        Fixture.CommitResult.Status ==
            EStatus::SuccessWithWarnings
    );

    TestFalse(
        TEXT("Empty document is not backed up"),
        Fixture.EntryExists(
            Fixture.InitialPaths.BackupFilePath
        )
    );

    TestFalse(
        TEXT("No backup publication occurred"),
        Fixture.CommitResult.bBackupUpdated
    );

    TestFalse(
        TEXT("No existing backup was preserved"),
        Fixture.CommitResult.bBackupPreserved
    );

    TArray<uint8> ActualMain;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(ActualMain)
    );

    TestTrue(
        TEXT("Valid document replaces the empty main"),
        ActualMain == ExpectedMain
    );

    return true;
}

// =========================================================
// BACKUP PROTECTION 05
// PROTECT UNSUPPORTED MAIN SCHEMA
// =========================================================

MB_COMMITTER_TEST(ProtectUnsupportedMainSchema)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version A"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version B"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> OriginalBackup;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(OriginalBackup)
    );

    FString FutureJson;

    MB_COMMITTER_REQUIRE(
        FFileHelper::LoadFileToString(
            FutureJson,
            *Fixture.InitialPaths.DesignFilePath
        )
    );

    const int32 Replacements =
        FutureJson.ReplaceInline(
            TEXT("\"schemaVersion\": 1"),
            TEXT("\"schemaVersion\": 999"),
            ESearchCase::CaseSensitive
        );

    MB_COMMITTER_REQUIRE(Replacements == 2);

    const FTCHARToUTF8 Utf8(
        *FutureJson,
        FutureJson.Len()
    );

    TArray<uint8> FutureBytes;

    FutureBytes.Append(
        reinterpret_cast<const uint8*>(Utf8.Get()),
        Utf8.Length()
    );

    MB_COMMITTER_REQUIRE(
        Fixture.WriteOwnedFile(
            Fixture.InitialPaths.DesignFilePath,
            FutureBytes
        )
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version C"))
    );

    TArray<uint8> PreparedBefore;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(PreparedBefore)
    );

    const FResult Result =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Fixture.PreparedPaths
        );

    CheckFailure(
        *this,
        Result,
        EStatus::UnsupportedSchemaVersion
    );

    TestFalse(
        TEXT("Backup was not updated"),
        Result.bBackupUpdated
    );

    TestEqual(
        TEXT("Failure identifies protected main"),
        Result.FilePath,
        Fixture.InitialPaths.DesignFilePath
    );

    TArray<uint8> MainAfter;
    TArray<uint8> BackupAfter;
    TArray<uint8> PreparedAfter;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(MainAfter)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(BackupAfter)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(PreparedAfter)
    );

    TestTrue(
        TEXT("Future document remains byte-identical"),
        MainAfter == FutureBytes
    );

    TestTrue(
        TEXT("Existing backup remains byte-identical"),
        BackupAfter == OriginalBackup
    );

    TestTrue(
        TEXT("Prepared replacement remains available"),
        PreparedAfter == PreparedBefore
    );

    return true;
}

// =========================================================
// BACKUP PROTECTION 06
// PROTECT UNSUPPORTED MAIN FORMAT
// =========================================================

MB_COMMITTER_TEST(ProtectUnsupportedMainFormat)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Original"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    FString UnsupportedJson;

    MB_COMMITTER_REQUIRE(
        FFileHelper::LoadFileToString(
            UnsupportedJson,
            *Fixture.InitialPaths.DesignFilePath
        )
    );

    const int32 Replacements =
        UnsupportedJson.ReplaceInline(
            TEXT("MachineBuilder.MachineDesign"),
            TEXT("OtherApplication.MachineDesign"),
            ESearchCase::CaseSensitive
        );

    MB_COMMITTER_REQUIRE(Replacements == 1);

    const FTCHARToUTF8 Utf8(
        *UnsupportedJson,
        UnsupportedJson.Len()
    );

    TArray<uint8> UnsupportedBytes;

    UnsupportedBytes.Append(
        reinterpret_cast<const uint8*>(Utf8.Get()),
        Utf8.Length()
    );

    MB_COMMITTER_REQUIRE(
        Fixture.WriteOwnedFile(
            Fixture.InitialPaths.DesignFilePath,
            UnsupportedBytes
        )
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Replacement"))
    );

    TArray<uint8> PreparedBefore;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(PreparedBefore)
    );

    const FResult Result =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Fixture.PreparedPaths
        );

    CheckFailure(
        *this,
        Result,
        EStatus::InvalidFormat
    );

    TestFalse(
        TEXT("Unsupported document is not backed up"),
        Fixture.EntryExists(
            Fixture.InitialPaths.BackupFilePath
        )
    );

    TestFalse(
        TEXT("Backup publication did not occur"),
        Result.bBackupUpdated
    );

    TArray<uint8> MainAfter;
    TArray<uint8> PreparedAfter;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(MainAfter)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(PreparedAfter)
    );

    TestTrue(
        TEXT("Unsupported document remains unchanged"),
        MainAfter == UnsupportedBytes
    );

    TestTrue(
        TEXT("Prepared document remains unchanged"),
        PreparedAfter == PreparedBefore
    );

    return true;
}

// =========================================================
// BACKUP PROTECTION 07
// PROTECT OVERSIZED MAIN AND EXISTING BACKUP
// =========================================================

MB_COMMITTER_TEST(ProtectOversizedMainWithExistingBackup)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version A"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version B"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> OriginalBackup;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(OriginalBackup)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.CreateOversizedFile(
            Fixture.InitialPaths.DesignFilePath
        )
    );

    TArray<uint8> OriginalMain;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(OriginalMain)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version C"))
    );

    TArray<uint8> PreparedBefore;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(PreparedBefore)
    );

    const FResult Result =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Fixture.PreparedPaths
        );

    CheckFailure(
        *this,
        Result,
        EStatus::FileBackupFailed
    );

    TestFalse(
        TEXT("Existing backup was not updated"),
        Result.bBackupUpdated
    );

    TArray<uint8> MainAfter;
    TArray<uint8> BackupAfter;
    TArray<uint8> PreparedAfter;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(MainAfter)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(BackupAfter)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(PreparedAfter)
    );

    TestTrue(
        TEXT("Oversized main document remains unchanged"),
        MainAfter == OriginalMain
    );

    TestTrue(
        TEXT("Existing backup remains unchanged"),
        BackupAfter == OriginalBackup
    );

    TestTrue(
        TEXT("Prepared replacement remains unchanged"),
        PreparedAfter == PreparedBefore
    );

    TestFalse(
        TEXT("No temporary backup was published"),
        Fixture.EntryExists(
            Fixture.PreparedPaths.TemporaryBackupFilePath
        )
    );

    return true;
}

// =========================================================
// BACKUP PROTECTION 08
// PRESERVE BACKUP ON NATIVE REPLACEMENT FAILURE
// =========================================================

MB_COMMITTER_TEST(PreserveBackupOnCorruptedMainReplacementFailure)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version A"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version B"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> OriginalBackup;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(OriginalBackup)
    );

    const TArray<uint8> CorruptedMain =
    {
        0xFF, 0x00, 0x7B
    };

    MB_COMMITTER_REQUIRE(
        Fixture.WriteOwnedFile(
            Fixture.InitialPaths.DesignFilePath,
            CorruptedMain
        )
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version C"))
    );

    TArray<uint8> VersionC;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(VersionC)
    );

    FString NativePath =
        Fixture.InitialPaths.DesignFilePath;

    NativePath.ReplaceInline(
        TEXT("/"),
        TEXT("\\")
    );

    struct FScopedNativeFileLock
    {
        HANDLE Handle = INVALID_HANDLE_VALUE;

        ~FScopedNativeFileLock()
        {
            Release();
        }

        void Release()
        {
            if (Handle != INVALID_HANDLE_VALUE)
            {
                ::CloseHandle(Handle);

                Handle = INVALID_HANDLE_VALUE;
            }
        }
    };

    FScopedNativeFileLock Lock;

    Lock.Handle = ::CreateFileW(
        *NativePath,
        GENERIC_READ,
        FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );

    if (Lock.Handle == INVALID_HANDLE_VALUE)
    {
        const DWORD ErrorCode = ::GetLastError();

        AddError(
            FString::Printf(
                TEXT("Unable to acquire native file lock. Windows error: %lu."),
                static_cast<unsigned long>(ErrorCode)
            )
        );

        return false;
    }

    const FResult Failed =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Fixture.PreparedPaths
        );

    Lock.Release();

    CheckFailure(
        *this,
        Failed,
        EStatus::FileReplaceFailed
    );

    if (Failed.Status != EStatus::FileReplaceFailed)
    {
        return false;
    }

    TestTrue(
        TEXT("Backup preservation is reported on failure"),
        Failed.bBackupPreserved
    );

    TestFalse(
        TEXT("Valid backup was not replaced"),
        Failed.bBackupUpdated
    );

    TArray<uint8> MainAfterFailure;
    TArray<uint8> BackupAfterFailure;
    TArray<uint8> TemporaryAfterFailure;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(MainAfterFailure)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(BackupAfterFailure)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(TemporaryAfterFailure)
    );

    TestTrue(
        TEXT("Main is unchanged after failed replacement"),
        MainAfterFailure == CorruptedMain
    );

    TestTrue(
        TEXT("Valid backup survives failed replacement"),
        BackupAfterFailure == OriginalBackup
    );

    TestTrue(
        TEXT("Prepared version C survives failed replacement"),
        TemporaryAfterFailure == VersionC
    );

    // Retry the same prepared document after
    // releasing the native file lock.

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TestTrue(
        TEXT("Retry succeeds with warnings"),
        Fixture.CommitResult.Status ==
            EStatus::SuccessWithWarnings
    );

    TestTrue(
        TEXT("Retry preserves the existing backup"),
        Fixture.CommitResult.bBackupPreserved
    );

    TestFalse(
        TEXT("Retry does not update the backup"),
        Fixture.CommitResult.bBackupUpdated
    );

    TArray<uint8> FinalMain;
    TArray<uint8> FinalBackup;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(FinalMain)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(FinalBackup)
    );

    TestTrue(
        TEXT("Retry publishes version C"),
        FinalMain == VersionC
    );

    TestTrue(
        TEXT("Original valid backup is still available"),
        FinalBackup == OriginalBackup
    );

    TestFalse(
        TEXT("Temporary file is consumed after retry"),
        Fixture.EntryExists(
            Fixture.PreparedPaths.TemporaryFilePath
        )
    );

    return true;
}

// =========================================================
// PREPARED DOCUMENT VALIDATION HELPERS
// =========================================================

namespace MachineDesignFileCommitterTests
{
    static TArray<uint8> EncodePreparedTestJson(
        const FString& Json)
    {
        const FTCHARToUTF8 Utf8(
            *Json,
            Json.Len()
        );

        TArray<uint8> Bytes;

        Bytes.Append(
            reinterpret_cast<const uint8*>(Utf8.Get()),
            Utf8.Length()
        );

        return Bytes;
    }

    static bool CheckRejectedPreparedDocument(
        FAutomationTestBase& Test,
        FFixture& Fixture,
        const TArray<uint8>& InvalidBytes,
        EStatus ExpectedStatus)
    {
        if (!Test.TestTrue(
                TEXT("Invalid prepared document written"),
                Fixture.WriteOwnedFile(
                    Fixture.PreparedPaths.TemporaryFilePath,
                    InvalidBytes
                )))
        {
            Test.AddError(Fixture.Error);
            return false;
        }

        const FResult Result =
            Fixture.AttemptCommit(
                Fixture.BaseName,
                Fixture.PreparedPaths
            );

        CheckFailure(
            Test,
            Result,
            ExpectedStatus
        );

        Test.TestEqual(
            TEXT("Failure identifies prepared document"),
            Result.FilePath,
            Fixture.PreparedPaths.TemporaryFilePath
        );

        Test.TestFalse(
            TEXT("Backup publication did not occur"),
            Result.bBackupUpdated
        );

        Test.TestFalse(
            TEXT("Backup preservation policy was not reached"),
            Result.bBackupPreserved
        );

        Test.TestFalse(
            TEXT("Temporary backup was not created"),
            Fixture.EntryExists(
                Fixture.PreparedPaths.TemporaryBackupFilePath
            )
        );

        TArray<uint8> RetainedBytes;

        if (!Test.TestTrue(
                TEXT("Rejected prepared file remains readable"),
                Fixture.ReadTemporary(RetainedBytes)))
        {
            Test.AddError(Fixture.Error);
            return false;
        }

        Test.TestTrue(
            TEXT("Rejected document remains byte-identical"),
            RetainedBytes == InvalidBytes
        );

        return
            !Result.IsSuccess() &&
            Result.Status == ExpectedStatus;
    }
}

// =========================================================
// PREPARED DOCUMENT VALIDATION 01
// REJECT INVALID UTF-8
// =========================================================

MB_COMMITTER_TEST(RejectPreparedInvalidUtf8)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    const TArray<uint8> InvalidBytes =
    {
        0xFF,
        0x00,
        0x7B
    };

    if (!CheckRejectedPreparedDocument(
            *this,
            Fixture,
            InvalidBytes,
            EStatus::InvalidEncoding))
    {
        return false;
    }

    CheckUncommitted(*this, Fixture);

    return true;
}

// =========================================================
// PREPARED DOCUMENT VALIDATION 02
// REJECT INVALID JSON
// =========================================================

MB_COMMITTER_TEST(RejectPreparedInvalidJson)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    const TArray<uint8> InvalidBytes =
        EncodePreparedTestJson(
            TEXT("{\"design\":")
        );

    if (!CheckRejectedPreparedDocument(
            *this,
            Fixture,
            InvalidBytes,
            EStatus::InvalidJson))
    {
        return false;
    }

    CheckUncommitted(*this, Fixture);

    return true;
}

// =========================================================
// PREPARED DOCUMENT VALIDATION 03
// REJECT UNSUPPORTED SCHEMA
// =========================================================

MB_COMMITTER_TEST(RejectPreparedUnsupportedSchema)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    FString FutureJson;

    MB_COMMITTER_REQUIRE(
        FFileHelper::LoadFileToString(
            FutureJson,
            *Fixture.PreparedPaths.TemporaryFilePath
        )
    );

    const int32 Replacements =
        FutureJson.ReplaceInline(
            TEXT("\"schemaVersion\": 1"),
            TEXT("\"schemaVersion\": 999"),
            ESearchCase::CaseSensitive
        );

    MB_COMMITTER_REQUIRE(Replacements == 2);

    const TArray<uint8> FutureBytes =
        EncodePreparedTestJson(FutureJson);

    if (!CheckRejectedPreparedDocument(
            *this,
            Fixture,
            FutureBytes,
            EStatus::UnsupportedSchemaVersion))
    {
        return false;
    }

    CheckUncommitted(*this, Fixture);

    return true;
}

// =========================================================
// PREPARED DOCUMENT VALIDATION 04
// REJECT INVALID TOPOLOGY
// =========================================================

MB_COMMITTER_TEST(RejectPreparedInvalidTopology)
{
    MB_COMMITTER_FIXTURE();

    // Create a structurally valid design containing
    // two unresolved nodes and one connection.

    FMachineDesignRestorationData Data;

    Data.SchemaVersion =
        FMachineDesign::CurrentSchemaVersion;

    Data.Identity =
        Fixture.Design.GetIdentity();

    Data.DisplayName =
        TEXT("Prepared Topology Test");

    FMachineDesignNode NodeA;

    NodeA.DesignNodeID =
        FGuid::NewGuid();

    NodeA.DefinitionIdentity.PartDefinitionID =
        FGuid::NewGuid();

    NodeA.DefinitionIdentity.DefinitionVersion =
        1;

    NodeA.RelativeTransform =
        FTransform::Identity;

    FMachineDesignNode NodeB = NodeA;

    NodeB.DesignNodeID =
        FGuid::NewGuid();

    NodeB.RelativeTransform.SetTranslation(
        FVector(100.0, 0.0, 0.0)
    );

    Data.Nodes.Add(NodeA);
    Data.Nodes.Add(NodeB);

    FMachineDesignConnection Connection;

    Connection.DesignConnectionID =
        FGuid::NewGuid();

    Connection.NodeA =
        NodeA.DesignNodeID;

    Connection.NodeB =
        NodeB.DesignNodeID;

    Connection.SocketA =
        FName(TEXT("MountA"));

    Connection.SocketB =
        FName(TEXT("MountB"));

    Connection.ConnectionType =
        EConnectionType::Structural;

    Data.Connections.Add(Connection);

    const FResult RestoreResult =
        FMachineDesignRestoration::Restore(
            Data,
            Fixture.Registry,
            Fixture.Design
        );

    MB_COMMITTER_REQUIRE(
        RestoreResult.IsSuccess()
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    FString Json;

    MB_COMMITTER_REQUIRE(
        FFileHelper::LoadFileToString(
            Json,
            *Fixture.PreparedPaths.TemporaryFilePath
        )
    );

    // Replace the connection endpoint with a valid
    // GUID that does not identify an existing node.

    const FString OriginalEndpoint =
        FString::Printf(
            TEXT("\"nodeB\": \"%s\""),
            *NodeB.DesignNodeID.ToString(
                EGuidFormats::DigitsWithHyphens
            ).ToLower()
        );

    const FString MissingEndpoint =
        FString::Printf(
            TEXT("\"nodeB\": \"%s\""),
            *FGuid::NewGuid().ToString(
                EGuidFormats::DigitsWithHyphens
            ).ToLower()
        );

    const int32 Replacements =
        Json.ReplaceInline(
            *OriginalEndpoint,
            *MissingEndpoint,
            ESearchCase::CaseSensitive
        );

    MB_COMMITTER_REQUIRE(Replacements == 1);

    const TArray<uint8> InvalidBytes =
        EncodePreparedTestJson(Json);

    if (!CheckRejectedPreparedDocument(
            *this,
            Fixture,
            InvalidBytes,
            EStatus::ValidationFailed))
    {
        return false;
    }

    CheckUncommitted(*this, Fixture);

    return true;
}

// =========================================================
// PREPARED DOCUMENT VALIDATION 05
// PRESERVE MAIN ON INVALID PREPARED DOCUMENT
// =========================================================

MB_COMMITTER_TEST(PreserveMainOnInvalidPreparedDocument)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Original Main"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> OriginalMain;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(OriginalMain)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Replacement"))
    );

    const TArray<uint8> InvalidBytes =
        EncodePreparedTestJson(
            TEXT("{\"broken\":")
        );

    if (!CheckRejectedPreparedDocument(
            *this,
            Fixture,
            InvalidBytes,
            EStatus::InvalidJson))
    {
        return false;
    }

    TArray<uint8> MainAfter;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(MainAfter)
    );

    TestTrue(
        TEXT("Existing main remains byte-identical"),
        MainAfter == OriginalMain
    );

    TestFalse(
        TEXT("Rejected prepared file does not trigger backup creation"),
        Fixture.EntryExists(
            Fixture.InitialPaths.BackupFilePath
        )
    );

    return true;
}

// =========================================================
// PREPARED DOCUMENT VALIDATION 06
// PRESERVE EXISTING BACKUP
// =========================================================

MB_COMMITTER_TEST(PreserveBackupOnInvalidPreparedDocument)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version A"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version B"))
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> MainBefore;
    TArray<uint8> BackupBefore;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(MainBefore)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(BackupBefore)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareVersion(TEXT("Version C"))
    );

    const TArray<uint8> InvalidBytes =
    {
        0xC0,
        0xAF
    };

    if (!CheckRejectedPreparedDocument(
            *this,
            Fixture,
            InvalidBytes,
            EStatus::InvalidEncoding))
    {
        return false;
    }

    TArray<uint8> MainAfter;
    TArray<uint8> BackupAfter;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(MainAfter)
    );

    MB_COMMITTER_REQUIRE(
        Fixture.ReadBackup(BackupAfter)
    );

    TestTrue(
        TEXT("Current main survives rejected replacement"),
        MainAfter == MainBefore
    );

    TestTrue(
        TEXT("Previous backup survives rejected replacement"),
        BackupAfter == BackupBefore
    );

    return true;
}

// =========================================================
// PREPARED DOCUMENT VALIDATION 07
// ACCEPT UNRESOLVED DESIGN
// =========================================================

MB_COMMITTER_TEST(AcceptPreparedUnresolvedDesign)
{
    MB_COMMITTER_FIXTURE();

    FMachineDesignRestorationData Data;

    Data.SchemaVersion =
        FMachineDesign::CurrentSchemaVersion;

    Data.Identity =
        Fixture.Design.GetIdentity();

    Data.DisplayName =
        TEXT("Unresolved Prepared Design");

    FMachineDesignNode Node;

    Node.DesignNodeID =
        FGuid::NewGuid();

    Node.DefinitionIdentity.PartDefinitionID =
        FGuid::NewGuid();

    Node.DefinitionIdentity.DefinitionVersion =
        1;

    Node.RelativeTransform =
        FTransform::Identity;

    Data.Nodes.Add(Node);

    const FResult RestoreResult =
        FMachineDesignRestoration::Restore(
            Data,
            Fixture.Registry,
            Fixture.Design
        );

    MB_COMMITTER_REQUIRE(
        RestoreResult.IsSuccess()
    );

    TestTrue(
        TEXT("Missing definition is reported as a warning"),
        RestoreResult.HasWarnings()
    );

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    TArray<uint8> ExpectedBytes;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(ExpectedBytes)
    );

    MB_COMMITTER_REQUIRE(Fixture.Commit());

    TArray<uint8> ActualBytes;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadMain(ActualBytes)
    );

    TestTrue(
        TEXT("Unresolved document is published byte-for-byte"),
        ActualBytes == ExpectedBytes
    );

    FMachineDesign Loaded;

    const FResult LoadResult =
        FReader::Load(
            Fixture.BaseName,
            Fixture.Registry,
            Loaded
        );

    TestTrue(
        TEXT("Committed unresolved design is loadable"),
        LoadResult.IsSuccess()
    );

    TestTrue(
        TEXT("Load reports unresolved definition warning"),
        LoadResult.Status ==
            EStatus::SuccessWithWarnings
    );

    TestEqual(
        TEXT("Unresolved node remains available"),
        Loaded.GetNodeCount(),
        1
    );

    if (Loaded.GetNodeCount() == 1)
    {
        const FMachineDesignNode& LoadedNode =
            Loaded.GetNodes()[0];

        TestTrue(
            TEXT("Node identity is preserved"),
            LoadedNode.DesignNodeID ==
                Node.DesignNodeID
        );

        TestTrue(
            TEXT("Missing definition identity is preserved"),
            LoadedNode.DefinitionIdentity ==
                Node.DefinitionIdentity
        );
    }

    return true;
}

// =========================================================
// PREPARED DOCUMENT VALIDATION 08
// RETAIN INVALID PREPARED DOCUMENT
// =========================================================

MB_COMMITTER_TEST(RetainInvalidPreparedDocument)
{
    MB_COMMITTER_FIXTURE();

    MB_COMMITTER_REQUIRE(
        Fixture.PrepareCurrentDesign()
    );

    const TArray<uint8> InvalidBytes =
        EncodePreparedTestJson(
            TEXT("{\"incomplete\":")
        );

    if (!CheckRejectedPreparedDocument(
            *this,
            Fixture,
            InvalidBytes,
            EStatus::InvalidJson))
    {
        return false;
    }

    // Repeating the failed operation must not consume
    // or modify the rejected document.

    const FResult Repeated =
        Fixture.AttemptCommit(
            Fixture.BaseName,
            Fixture.PreparedPaths
        );

    CheckFailure(
        *this,
        Repeated,
        EStatus::InvalidJson
    );

    TArray<uint8> RetainedBytes;

    MB_COMMITTER_REQUIRE(
        Fixture.ReadTemporary(RetainedBytes)
    );

    TestTrue(
        TEXT("Rejected bytes survive repeated commit attempts"),
        RetainedBytes == InvalidBytes
    );

    CheckUncommitted(*this, Fixture);

    return true;
}

#undef MB_COMMITTER_REQUIRE
#undef MB_COMMITTER_FIXTURE
#undef MB_COMMITTER_TEST

#endif
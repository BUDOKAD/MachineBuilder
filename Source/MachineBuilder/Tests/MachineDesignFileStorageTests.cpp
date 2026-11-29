#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS

#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformFile.h"
#include "Windows/WindowsHWrapper.h"

#include "Persistence/MachineDesignFileStorage.h"
#include "Persistence/MachineDesignFilePaths.h"
#include "Persistence/MachineDesignRestoration.h"
#include "Persistence/MachineDesignSerializer.h"
#include "Persistence/MachineDesignUtf8Codec.h"

#include "Design/MachineDesign.h"
#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"

#include "UObject/UObjectGlobals.h"
#include "UObject/StrongObjectPtr.h"

namespace MachineDesignFileStorageTests
{
    using FStorage = FMachineDesignFileStorage;
    using FResult = FMachineDesignPersistenceResult;
    using FPathSet = FMachineDesignFilePathSet;

    using EStatus = EMachineDesignPersistenceStatus;
    using ECode = EMachineDesignValidationCode;

    // =================================================
    // DESIGN COMPARISON
    // =================================================

    static bool DesignsMatch(
        const FMachineDesign& A,
        const FMachineDesign& B)
    {
        if (!(A.GetIdentity() == B.GetIdentity()) ||
            A.GetSchemaVersion() != B.GetSchemaVersion() ||
            A.GetParentRevisionID() != B.GetParentRevisionID() ||
            !A.GetDisplayName().Equals(
                B.GetDisplayName(),
                ESearchCase::CaseSensitive) ||
            !A.GetDescription().Equals(
                B.GetDescription(),
                ESearchCase::CaseSensitive) ||
            A.GetNodeCount() != B.GetNodeCount() ||
            A.GetConnectionCount() != B.GetConnectionCount())
        {
            return false;
        }

        for (int32 Index = 0;
             Index < A.GetNodeCount();
             ++Index)
        {
            const FMachineDesignNode& X =
                A.GetNodes()[Index];

            const FMachineDesignNode& Y =
                B.GetNodes()[Index];

            if (X.DesignNodeID != Y.DesignNodeID ||
                X.DefinitionIdentity != Y.DefinitionIdentity ||
                !X.RelativeTransform.Equals(
                    Y.RelativeTransform,
                    1.0e-6))
            {
                return false;
            }
        }

        for (int32 Index = 0;
             Index < A.GetConnectionCount();
             ++Index)
        {
            const FMachineDesignConnection& X =
                A.GetConnections()[Index];

            const FMachineDesignConnection& Y =
                B.GetConnections()[Index];

            if (X.DesignConnectionID != Y.DesignConnectionID ||
                X.NodeA != Y.NodeA ||
                X.NodeB != Y.NodeB ||
                X.SocketA != Y.SocketA ||
                X.SocketB != Y.SocketB ||
                X.ConnectionType != Y.ConnectionType)
            {
                return false;
            }
        }

        return true;
    }

    // =================================================
    // TEST FIXTURE
    // =================================================

    struct FFixture
    {
        IPlatformFile& PlatformFile;

        FString BaseName;
        FString Error;

        FPathSet Paths;

        TStrongObjectPtr<UMachinePartDefinition> Definition;

        FMachinePartRegistry Registry;

        FMachineDesignRestorationData Data;

        FMachineDesign Design;
        FMachineDesign Loaded;

        FResult LastResult;

        bool bReady = false;
        bool bOwnsNamespace = false;

        TArray<FString> OwnedDirectories;

        explicit FFixture(bool bPopulated = true)
            : PlatformFile(
                FPlatformFileManager::Get().GetPlatformFile())
        {
            BaseName =
                TEXT("MBTest_Storage_") +
                FGuid::NewGuid().ToString(
                    EGuidFormats::Digits);

            const FResult PathResult =
                FMachineDesignFilePaths::BuildPaths(
                    BaseName,
                    Paths);

            if (!PathResult.IsSuccess())
            {
                Error = PathResult.Message.ToString();
                return;
            }

            if (!PlatformFile.DirectoryExists(
                    *Paths.RootDirectory) &&
                !PlatformFile.CreateDirectoryTree(
                    *Paths.RootDirectory))
            {
                Error = TEXT("Storage directory creation failed.");
                return;
            }

            // Reserve an isolated filename namespace
            // under the single-writer assumption.

            TArray<FString> Existing;

            IFileManager::Get().FindFiles(
                Existing,
                *FPaths::Combine(
                    Paths.RootDirectory,
                    Paths.FileName + TEXT("*")),
                true,
                true);

            if (!Existing.IsEmpty())
            {
                Error = TEXT("Test namespace collision.");
                return;
            }

            bOwnsNamespace = true;

            Data.SchemaVersion =
                FMachineDesign::CurrentSchemaVersion;

            Data.Identity.MachineDesignID =
                FGuid::NewGuid();

            Data.Identity.RevisionID =
                FGuid::NewGuid();

            Data.ParentRevisionID =
                FGuid::NewGuid();

            Data.DisplayName =
                TEXT("Storage Test Machine");

            Data.Description =
                TEXT("Original storage test description.");

            if (bPopulated && !CreateTopology())
            {
                return;
            }

            bReady = RebuildDesign();
        }

        ~FFixture()
        {
            if (!bOwnsNamespace)
            {
                return;
            }

            // Remove only files belonging to the unique
            // namespace reserved by this fixture.

            TArray<FString> Files;

            IFileManager::Get().FindFiles(
                Files,
                *FPaths::Combine(
                    Paths.RootDirectory,
                    Paths.FileName + TEXT("*")),
                true,
                false);

            for (const FString& Name : Files)
            {
                if (Name != Paths.FileName &&
                    !Name.StartsWith(
                        Paths.FileName + TEXT("."),
                        ESearchCase::CaseSensitive))
                {
                    continue;
                }

                const FString FullPath =
                    FPaths::Combine(
                        Paths.RootDirectory,
                        Name);

                if (!PlatformFile.DeleteFile(*FullPath))
                {
                    UE_LOG(
                        LogTemp,
                        Error,
                        TEXT("Storage test cleanup failed: %s"),
                        *FullPath);
                }
            }

            for (const FString& Directory : OwnedDirectories)
            {
                if (PlatformFile.DirectoryExists(*Directory) &&
                    !PlatformFile.DeleteDirectory(*Directory))
                {
                    UE_LOG(
                        LogTemp,
                        Error,
                        TEXT("Test directory cleanup failed: %s"),
                        *Directory);
                }
            }
        }

        bool CreateTopology()
        {
            Definition.Reset(
                NewObject<UMachinePartDefinition>(
                    GetTransientPackage(),
                    NAME_None,
                    RF_Transient));

            if (!Definition.Get())
            {
                Error = TEXT("Test definition creation failed.");
                return false;
            }

            Definition->PartID =
                FName(TEXT("FileStorageTestPart"));

            Definition->MassKg = 10.0f;

            FMachineAttachmentPoint SocketA;

            SocketA.SocketName =
                FName(TEXT("MountA"));

            SocketA.ConnectionType =
                EConnectionType::Structural;

            FMachineAttachmentPoint SocketB = SocketA;

            SocketB.SocketName =
                FName(TEXT("MountB"));

            Definition->AttachmentPoints.Add(SocketA);
            Definition->AttachmentPoints.Add(SocketB);

            Definition->InitializeDefinitionIdentity();

            if (!Registry.RegisterDefinition(
                    Definition.Get(),
                    Error))
            {
                return false;
            }

            for (int32 Index = 0; Index < 3; ++Index)
            {
                FMachineDesignNode Node;

                Node.DesignNodeID =
                    FGuid::NewGuid();

                Node.DefinitionIdentity =
                    Definition->GetDefinitionIdentity();

                Node.RelativeTransform =
                    FTransform(
                        FRotator(
                            Index * 10.0,
                            Index * 15.0,
                            Index * 5.0),
                        FVector(
                            Index * 100.125,
                            Index * -20.5,
                            Index * 30.25),
                        FVector(1.0, 1.0, 1.0));

                Data.Nodes.Add(Node);
            }

            for (int32 Index = 0; Index < 2; ++Index)
            {
                FMachineDesignConnection Connection;

                Connection.DesignConnectionID =
                    FGuid::NewGuid();

                Connection.NodeA =
                    Data.Nodes[Index].DesignNodeID;

                Connection.NodeB =
                    Data.Nodes[Index + 1].DesignNodeID;

                Connection.SocketA =
                    FName(TEXT("MountA"));

                Connection.SocketB =
                    FName(TEXT("MountB"));

                Connection.ConnectionType =
                    EConnectionType::Structural;

                Data.Connections.Add(Connection);
            }

            return true;
        }

        bool RebuildDesign()
        {
            LastResult =
                FMachineDesignRestoration::Restore(
                    Data,
                    Registry,
                    Design);

            if (!LastResult.IsSuccess())
            {
                Error = LastResult.Message.ToString();
                return false;
            }

            return true;
        }

        bool AdvanceVersion(const FString& Name)
        {
            Data.ParentRevisionID =
                Data.Identity.RevisionID;

            Data.Identity.RevisionID =
                FGuid::NewGuid();

            Data.DisplayName = Name;

            return RebuildDesign();
        }

        bool Save()
        {
            LastResult =
                FStorage::Save(
                    BaseName,
                    Design,
                    Registry);

            if (!LastResult.IsSuccess())
            {
                Error = LastResult.Message.ToString();
                return false;
            }

            return true;
        }

        bool Load()
        {
            LastResult =
                FStorage::Load(
                    BaseName,
                    Registry,
                    Loaded);

            if (!LastResult.IsSuccess())
            {
                Error = LastResult.Message.ToString();
                return false;
            }

            return true;
        }

        bool LoadBackup()
        {
            LastResult =
                FStorage::LoadBackup(
                    BaseName,
                    Registry,
                    Loaded);

            if (!LastResult.IsSuccess())
            {
                Error = LastResult.Message.ToString();
                return false;
            }

            return true;
        }

        bool SaveTwoVersions()
        {
            return
                Save() &&
                AdvanceVersion(TEXT("Version B")) &&
                Save();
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
                    *Path);

                return false;
            }

            return true;
        }

        bool ReadMain(TArray<uint8>& OutBytes)
        {
            return ReadBytes(
                Paths.DesignFilePath,
                OutBytes);
        }

        bool ReadBackup(TArray<uint8>& OutBytes)
        {
            return ReadBytes(
                Paths.BackupFilePath,
                OutBytes);
        }

        bool CorruptFile(const FString& Path)
        {
            // Only allow corruption of this fixture's
            // existing main or backup file.

            if (Path != Paths.DesignFilePath &&
                Path != Paths.BackupFilePath)
            {
                Error = TEXT("Unexpected corruption target.");
                return false;
            }

            if (!PlatformFile.FileExists(*Path))
            {
                Error = TEXT("Corruption target does not exist.");
                return false;
            }

            return FFileHelper::SaveStringToFile(
                TEXT("{\"broken\":"),
                *Path,
                FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        }

        bool CreateBlockingDirectory(const FString& Path)
        {
            if (!bOwnsNamespace ||
                (Path != Paths.DesignFilePath &&
                 Path != Paths.BackupFilePath))
            {
                Error = TEXT("Invalid test directory target.");
                return false;
            }

            if (PlatformFile.FileExists(*Path) ||
                PlatformFile.DirectoryExists(*Path))
            {
                Error = TEXT("Blocking directory collision.");
                return false;
            }

            if (!PlatformFile.CreateDirectory(*Path))
            {
                Error = TEXT("Unable to create blocking directory.");
                return false;
            }

            OwnedDirectories.Add(Path);

            return true;
        }

        TArray<FString> FindTemporaryFiles() const
        {
            TArray<FString> Files;

            IFileManager::Get().FindFiles(
                Files,
                *FPaths::Combine(
                    Paths.RootDirectory,
                    Paths.FileName + TEXT(".*.tmp")),
                true,
                false);

            return Files;
        }
    };

    // =================================================
    // ASSERTION HELPERS
    // =================================================

    static void CheckFailure(
        FAutomationTestBase& Test,
        const FResult& Result,
        EStatus Expected)
    {
        Test.TestFalse(
            TEXT("Operation fails"),
            Result.IsSuccess());

        Test.TestTrue(
            TEXT("Expected failure status"),
            Result.Status == Expected);

        Test.TestFalse(
            TEXT("Failure includes diagnostic"),
            Result.Message.IsEmpty());

        if (Result.Status != Expected)
        {
            Test.AddError(
                FString::Printf(
                    TEXT("Expected status %d, received %d: %s"),
                    static_cast<int32>(Expected),
                    static_cast<int32>(Result.Status),
                    *Result.Message.ToString()));
        }
    }

    static void CheckRoundTrip(
        FAutomationTestBase& Test,
        const FFixture& Fixture)
    {
        Test.TestTrue(
            TEXT("Complete design survives round-trip"),
            DesignsMatch(
                Fixture.Design,
                Fixture.Loaded));
    }
}

#define MB_STORAGE_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineStorage##TestName##Test, \
        "MachineBuilder.Persistence.FileStorage." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineStorage##TestName##Test::RunTest( \
        const FString& Parameters)

#define MB_STORAGE_FIXTURE(Populated) \
    using namespace MachineDesignFileStorageTests; \
    FFixture Fixture(Populated); \
    if (!Fixture.bReady) \
    { \
        AddError(Fixture.Error); \
        return false; \
    }

#define MB_STORAGE_REQUIRE(Expression) \
    if (!TestTrue(TEXT(#Expression), (Expression))) \
    { \
        if (!Fixture.Error.IsEmpty()) \
        { \
            AddError(Fixture.Error); \
        } \
        return false; \
    }

// =========================================================
// 01 - SAVE NEW DESIGN
// =========================================================

MB_STORAGE_TEST(SaveNewDesign)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.Save());

    TestTrue(
        TEXT("Main file exists"),
        Fixture.PlatformFile.FileExists(
            *Fixture.Paths.DesignFilePath));

    TestFalse(
        TEXT("First save has no backup"),
        Fixture.PlatformFile.FileExists(
            *Fixture.Paths.BackupFilePath));

    TestEqual(
        TEXT("No temporary files remain"),
        Fixture.FindTemporaryFiles().Num(),
        0);

    TestTrue(
        TEXT("Expected success status"),
        Fixture.LastResult.Status == EStatus::Success);

    return true;
}

// =========================================================
// 02 - EMPTY DESIGN
// =========================================================

MB_STORAGE_TEST(SaveAndLoadEmptyDesign)
{
    MB_STORAGE_FIXTURE(false);

    MB_STORAGE_REQUIRE(Fixture.Save());
    MB_STORAGE_REQUIRE(Fixture.Load());

    TestTrue(
        TEXT("Loaded design remains empty"),
        Fixture.Loaded.IsEmpty());

    CheckRoundTrip(*this, Fixture);

    return true;
}

// =========================================================
// 03 - POPULATED DESIGN
// =========================================================

MB_STORAGE_TEST(SaveAndLoadPopulatedDesign)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.Save());
    MB_STORAGE_REQUIRE(Fixture.Load());

    TestEqual(
        TEXT("Three nodes loaded"),
        Fixture.Loaded.GetNodeCount(),
        3);

    TestEqual(
        TEXT("Two connections loaded"),
        Fixture.Loaded.GetConnectionCount(),
        2);

    CheckRoundTrip(*this, Fixture);

    return true;
}

// =========================================================
// 04 - UNICODE DESIGN
// =========================================================

MB_STORAGE_TEST(SaveAndLoadUnicodeDesign)
{
    MB_STORAGE_FIXTURE(true);

    Fixture.Data.DisplayName =
        TEXT("Za\u017C\u00F3\u0142\u0107 Machine");

    Fixture.Data.Description =
        TEXT("Polish: \u0141\u00F3d\u017A\n")
        TEXT("Japanese: \u65E5\u672C\u8A9E\n")
        TEXT("Emoji: \U0001F680\n")
        TEXT("Quotes: \"Test\"");

    MB_STORAGE_REQUIRE(Fixture.RebuildDesign());
    MB_STORAGE_REQUIRE(Fixture.Save());
    MB_STORAGE_REQUIRE(Fixture.Load());

    CheckRoundTrip(*this, Fixture);

    return true;
}

// =========================================================
// 05 - DESIGN IDENTITY
// =========================================================

MB_STORAGE_TEST(PreserveDesignIdentity)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.Save());

    Fixture.Loaded =
        FMachineDesign::CreateNew(
            TEXT("Previous Output"));

    MB_STORAGE_REQUIRE(Fixture.Load());

    TestTrue(
        TEXT("Design and revision identities preserved"),
        Fixture.Loaded.GetIdentity() ==
            Fixture.Design.GetIdentity());

    TestTrue(
        TEXT("Parent revision preserved"),
        Fixture.Loaded.GetParentRevisionID() ==
            Fixture.Design.GetParentRevisionID());

    return true;
}

// =========================================================
// 06 - COMPLETE TOPOLOGY
// =========================================================

MB_STORAGE_TEST(PreserveCompleteTopology)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.Save());
    MB_STORAGE_REQUIRE(Fixture.Load());

    for (const FMachineDesignNode& Node :
         Fixture.Design.GetNodes())
    {
        TestNotNull(
            TEXT("Original node exists"),
            Fixture.Loaded.FindNode(Node.DesignNodeID));
    }

    for (const FMachineDesignConnection& Connection :
         Fixture.Design.GetConnections())
    {
        TestNotNull(
            TEXT("Original connection exists"),
            Fixture.Loaded.FindConnection(
                Connection.DesignConnectionID));
    }

    CheckRoundTrip(*this, Fixture);

    return true;
}

// =========================================================
// 07 - VALIDATION WARNINGS
// =========================================================

MB_STORAGE_TEST(PreserveValidationWarnings)
{
    MB_STORAGE_FIXTURE(true);

    Fixture.Registry.Clear();

    MB_STORAGE_REQUIRE(Fixture.Save());

    TestTrue(
        TEXT("Save reports SuccessWithWarnings"),
        Fixture.LastResult.Status ==
            EStatus::SuccessWithWarnings);

    TestTrue(
        TEXT("Save retains validation warnings"),
        Fixture.LastResult.HasWarnings());

    TestTrue(
        TEXT("Missing definition diagnostic retained"),
        Fixture.LastResult.ValidationReport.HasIssue(
            ECode::MissingPartDefinition));

    TestFalse(
        TEXT("Save has no validation errors"),
        Fixture.LastResult.ValidationReport.HasErrors());

    return true;
}

// =========================================================
// 08 - SAVE WITH MISSING DEFINITIONS
// =========================================================

MB_STORAGE_TEST(SaveWithMissingDefinitions)
{
    MB_STORAGE_FIXTURE(true);

    Fixture.Registry.Clear();

    MB_STORAGE_REQUIRE(Fixture.Save());

    TestTrue(
        TEXT("Unresolved design file exists"),
        Fixture.PlatformFile.FileExists(
            *Fixture.Paths.DesignFilePath));

    MB_STORAGE_REQUIRE(Fixture.Load());

    CheckRoundTrip(*this, Fixture);

    return true;
}

// =========================================================
// 09 - LOAD WITH MISSING DEFINITIONS
// =========================================================

MB_STORAGE_TEST(LoadWithMissingDefinitions)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.Save());

    Fixture.Registry.Clear();

    MB_STORAGE_REQUIRE(Fixture.Load());

    TestTrue(
        TEXT("Unresolved load succeeds with warnings"),
        Fixture.LastResult.Status ==
            EStatus::SuccessWithWarnings);

    TestTrue(
        TEXT("Missing definition warning exists"),
        Fixture.LastResult.ValidationReport.HasIssue(
            ECode::MissingPartDefinition));

    CheckRoundTrip(*this, Fixture);

    return true;
}

// =========================================================
// 10 - OVERWRITE EXISTING DESIGN
// =========================================================

MB_STORAGE_TEST(OverwriteExistingDesign)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.Save());

    TArray<uint8> Before;

    MB_STORAGE_REQUIRE(Fixture.ReadMain(Before));

    MB_STORAGE_REQUIRE(
        Fixture.AdvanceVersion(TEXT("Updated Design")));

    MB_STORAGE_REQUIRE(Fixture.Save());

    TArray<uint8> Main;
    TArray<uint8> Backup;

    MB_STORAGE_REQUIRE(Fixture.ReadMain(Main));
    MB_STORAGE_REQUIRE(Fixture.ReadBackup(Backup));

    TestTrue(
        TEXT("Backup contains previous exact bytes"),
        Backup == Before);

    TestFalse(
        TEXT("Main file contains updated contents"),
        Main == Before);

    MB_STORAGE_REQUIRE(Fixture.Load());

    CheckRoundTrip(*this, Fixture);

    return true;
}

// =========================================================
// 11 - LOAD PREVIOUS VERSION
// =========================================================

MB_STORAGE_TEST(LoadPreviousVersionFromBackup)
{
    MB_STORAGE_FIXTURE(true);

    const FMachineDesign Previous =
        Fixture.Design;

    MB_STORAGE_REQUIRE(Fixture.SaveTwoVersions());
    MB_STORAGE_REQUIRE(Fixture.LoadBackup());

    TestTrue(
        TEXT("Backup contains previous revision"),
        DesignsMatch(
            Previous,
            Fixture.Loaded));

    TestTrue(
        TEXT("Both revisions belong to same design"),
        Fixture.Loaded.GetIdentity().MachineDesignID ==
            Fixture.Design.GetIdentity().MachineDesignID);

    TestTrue(
        TEXT("Current revision references previous revision"),
        Fixture.Design.GetParentRevisionID() ==
            Fixture.Loaded.GetIdentity().RevisionID);

    return true;
}

// =========================================================
// 12 - BACKUP LOAD IS READ ONLY
// =========================================================

MB_STORAGE_TEST(LoadBackupWithoutModifyingMain)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.SaveTwoVersions());

    TArray<uint8> MainBefore;
    TArray<uint8> BackupBefore;

    MB_STORAGE_REQUIRE(Fixture.ReadMain(MainBefore));
    MB_STORAGE_REQUIRE(Fixture.ReadBackup(BackupBefore));

    MB_STORAGE_REQUIRE(Fixture.LoadBackup());

    TArray<uint8> MainAfter;
    TArray<uint8> BackupAfter;

    MB_STORAGE_REQUIRE(Fixture.ReadMain(MainAfter));
    MB_STORAGE_REQUIRE(Fixture.ReadBackup(BackupAfter));

    TestTrue(
        TEXT("Main file remains unchanged"),
        MainBefore == MainAfter);

    TestTrue(
        TEXT("Backup file remains unchanged"),
        BackupBefore == BackupAfter);

    TestEqual(
        TEXT("Backup load reports backup path"),
        Fixture.LastResult.FilePath,
        Fixture.Paths.BackupFilePath);

    return true;
}

// =========================================================
// 13 - BACKUP WITHOUT MAIN FILE
// =========================================================

MB_STORAGE_TEST(LoadBackupWithoutMainFile)
{
    MB_STORAGE_FIXTURE(true);

    const FMachineDesign Previous =
        Fixture.Design;

    MB_STORAGE_REQUIRE(Fixture.SaveTwoVersions());

    MB_STORAGE_REQUIRE(
        Fixture.PlatformFile.DeleteFile(
            *Fixture.Paths.DesignFilePath));

    MB_STORAGE_REQUIRE(Fixture.LoadBackup());

    TestTrue(
        TEXT("Backup is independently loadable"),
        DesignsMatch(
            Previous,
            Fixture.Loaded));

    TestFalse(
        TEXT("Backup loading does not recreate main file"),
        Fixture.PlatformFile.FileExists(
            *Fixture.Paths.DesignFilePath));

    return true;
}

// =========================================================
// 14 - MISSING BACKUP
// =========================================================

MB_STORAGE_TEST(RejectMissingBackup)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.Save());

    Fixture.Loaded = Fixture.Design;

    const FMachineDesign Before = Fixture.Loaded;

    const FResult Result =
        FStorage::LoadBackup(
            Fixture.BaseName,
            Fixture.Registry,
            Fixture.Loaded);

    CheckFailure(
        *this,
        Result,
        EStatus::FileNotFound);

    TestTrue(
        TEXT("Existing output remains unchanged"),
        DesignsMatch(Before, Fixture.Loaded));

    TestEqual(
        TEXT("Missing backup path is reported"),
        Result.FilePath,
        Fixture.Paths.BackupFilePath);

    return true;
}

// =========================================================
// 15 - CORRUPTED BACKUP
// =========================================================

MB_STORAGE_TEST(RejectCorruptedBackup)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.SaveTwoVersions());

    MB_STORAGE_REQUIRE(
        Fixture.CorruptFile(
            Fixture.Paths.BackupFilePath));

    Fixture.Loaded = Fixture.Design;

    const FMachineDesign Before = Fixture.Loaded;

    const FResult Result =
        FStorage::LoadBackup(
            Fixture.BaseName,
            Fixture.Registry,
            Fixture.Loaded);

    CheckFailure(
        *this,
        Result,
        EStatus::InvalidJson);

    TestTrue(
        TEXT("Output survives corrupted backup"),
        DesignsMatch(Before, Fixture.Loaded));

    MB_STORAGE_REQUIRE(Fixture.Load());

    CheckRoundTrip(*this, Fixture);

    return true;
}

// =========================================================
// 16 - NO AUTOMATIC BACKUP FALLBACK
// =========================================================

MB_STORAGE_TEST(RejectCorruptedMainWithoutFallback)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.SaveTwoVersions());

    MB_STORAGE_REQUIRE(
        Fixture.CorruptFile(
            Fixture.Paths.DesignFilePath));

    Fixture.Loaded =
        FMachineDesign::CreateNew(
            TEXT("Unrelated Design"));

    const FMachineDesign Before = Fixture.Loaded;

    const FResult Result =
        FStorage::Load(
            Fixture.BaseName,
            Fixture.Registry,
            Fixture.Loaded);

    CheckFailure(
        *this,
        Result,
        EStatus::InvalidJson);

    TestTrue(
        TEXT("No implicit backup fallback occurs"),
        DesignsMatch(Before, Fixture.Loaded));

    TestTrue(
        TEXT("Valid backup remains available"),
        Fixture.PlatformFile.FileExists(
            *Fixture.Paths.BackupFilePath));

    return true;
}

// =========================================================
// 17 - EXPLICIT BACKUP RECOVERY
// =========================================================

MB_STORAGE_TEST(RecoverFromBackupAfterMainCorruption)
{
    MB_STORAGE_FIXTURE(true);

    const FMachineDesign Previous =
        Fixture.Design;

    MB_STORAGE_REQUIRE(Fixture.SaveTwoVersions());

    MB_STORAGE_REQUIRE(
        Fixture.CorruptFile(
            Fixture.Paths.DesignFilePath));

    TArray<uint8> CorruptedBefore;

    MB_STORAGE_REQUIRE(
        Fixture.ReadMain(CorruptedBefore));

    const FResult Failed =
        FStorage::Load(
            Fixture.BaseName,
            Fixture.Registry,
            Fixture.Loaded);

    CheckFailure(
        *this,
        Failed,
        EStatus::InvalidJson);

    MB_STORAGE_REQUIRE(Fixture.LoadBackup());

    TestTrue(
        TEXT("Previous design recovered explicitly"),
        DesignsMatch(
            Previous,
            Fixture.Loaded));

    TArray<uint8> CorruptedAfter;

    MB_STORAGE_REQUIRE(
        Fixture.ReadMain(CorruptedAfter));

    TestTrue(
        TEXT("Recovery does not modify corrupted main"),
        CorruptedBefore == CorruptedAfter);

    return true;
}

// =========================================================
// 18 - INVALID SAVE NAME
// =========================================================

MB_STORAGE_TEST(RejectInvalidSaveName)
{
    MB_STORAGE_FIXTURE(true);

    const TCHAR* InvalidNames[] =
    {
        TEXT(""),
        TEXT("../Machine"),
        TEXT("C:\\Machine"),
        TEXT("CON"),
        TEXT("Machine.json"),
        TEXT("Machine*")
    };

    for (const TCHAR* Name : InvalidNames)
    {
        const FResult Result =
            FStorage::Save(
                Name,
                Fixture.Design,
                Fixture.Registry);

        CheckFailure(
            *this,
            Result,
            EStatus::InvalidFilePath);
    }

    return true;
}

// =========================================================
// 19 - INVALID DESIGN
// =========================================================

MB_STORAGE_TEST(RejectInvalidDesign)
{
    MB_STORAGE_FIXTURE(true);

    const FMachineDesign InvalidDesign;

    const FResult Result =
        FStorage::Save(
            Fixture.BaseName,
            InvalidDesign,
            Fixture.Registry);

    TestFalse(
        TEXT("Invalid design cannot be saved"),
        Result.IsSuccess());

    TestFalse(
        TEXT("Main file was not created"),
        Fixture.PlatformFile.FileExists(
            *Fixture.Paths.DesignFilePath));

    TestEqual(
        TEXT("No temporary document was created"),
        Fixture.FindTemporaryFiles().Num(),
        0);

    return true;
}

// =========================================================
// 20 - PRESERVE EXISTING SAVE
// =========================================================

MB_STORAGE_TEST(PreserveExistingSaveOnValidationFailure)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.SaveTwoVersions());

    TArray<uint8> MainBefore;
    TArray<uint8> BackupBefore;

    MB_STORAGE_REQUIRE(Fixture.ReadMain(MainBefore));
    MB_STORAGE_REQUIRE(Fixture.ReadBackup(BackupBefore));

    Fixture.Definition->MassKg = -1.0f;

    const FResult Result =
        FStorage::Save(
            Fixture.BaseName,
            Fixture.Design,
            Fixture.Registry);

    TestFalse(
        TEXT("Invalid definition prevents saving"),
        Result.IsSuccess());

    TestTrue(
        TEXT("Validation errors are reported"),
        Result.ValidationReport.HasErrors());

    TArray<uint8> MainAfter;
    TArray<uint8> BackupAfter;

    MB_STORAGE_REQUIRE(Fixture.ReadMain(MainAfter));
    MB_STORAGE_REQUIRE(Fixture.ReadBackup(BackupAfter));

    TestTrue(
        TEXT("Main save remains byte-identical"),
        MainBefore == MainAfter);

    TestTrue(
        TEXT("Backup remains byte-identical"),
        BackupBefore == BackupAfter);

    TestEqual(
        TEXT("No temporary document was created"),
        Fixture.FindTemporaryFiles().Num(),
        0);

    return true;
}

// =========================================================
// 21 - OUTPUT ATOMICITY
// =========================================================

MB_STORAGE_TEST(PreserveOutputOnLoadFailure)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.Save());
    MB_STORAGE_REQUIRE(Fixture.Load());

    const FMachineDesign Before = Fixture.Loaded;

    MB_STORAGE_REQUIRE(
        Fixture.CorruptFile(
            Fixture.Paths.DesignFilePath));

    const FResult Result =
        FStorage::Load(
            Fixture.BaseName,
            Fixture.Registry,
            Fixture.Loaded);

    CheckFailure(
        *this,
        Result,
        EStatus::InvalidJson);

    TestTrue(
        TEXT("Previously loaded design is preserved"),
        DesignsMatch(Before, Fixture.Loaded));

    MB_STORAGE_REQUIRE(
        Fixture.AdvanceVersion(TEXT("Recovered Save")));

    MB_STORAGE_REQUIRE(Fixture.Save());
    MB_STORAGE_REQUIRE(Fixture.Load());

    CheckRoundTrip(*this, Fixture);

    return true;
}

// =========================================================
// 22 - RETAIN TEMPORARY FILE ON COMMIT FAILURE
// =========================================================

MB_STORAGE_TEST(RetainTemporaryFileOnCommitFailure)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.Save());

    TArray<uint8> OriginalMain;

    MB_STORAGE_REQUIRE(
        Fixture.ReadMain(OriginalMain));

    MB_STORAGE_REQUIRE(
        Fixture.AdvanceVersion(TEXT("Pending Version")));

    MB_STORAGE_REQUIRE(
        Fixture.CreateBlockingDirectory(
            Fixture.Paths.BackupFilePath));

    const FResult Result =
        FStorage::Save(
            Fixture.BaseName,
            Fixture.Design,
            Fixture.Registry);

    CheckFailure(
        *this,
        Result,
        EStatus::InvalidFilePath);

    TArray<uint8> MainAfter;

    MB_STORAGE_REQUIRE(Fixture.ReadMain(MainAfter));

    TestTrue(
        TEXT("Previous main file is preserved"),
        OriginalMain == MainAfter);

    const TArray<FString> TemporaryFiles =
        Fixture.FindTemporaryFiles();

    if (!TestEqual(
            TEXT("One prepared temporary file is retained"),
            TemporaryFiles.Num(),
            1))
    {
        return false;
    }

    const FString TemporaryPath =
        FPaths::Combine(
            Fixture.Paths.RootDirectory,
            TemporaryFiles[0]);

    TestTrue(
        TEXT("Failure message identifies recovery file"),
        Result.Message.ToString().Contains(
            TemporaryPath));

    FString ExpectedJson;

    const FResult SerializeResult =
        FMachineDesignSerializer::Serialize(
            Fixture.Design,
            Fixture.Registry,
            ExpectedJson);

    MB_STORAGE_REQUIRE(SerializeResult.IsSuccess());

    TArray<uint8> ExpectedBytes;

    const FResult EncodeResult =
        FMachineDesignUtf8Codec::Encode(
            ExpectedJson,
            ExpectedBytes);

    MB_STORAGE_REQUIRE(EncodeResult.IsSuccess());

    TArray<uint8> ActualBytes;

    MB_STORAGE_REQUIRE(
        Fixture.ReadBytes(
            TemporaryPath,
            ActualBytes));

    TestTrue(
        TEXT("Retained temporary document is complete"),
        ActualBytes == ExpectedBytes);

    return true;
}

// =========================================================
// 23 - RESULT METADATA
// =========================================================

MB_STORAGE_TEST(ReportFinalFilePathAndCounts)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.Save());

    const FResult SaveResult =
        Fixture.LastResult;

    TestEqual(
        TEXT("Save reports final main path"),
        SaveResult.FilePath,
        Fixture.Paths.DesignFilePath);

    TestEqual(
        TEXT("Save reports three nodes"),
        SaveResult.NodeCount,
        3);

    TestEqual(
        TEXT("Save reports two connections"),
        SaveResult.ConnectionCount,
        2);

    TestEqual(
        TEXT("Save reports physical file size"),
        SaveResult.JsonSizeBytes,
        Fixture.PlatformFile.FileSize(
            *Fixture.Paths.DesignFilePath));

    MB_STORAGE_REQUIRE(Fixture.Load());

    TestEqual(
        TEXT("Load reports same payload size"),
        Fixture.LastResult.JsonSizeBytes,
        SaveResult.JsonSizeBytes);

    TestEqual(
        TEXT("Load reports same node count"),
        Fixture.LastResult.NodeCount,
        SaveResult.NodeCount);

    TestEqual(
        TEXT("Load reports same connection count"),
        Fixture.LastResult.ConnectionCount,
        SaveResult.ConnectionCount);

    return true;
}

// =========================================================
// 24 - SAVE LOAD SAVE ROUND-TRIP
// =========================================================

MB_STORAGE_TEST(SaveLoadSaveRoundTrip)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.Save());

    TArray<uint8> FirstBytes;

    MB_STORAGE_REQUIRE(
        Fixture.ReadMain(FirstBytes));

    MB_STORAGE_REQUIRE(Fixture.Load());

    CheckRoundTrip(*this, Fixture);

    const FResult SecondSave =
        FStorage::Save(
            Fixture.BaseName,
            Fixture.Loaded,
            Fixture.Registry);

    MB_STORAGE_REQUIRE(SecondSave.IsSuccess());

    TArray<uint8> SecondBytes;
    TArray<uint8> BackupBytes;

    MB_STORAGE_REQUIRE(
        Fixture.ReadMain(SecondBytes));

    MB_STORAGE_REQUIRE(
        Fixture.ReadBackup(BackupBytes));

    TestTrue(
        TEXT("Backup contains exact first save"),
        BackupBytes == FirstBytes);

    TestEqual(
        TEXT("No temporary files remain"),
        Fixture.FindTemporaryFiles().Num(),
        0);

    MB_STORAGE_REQUIRE(Fixture.Load());

    CheckRoundTrip(*this, Fixture);

    TestTrue(
        TEXT("Second saved document is not empty"),
        !SecondBytes.IsEmpty());

    return true;
}

// =========================================================
// STRUCTURED RECOVERY RESULT HELPERS
// =========================================================

namespace MachineDesignFileStorageTests
{
    static void CheckBackupState(
        FAutomationTestBase& Test,
        const FResult& Result,
        bool bExpectedUpdated,
        bool bExpectedPreserved)
    {
        Test.TestEqual(
            TEXT("Backup updated state"),
            Result.bBackupUpdated,
            bExpectedUpdated
        );

        Test.TestEqual(
            TEXT("Backup preserved state"),
            Result.bBackupPreserved,
            bExpectedPreserved
        );

        Test.TestFalse(
            TEXT("Backup cannot be both updated and preserved"),
            Result.bBackupUpdated &&
            Result.bBackupPreserved
        );
    }

    static void CheckNoRecoveryPath(
        FAutomationTestBase& Test,
        const FResult& Result)
    {
        Test.TestTrue(
            TEXT("Recovery path is empty"),
            Result.RecoveryFilePath.IsEmpty()
        );
    }

    static bool CheckRecoveryDocument(
        FAutomationTestBase& Test,
        FFixture& Fixture,
        const FResult& Result)
    {
        if (!Test.TestFalse(
                TEXT("Recovery path is provided"),
                Result.RecoveryFilePath.IsEmpty()))
        {
            return false;
        }

        const TArray<FString> TemporaryFiles =
            Fixture.FindTemporaryFiles();

        if (!Test.TestEqual(
                TEXT("Exactly one temporary document is retained"),
                TemporaryFiles.Num(),
                1))
        {
            return false;
        }

        const FString ExpectedPath =
            FPaths::Combine(
                Fixture.Paths.RootDirectory,
                TemporaryFiles[0]
            );

        if (!Test.TestEqual(
                TEXT("Recovery path identifies retained document"),
                Result.RecoveryFilePath,
                ExpectedPath))
        {
            return false;
        }

        if (!Test.TestTrue(
                TEXT("Recovery document exists"),
                Fixture.PlatformFile.FileExists(
                    *Result.RecoveryFilePath
                )))
        {
            return false;
        }

        TArray<uint8> ActualBytes;

        if (!Fixture.ReadBytes(
                Result.RecoveryFilePath,
                ActualBytes))
        {
            Test.AddError(Fixture.Error);

            return false;
        }

        FString ExpectedJson;

        const FResult SerializeResult =
            FMachineDesignSerializer::Serialize(
                Fixture.Design,
                Fixture.Registry,
                ExpectedJson
            );

        if (!Test.TestTrue(
                TEXT("Expected recovery document serializes"),
                SerializeResult.IsSuccess()))
        {
            Test.AddError(
                SerializeResult.Message.ToString()
            );

            return false;
        }

        TArray<uint8> ExpectedBytes;

        const FResult EncodeResult =
            FMachineDesignUtf8Codec::Encode(
                ExpectedJson,
                ExpectedBytes
            );

        if (!Test.TestTrue(
                TEXT("Expected recovery document encodes"),
                EncodeResult.IsSuccess()))
        {
            Test.AddError(
                EncodeResult.Message.ToString()
            );

            return false;
        }

        return Test.TestTrue(
            TEXT("Recovery document contains complete prepared design"),
            ActualBytes == ExpectedBytes
        );
    }
}

// =========================================================
// STRUCTURED RECOVERY RESULT 01
// FIRST SAVE BACKUP STATE
// =========================================================

MB_STORAGE_TEST(ReportFirstSaveBackupState)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.Save());

    const FResult Result =
        Fixture.LastResult;

    TestTrue(
        TEXT("First save succeeds"),
        Result.Status == EStatus::Success
    );

    CheckBackupState(
        *this,
        Result,
        false,
        false
    );

    CheckNoRecoveryPath(
        *this,
        Result
    );

    TestFalse(
        TEXT("First save has no backup"),
        Fixture.PlatformFile.FileExists(
            *Fixture.Paths.BackupFilePath
        )
    );

    TestEqual(
        TEXT("First save reports main document path"),
        Result.FilePath,
        Fixture.Paths.DesignFilePath
    );

    TestEqual(
        TEXT("No temporary files remain"),
        Fixture.FindTemporaryFiles().Num(),
        0
    );

    return true;
}

// =========================================================
// STRUCTURED RECOVERY RESULT 02
// BACKUP UPDATED ON OVERWRITE
// =========================================================

MB_STORAGE_TEST(ReportBackupUpdatedOnOverwrite)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.Save());

    TArray<uint8> OriginalMain;

    MB_STORAGE_REQUIRE(
        Fixture.ReadMain(OriginalMain)
    );

    MB_STORAGE_REQUIRE(
        Fixture.AdvanceVersion(
            TEXT("Updated Version")
        )
    );

    MB_STORAGE_REQUIRE(Fixture.Save());

    const FResult Result =
        Fixture.LastResult;

    CheckBackupState(
        *this,
        Result,
        true,
        false
    );

    CheckNoRecoveryPath(
        *this,
        Result
    );

    TestTrue(
        TEXT("Overwrite succeeds without warnings"),
        Result.Status == EStatus::Success
    );

    TestEqual(
        TEXT("Node count remains available"),
        Result.NodeCount,
        3
    );

    TestEqual(
        TEXT("Connection count remains available"),
        Result.ConnectionCount,
        2
    );

    TArray<uint8> ActualBackup;

    MB_STORAGE_REQUIRE(
        Fixture.ReadBackup(ActualBackup)
    );

    TestTrue(
        TEXT("Reported backup contains previous main"),
        ActualBackup == OriginalMain
    );

    MB_STORAGE_REQUIRE(Fixture.Load());

    CheckRoundTrip(*this, Fixture);

    // Loading must not report previous save operations.

    CheckBackupState(
        *this,
        Fixture.LastResult,
        false,
        false
    );

    CheckNoRecoveryPath(
        *this,
        Fixture.LastResult
    );

    return true;
}

// =========================================================
// STRUCTURED RECOVERY RESULT 03
// BACKUP PRESERVED ON CORRUPTED MAIN
// =========================================================

MB_STORAGE_TEST(ReportBackupPreservedOnCorruptedMain)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(
        Fixture.SaveTwoVersions()
    );

    TArray<uint8> OriginalBackup;

    MB_STORAGE_REQUIRE(
        Fixture.ReadBackup(OriginalBackup)
    );

    MB_STORAGE_REQUIRE(
        Fixture.CorruptFile(
            Fixture.Paths.DesignFilePath
        )
    );

    MB_STORAGE_REQUIRE(
        Fixture.AdvanceVersion(
            TEXT("Recovered Version")
        )
    );

    MB_STORAGE_REQUIRE(Fixture.Save());

    const FResult Result =
        Fixture.LastResult;

    TestTrue(
        TEXT("Replacement reports SuccessWithWarnings"),
        Result.Status ==
            EStatus::SuccessWithWarnings
    );

    TestTrue(
        TEXT("Public result reports warnings"),
        Result.HasWarnings()
    );

    CheckBackupState(
        *this,
        Result,
        false,
        true
    );

    CheckNoRecoveryPath(
        *this,
        Result
    );

    TestEqual(
        TEXT("Successful save retains node count"),
        Result.NodeCount,
        3
    );

    TestEqual(
        TEXT("Successful save retains connection count"),
        Result.ConnectionCount,
        2
    );

    TArray<uint8> BackupAfter;

    MB_STORAGE_REQUIRE(
        Fixture.ReadBackup(BackupAfter)
    );

    TestTrue(
        TEXT("Existing backup remains byte-identical"),
        BackupAfter == OriginalBackup
    );

    MB_STORAGE_REQUIRE(Fixture.Load());

    CheckRoundTrip(*this, Fixture);

    return true;
}

// =========================================================
// STRUCTURED RECOVERY RESULT 04
// CORRUPTED MAIN WITHOUT BACKUP
// =========================================================

MB_STORAGE_TEST(ReportCorruptedMainWithoutBackup)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.Save());

    MB_STORAGE_REQUIRE(
        Fixture.CorruptFile(
            Fixture.Paths.DesignFilePath
        )
    );

    MB_STORAGE_REQUIRE(
        Fixture.AdvanceVersion(
            TEXT("Replacement Version")
        )
    );

    MB_STORAGE_REQUIRE(Fixture.Save());

    const FResult Result =
        Fixture.LastResult;

    TestTrue(
        TEXT("Replacement reports a warning"),
        Result.Status ==
            EStatus::SuccessWithWarnings
    );

    CheckBackupState(
        *this,
        Result,
        false,
        false
    );

    CheckNoRecoveryPath(
        *this,
        Result
    );

    TestFalse(
        TEXT("Corrupted main was not copied to backup"),
        Fixture.PlatformFile.FileExists(
            *Fixture.Paths.BackupFilePath
        )
    );

    TestEqual(
        TEXT("No temporary files remain"),
        Fixture.FindTemporaryFiles().Num(),
        0
    );

    MB_STORAGE_REQUIRE(Fixture.Load());

    CheckRoundTrip(*this, Fixture);

    return true;
}

// =========================================================
// STRUCTURED RECOVERY RESULT 05
// RECOVERY PATH ON PROTECTED MAIN
// =========================================================

MB_STORAGE_TEST(ReportRecoveryPathOnProtectedMain)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(
        Fixture.SaveTwoVersions()
    );

    TArray<uint8> OriginalBackup;

    MB_STORAGE_REQUIRE(
        Fixture.ReadBackup(OriginalBackup)
    );

    FString FutureJson;

    MB_STORAGE_REQUIRE(
        FFileHelper::LoadFileToString(
            FutureJson,
            *Fixture.Paths.DesignFilePath
        )
    );

    const int32 Replacements =
        FutureJson.ReplaceInline(
            TEXT("\"schemaVersion\": 1"),
            TEXT("\"schemaVersion\": 999"),
            ESearchCase::CaseSensitive
        );

    MB_STORAGE_REQUIRE(Replacements == 2);

    MB_STORAGE_REQUIRE(
        FFileHelper::SaveStringToFile(
            FutureJson,
            *Fixture.Paths.DesignFilePath,
            FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM
        )
    );

    TArray<uint8> ProtectedMain;

    MB_STORAGE_REQUIRE(
        Fixture.ReadMain(ProtectedMain)
    );

    MB_STORAGE_REQUIRE(
        Fixture.AdvanceVersion(
            TEXT("Pending Replacement")
        )
    );

    const FResult Result =
        FStorage::Save(
            Fixture.BaseName,
            Fixture.Design,
            Fixture.Registry
        );

    CheckFailure(
        *this,
        Result,
        EStatus::UnsupportedSchemaVersion
    );

    CheckBackupState(
        *this,
        Result,
        false,
        false
    );

    TestEqual(
        TEXT("Failure identifies protected main"),
        Result.FilePath,
        Fixture.Paths.DesignFilePath
    );

    if (!CheckRecoveryDocument(
            *this,
            Fixture,
            Result))
    {
        return false;
    }

    TArray<uint8> MainAfter;
    TArray<uint8> BackupAfter;

    MB_STORAGE_REQUIRE(
        Fixture.ReadMain(MainAfter)
    );

    MB_STORAGE_REQUIRE(
        Fixture.ReadBackup(BackupAfter)
    );

    TestTrue(
        TEXT("Protected main remains unchanged"),
        MainAfter == ProtectedMain
    );

    TestTrue(
        TEXT("Existing backup remains unchanged"),
        BackupAfter == OriginalBackup
    );

    return true;
}

// =========================================================
// STRUCTURED RECOVERY RESULT 06
// RECOVERY PATH ON BACKUP COLLISION
// =========================================================

MB_STORAGE_TEST(ReportRecoveryPathOnBackupCollision)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(Fixture.Save());

    TArray<uint8> OriginalMain;

    MB_STORAGE_REQUIRE(
        Fixture.ReadMain(OriginalMain)
    );

    MB_STORAGE_REQUIRE(
        Fixture.AdvanceVersion(
            TEXT("Pending Version")
        )
    );

    MB_STORAGE_REQUIRE(
        Fixture.CreateBlockingDirectory(
            Fixture.Paths.BackupFilePath
        )
    );

    const FResult Result =
        FStorage::Save(
            Fixture.BaseName,
            Fixture.Design,
            Fixture.Registry
        );

    CheckFailure(
        *this,
        Result,
        EStatus::InvalidFilePath
    );

    CheckBackupState(
        *this,
        Result,
        false,
        false
    );

    if (!CheckRecoveryDocument(
            *this,
            Fixture,
            Result))
    {
        return false;
    }

    TestTrue(
        TEXT("Blocking directory remains untouched"),
        Fixture.PlatformFile.DirectoryExists(
            *Fixture.Paths.BackupFilePath
        )
    );

    TArray<uint8> MainAfter;

    MB_STORAGE_REQUIRE(
        Fixture.ReadMain(MainAfter)
    );

    TestTrue(
        TEXT("Original main remains byte-identical"),
        MainAfter == OriginalMain
    );

    return true;
}

// =========================================================
// STRUCTURED RECOVERY RESULT 07
// NO RECOVERY PATH ON VALIDATION FAILURE
// =========================================================

MB_STORAGE_TEST(ReportNoRecoveryOnValidationFailure)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(
        Fixture.SaveTwoVersions()
    );

    TArray<uint8> MainBefore;
    TArray<uint8> BackupBefore;

    MB_STORAGE_REQUIRE(
        Fixture.ReadMain(MainBefore)
    );

    MB_STORAGE_REQUIRE(
        Fixture.ReadBackup(BackupBefore)
    );

    Fixture.Definition->MassKg =
        -1.0f;

    const FResult Result =
        FStorage::Save(
            Fixture.BaseName,
            Fixture.Design,
            Fixture.Registry
        );

    TestFalse(
        TEXT("Invalid design cannot be saved"),
        Result.IsSuccess()
    );

    TestTrue(
        TEXT("Validation failure is reported"),
        Result.Status ==
            EStatus::ValidationFailed
    );

    TestTrue(
        TEXT("Validation report contains errors"),
        Result.ValidationReport.HasErrors()
    );

    CheckBackupState(
        *this,
        Result,
        false,
        false
    );

    CheckNoRecoveryPath(
        *this,
        Result
    );

    TestEqual(
        TEXT("Validation failure does not create a temporary file"),
        Fixture.FindTemporaryFiles().Num(),
        0
    );

    TArray<uint8> MainAfter;
    TArray<uint8> BackupAfter;

    MB_STORAGE_REQUIRE(
        Fixture.ReadMain(MainAfter)
    );

    MB_STORAGE_REQUIRE(
        Fixture.ReadBackup(BackupAfter)
    );

    TestTrue(
        TEXT("Main remains unchanged"),
        MainAfter == MainBefore
    );

    TestTrue(
        TEXT("Backup remains unchanged"),
        BackupAfter == BackupBefore
    );

    return true;
}

// =========================================================
// STRUCTURED RECOVERY RESULT 08
// BACKUP UPDATED BEFORE REPLACEMENT FAILURE
// =========================================================

MB_STORAGE_TEST(ReportBackupUpdatedOnReplacementFailure)
{
    MB_STORAGE_FIXTURE(true);

    MB_STORAGE_REQUIRE(
        Fixture.SaveTwoVersions()
    );

    TArray<uint8> OriginalMain;
    TArray<uint8> OriginalBackup;

    MB_STORAGE_REQUIRE(
        Fixture.ReadMain(OriginalMain)
    );

    MB_STORAGE_REQUIRE(
        Fixture.ReadBackup(OriginalBackup)
    );

    MB_STORAGE_REQUIRE(
        Fixture.AdvanceVersion(
            TEXT("Version C")
        )
    );

    FString NativePath =
        Fixture.Paths.DesignFilePath;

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

    // Allow reading the main document, but prevent
    // its deletion or replacement.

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
        const DWORD ErrorCode =
            ::GetLastError();

        AddError(
            FString::Printf(
                TEXT("Unable to acquire native file lock. Windows error: %lu."),
                static_cast<unsigned long>(
                    ErrorCode
                )
            )
        );

        return false;
    }

    const FResult Result =
        FStorage::Save(
            Fixture.BaseName,
            Fixture.Design,
            Fixture.Registry
        );

    Lock.Release();

    CheckFailure(
        *this,
        Result,
        EStatus::FileReplaceFailed
    );

    CheckBackupState(
        *this,
        Result,
        true,
        false
    );

    TestEqual(
        TEXT("Replacement failure identifies main path"),
        Result.FilePath,
        Fixture.Paths.DesignFilePath
    );

    if (!CheckRecoveryDocument(
            *this,
            Fixture,
            Result))
    {
        return false;
    }

    TArray<uint8> MainAfter;
    TArray<uint8> BackupAfter;

    MB_STORAGE_REQUIRE(
        Fixture.ReadMain(MainAfter)
    );

    MB_STORAGE_REQUIRE(
        Fixture.ReadBackup(BackupAfter)
    );

    TestTrue(
        TEXT("Failed replacement preserves previous main"),
        MainAfter == OriginalMain
    );

    TestTrue(
        TEXT("Published backup contains previous main"),
        BackupAfter == OriginalMain
    );

    TestTrue(
        TEXT("Backup was updated before main replacement failed"),
        BackupAfter != OriginalBackup
    );

    return true;
}

#undef MB_STORAGE_REQUIRE
#undef MB_STORAGE_FIXTURE
#undef MB_STORAGE_TEST

#endif
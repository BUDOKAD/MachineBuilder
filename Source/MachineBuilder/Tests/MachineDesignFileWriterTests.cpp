#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"

#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformFile.h"

#include "Persistence/MachineDesignFileWriter.h"
#include "Persistence/MachineDesignFilePaths.h"
#include "Persistence/MachineDesignSerializer.h"
#include "Persistence/MachineDesignDeserializer.h"
#include "Persistence/MachineDesignRestoration.h"
#include "Persistence/MachineDesignUtf8Codec.h"

#include "Design/MachineDesign.h"
#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"

#include "UObject/UObjectGlobals.h"
#include "UObject/StrongObjectPtr.h"

namespace MachineDesignFileWriterTests
{
    using FWriter = FMachineDesignFileWriter;
    using FResult = FMachineDesignPersistenceResult;
    using FPathSet = FMachineDesignFilePathSet;
    using EStatus = EMachineDesignPersistenceStatus;
    using ECode = EMachineDesignValidationCode;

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

        FPathSet InitialPaths;
        FPathSet PreparedPaths;

        TArray<FString> OwnedFiles;

        TStrongObjectPtr<UMachinePartDefinition> Definition;

        FMachinePartRegistry Registry;

        FMachineDesignRestorationData Data;

        FMachineDesign Original;
        FMachineDesign Restored;

        FResult PrepareResult;

        bool bReady = false;

        explicit FFixture(bool bPopulated = true)
            : PlatformFile(
                FPlatformFileManager::Get().GetPlatformFile()
            )
        {
            BaseName =
                TEXT("MBTest_Writer_") +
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

            Data.SchemaVersion =
                FMachineDesign::CurrentSchemaVersion;

            Data.Identity.MachineDesignID =
                FGuid::NewGuid();

            Data.Identity.RevisionID =
                FGuid::NewGuid();

            Data.ParentRevisionID =
                FGuid::NewGuid();

            Data.DisplayName =
                TEXT("File Writer Test Machine");

            Data.Description =
                TEXT("Original writer test design.");

            if (bPopulated && !CreateTopology())
            {
                return;
            }

            bReady = RebuildDesign();
        }

        ~FFixture()
        {
            // Delete only files created by this fixture.
            // Never delete the shared storage directory.

            for (const FString& Path : OwnedFiles)
            {
                if (PlatformFile.FileExists(*Path))
                {
                    if (!PlatformFile.DeleteFile(*Path))
                    {
                        UE_LOG(
                            LogTemp,
                            Error,
                            TEXT("Writer test cleanup failed: %s"),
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

        bool EnsureStorageDirectory()
        {
            if (PlatformFile.DirectoryExists(
                *InitialPaths.RootDirectory))
            {
                return true;
            }

            if (!PlatformFile.CreateDirectoryTree(
                *InitialPaths.RootDirectory))
            {
                Error =
                    TEXT("Unable to create test storage directory.");

                return false;
            }

            return true;
        }

        bool CreateTopology()
        {
            Definition.Reset(
                NewObject<UMachinePartDefinition>(
                    GetTransientPackage(),
                    NAME_None,
                    RF_Transient
                )
            );

            if (!Definition.Get())
            {
                Error =
                    TEXT("Unable to create test definition.");

                return false;
            }

            Definition->PartID =
                FName(TEXT("FileWriterTestPart"));

            Definition->MassKg = 10.0f;

            FMachineAttachmentPoint SocketA;

            SocketA.SocketName =
                FName(TEXT("MountA"));

            SocketA.ConnectionType =
                EConnectionType::Structural;

            FMachineAttachmentPoint SocketB =
                SocketA;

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

            // Create three connected design nodes.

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
                            Index * 5.0
                        ),
                        FVector(
                            Index * 100.125,
                            Index * -20.5,
                            Index * 30.25
                        ),
                        FVector(
                            1.0,
                            1.0,
                            1.0
                        )
                    );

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
            const FResult Result =
                FMachineDesignRestoration::Restore(
                    Data,
                    Registry,
                    Original
                );

            if (!Result.IsSuccess())
            {
                Error = Result.Message.ToString();
                return false;
            }

            return true;
        }

        bool Prepare()
        {
            PrepareResult =
                FWriter::PrepareTemporaryFile(
                    BaseName,
                    Original,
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

        bool ReadPreparedBytes(
            TArray<uint8>& OutBytes)
        {
            return ReadBytes(
                PreparedPaths.TemporaryFilePath,
                OutBytes
            );
        }

        bool ReadPreparedDesign()
        {
            TArray<uint8> Bytes;

            if (!ReadPreparedBytes(Bytes))
            {
                return false;
            }

            FString Json;

            const FResult DecodeResult =
                FMachineDesignUtf8Codec::Decode(
                    Bytes,
                    Json
                );

            if (!DecodeResult.IsSuccess())
            {
                Error =
                    DecodeResult.Message.ToString();

                return false;
            }

            const FResult Result =
                FMachineDesignDeserializer::Deserialize(
                    Json,
                    Registry,
                    Restored
                );

            if (!Result.IsSuccess())
            {
                Error = Result.Message.ToString();
                return false;
            }

            return true;
        }

        bool GetExpectedBytes(
            TArray<uint8>& OutBytes)
        {
            FString Json;

            const FResult SerializeResult =
                FMachineDesignSerializer::Serialize(
                    Original,
                    Registry,
                    Json
                );

            if (!SerializeResult.IsSuccess())
            {
                Error =
                    SerializeResult.Message.ToString();

                return false;
            }

            const FResult EncodeResult =
                FMachineDesignUtf8Codec::Encode(
                    Json,
                    OutBytes
                );

            if (!EncodeResult.IsSuccess())
            {
                Error =
                    EncodeResult.Message.ToString();

                return false;
            }

            return true;
        }

        bool CreateExistingFile(
            const FString& Path,
            const TArray<uint8>& Bytes)
        {
            if (EntryExists(Path))
            {
                Error =
                    TEXT("Existing test file collision.");

                return false;
            }

            if (!EnsureStorageDirectory())
            {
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
                Error =
                    TEXT("Unable to create existing test file.");

                return false;
            }

            OwnedFiles.AddUnique(Path);

            if (Bytes.Num() > 0 &&
                !Handle->Write(
                    Bytes.GetData(),
                    Bytes.Num()))
            {
                Error =
                    TEXT("Unable to write existing test file.");

                return false;
            }

            if (!Handle->Flush(true))
            {
                Error =
                    TEXT("Unable to flush existing test file.");

                return false;
            }

            Handle.Reset();

            return true;
        }
    };

    // =================================================
    // FAILURE VERIFICATION
    // =================================================

    static void CheckFailure(
        FAutomationTestBase& Test,
        const FResult& Result,
        const FPathSet& Before,
        const FPathSet& After)
    {
        Test.TestFalse(
            TEXT("Preparation fails"),
            Result.IsSuccess()
        );

        Test.TestFalse(
            TEXT("Failure provides a diagnostic"),
            Result.Message.IsEmpty()
        );

        Test.TestTrue(
            TEXT("Output paths remain unchanged"),
            PathSetsMatch(Before, After)
        );

        Test.TestEqual(
            TEXT("Failure publishes no node count"),
            Result.NodeCount,
            0
        );

        Test.TestEqual(
            TEXT("Failure publishes no connection count"),
            Result.ConnectionCount,
            0
        );
    }

    static void CheckSuccess(
        FAutomationTestBase& Test,
        FFixture& Fixture)
    {
        Test.TestTrue(
            TEXT("Temporary preparation succeeds"),
            Fixture.PrepareResult.IsSuccess()
        );

        Test.TestTrue(
            TEXT("Prepared temporary file exists"),
            Fixture.PlatformFile.FileExists(
                *Fixture.PreparedPaths.TemporaryFilePath
            )
        );

        Test.TestEqual(
            TEXT("Result reports temporary path"),
            Fixture.PrepareResult.FilePath,
            Fixture.PreparedPaths.TemporaryFilePath
        );

        Test.TestEqual(
            TEXT("Physical file size matches payload"),
            Fixture.PlatformFile.FileSize(
                *Fixture.PreparedPaths.TemporaryFilePath
            ),
            Fixture.PrepareResult.JsonSizeBytes
        );
    }
}

#define MB_FILE_WRITER_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineFileWriter##TestName##Test, \
        "MachineBuilder.Persistence.FileWriter." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineFileWriter##TestName##Test::RunTest( \
        const FString& Parameters \
    )

#define MB_WRITER_FIXTURE(Populated) \
    using namespace MachineDesignFileWriterTests; \
    FFixture Fixture(Populated); \
    if (!Fixture.bReady) \
    { \
        AddError(Fixture.Error); \
        return false; \
    }

#define MB_WRITER_REQUIRE(Expression) \
    if (!TestTrue(TEXT(#Expression), (Expression))) \
    { \
        if (!Fixture.Error.IsEmpty()) \
        { \
            AddError(Fixture.Error); \
        } \
        return false; \
    }

// =========================================================
// 01 - EMPTY DESIGN
// =========================================================

MB_FILE_WRITER_TEST(PrepareEmptyDesign)
{
    MB_WRITER_FIXTURE(false);

    MB_WRITER_REQUIRE(Fixture.Prepare());

    CheckSuccess(*this, Fixture);

    TestTrue(
        TEXT("Empty design uses Success status"),
        Fixture.PrepareResult.Status ==
            EStatus::Success
    );

    MB_WRITER_REQUIRE(
        Fixture.ReadPreparedDesign()
    );

    TestTrue(
        TEXT("Restored design is empty"),
        Fixture.Restored.IsEmpty()
    );

    TestTrue(
        TEXT("Original empty design is preserved"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Restored
        )
    );

    TestFalse(
        TEXT("Main design file is not created"),
        Fixture.EntryExists(
            Fixture.PreparedPaths.DesignFilePath
        )
    );

    TestFalse(
        TEXT("Backup file is not created"),
        Fixture.EntryExists(
            Fixture.PreparedPaths.BackupFilePath
        )
    );

    return true;
}

// =========================================================
// 02 - POPULATED DESIGN
// =========================================================

MB_FILE_WRITER_TEST(PreparePopulatedDesign)
{
    MB_WRITER_FIXTURE(true);

    MB_WRITER_REQUIRE(Fixture.Prepare());

    CheckSuccess(*this, Fixture);

    MB_WRITER_REQUIRE(
        Fixture.ReadPreparedDesign()
    );

    TestTrue(
        TEXT("Complete design is preserved"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Restored
        )
    );

    TestEqual(
        TEXT("Three nodes restored"),
        Fixture.Restored.GetNodeCount(),
        3
    );

    TestEqual(
        TEXT("Two connections restored"),
        Fixture.Restored.GetConnectionCount(),
        2
    );

    return true;
}

// =========================================================
// 03 - UNICODE DESIGN
// =========================================================

MB_FILE_WRITER_TEST(PrepareUnicodeDesign)
{
    MB_WRITER_FIXTURE(true);

    Fixture.Data.DisplayName =
        TEXT("Za\u017C\u00F3\u0142\u0107 Machine");

    Fixture.Data.Description =
        TEXT("Polish: \u0141\u00F3d\u017A\n")
        TEXT("Japanese: \u65E5\u672C\u8A9E\n")
        TEXT("Emoji: \U0001F680\n")
        TEXT("Quotes: \"Test\"\n")
        TEXT("C:\\Machines\\Test");

    MB_WRITER_REQUIRE(
        Fixture.RebuildDesign()
    );

    MB_WRITER_REQUIRE(Fixture.Prepare());

    MB_WRITER_REQUIRE(
        Fixture.ReadPreparedDesign()
    );

    TestTrue(
        TEXT("Unicode metadata survives disk round-trip"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Restored
        )
    );

    return true;
}

// =========================================================
// 04 - EXACT SERIALIZED BYTES
// =========================================================

MB_FILE_WRITER_TEST(VerifyExactSerializedBytes)
{
    MB_WRITER_FIXTURE(true);

    TArray<uint8> Expected;

    MB_WRITER_REQUIRE(
        Fixture.GetExpectedBytes(Expected)
    );

    MB_WRITER_REQUIRE(Fixture.Prepare());

    TArray<uint8> Actual;

    MB_WRITER_REQUIRE(
        Fixture.ReadPreparedBytes(Actual)
    );

    TestEqual(
        TEXT("Exact expected byte count"),
        Actual.Num(),
        Expected.Num()
    );

    TestTrue(
        TEXT("Physical file matches serializer output"),
        Actual == Expected
    );

    return true;
}

// =========================================================
// 05 - UTF-8 WITHOUT BOM
// =========================================================

MB_FILE_WRITER_TEST(WriteWithoutBom)
{
    MB_WRITER_FIXTURE(true);

    MB_WRITER_REQUIRE(Fixture.Prepare());

    TArray<uint8> Bytes;

    MB_WRITER_REQUIRE(
        Fixture.ReadPreparedBytes(Bytes)
    );

    if (!TestTrue(
        TEXT("Document contains sufficient bytes"),
        Bytes.Num() >= 3))
    {
        return false;
    }

    const bool bHasBom =
        Bytes[0] == 0xEF &&
        Bytes[1] == 0xBB &&
        Bytes[2] == 0xBF;

    TestFalse(
        TEXT("Writer does not produce UTF-8 BOM"),
        bHasBom
    );

    TestTrue(
        TEXT("Document starts with JSON object"),
        Bytes[0] == 0x7B
    );

    TestTrue(
        TEXT("Document has no terminating NUL"),
        Bytes.Last() != 0x00
    );

    return true;
}

// =========================================================
// 06 - DESIGN IDENTITY
// =========================================================

MB_FILE_WRITER_TEST(PreserveDesignIdentity)
{
    MB_WRITER_FIXTURE(true);

    const FMachineDesignIdentity Before =
        Fixture.Original.GetIdentity();

    MB_WRITER_REQUIRE(Fixture.Prepare());

    MB_WRITER_REQUIRE(
        Fixture.ReadPreparedDesign()
    );

    TestTrue(
        TEXT("Original design identity is unchanged"),
        Fixture.Original.GetIdentity() == Before
    );

    TestTrue(
        TEXT("Restored design identity is preserved"),
        Fixture.Restored.GetIdentity() == Before
    );

    TestTrue(
        TEXT("Parent revision is preserved"),
        Fixture.Restored.GetParentRevisionID() ==
            Fixture.Original.GetParentRevisionID()
    );

    return true;
}

// =========================================================
// 07 - COMPLETE TOPOLOGY
// =========================================================

MB_FILE_WRITER_TEST(PreserveCompleteTopology)
{
    MB_WRITER_FIXTURE(true);

    MB_WRITER_REQUIRE(Fixture.Prepare());

    MB_WRITER_REQUIRE(
        Fixture.ReadPreparedDesign()
    );

    for (const FMachineDesignNode& Node :
         Fixture.Original.GetNodes())
    {
        const FMachineDesignNode* Actual =
            Fixture.Restored.FindNode(
                Node.DesignNodeID
            );

        if (!TestNotNull(
            TEXT("Original node GUID exists"),
            Actual))
        {
            return false;
        }

        TestTrue(
            TEXT("Definition identity is preserved"),
            Actual->DefinitionIdentity ==
                Node.DefinitionIdentity
        );

        TestTrue(
            TEXT("Transform is preserved"),
            Actual->RelativeTransform.Equals(
                Node.RelativeTransform,
                1.0e-6
            )
        );
    }

    for (const FMachineDesignConnection& Connection :
         Fixture.Original.GetConnections())
    {
        TestNotNull(
            TEXT("Original connection GUID exists"),
            Fixture.Restored.FindConnection(
                Connection.DesignConnectionID
            )
        );
    }

    TestTrue(
        TEXT("Complete topology matches"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Restored
        )
    );

    return true;
}

// =========================================================
// 08 - MISSING DEFINITIONS
// =========================================================

MB_FILE_WRITER_TEST(PrepareWithMissingDefinitions)
{
    MB_WRITER_FIXTURE(true);

    Fixture.Registry.Clear();

    MB_WRITER_REQUIRE(Fixture.Prepare());

    TestTrue(
        TEXT("Unresolved design can be written"),
        Fixture.PrepareResult.Status ==
            EStatus::SuccessWithWarnings
    );

    MB_WRITER_REQUIRE(
        Fixture.ReadPreparedDesign()
    );

    TestTrue(
        TEXT("Missing definitions do not cause data loss"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Restored
        )
    );

    return true;
}

// =========================================================
// 09 - PRESERVE WARNINGS
// =========================================================

MB_FILE_WRITER_TEST(PreserveValidationWarnings)
{
    MB_WRITER_FIXTURE(true);

    Fixture.Registry.Clear();

    MB_WRITER_REQUIRE(Fixture.Prepare());

    TestTrue(
        TEXT("Result contains warnings"),
        Fixture.PrepareResult.HasWarnings()
    );

    TestTrue(
        TEXT("Missing definition warning is preserved"),
        Fixture.PrepareResult.ValidationReport.HasIssue(
            ECode::MissingPartDefinition
        )
    );

    TestFalse(
        TEXT("No validation errors"),
        Fixture.PrepareResult.ValidationReport.HasErrors()
    );

    TestEqual(
        TEXT("All three nodes are reported"),
        Fixture.PrepareResult.NodeCount,
        3
    );

    TestEqual(
        TEXT("Both connections are reported"),
        Fixture.PrepareResult.ConnectionCount,
        2
    );

    return true;
}

// =========================================================
// 10 - INVALID FILENAME
// =========================================================

MB_FILE_WRITER_TEST(RejectInvalidFileName)
{
    MB_WRITER_FIXTURE(true);

    FPathSet Output;

    const FPathSet Before = Output;

    const TCHAR* Cases[] =
    {
        TEXT(""),
        TEXT("../Machine"),
        TEXT("C:\\Machine"),
        TEXT("CON"),
        TEXT("Machine.json"),
        TEXT("Machine*")
    };

    for (const TCHAR* Name : Cases)
    {
        const FResult Result =
            FWriter::PrepareTemporaryFile(
                Name,
                Fixture.Original,
                Fixture.Registry,
                Output
            );

        CheckFailure(
            *this,
            Result,
            Before,
            Output
        );

        TestTrue(
            TEXT("Invalid filename status"),
            Result.Status ==
                EStatus::InvalidFilePath
        );
    }

    return true;
}

// =========================================================
// 11 - INVALID DESIGN
// =========================================================

MB_FILE_WRITER_TEST(RejectInvalidDesign)
{
    MB_WRITER_FIXTURE(true);

    const FMachineDesign InvalidDesign;

    FPathSet Output;

    const FPathSet Before = Output;

    const FResult Result =
        FWriter::PrepareTemporaryFile(
            Fixture.BaseName,
            InvalidDesign,
            Fixture.Registry,
            Output
        );

    CheckFailure(
        *this,
        Result,
        Before,
        Output
    );

    TestFalse(
        TEXT("No main design file is created"),
        Fixture.EntryExists(
            Fixture.InitialPaths.DesignFilePath
        )
    );

    TestFalse(
        TEXT("No backup file is created"),
        Fixture.EntryExists(
            Fixture.InitialPaths.BackupFilePath
        )
    );

    return true;
}

// =========================================================
// 12 - INVALID TOPOLOGY
// =========================================================

MB_FILE_WRITER_TEST(RejectInvalidTopology)
{
    MB_WRITER_FIXTURE(true);

    // Keep the definition identity, but make an
    // existing structural connection incompatible.

    Fixture.Definition->AttachmentPoints[0]
        .ConnectionType =
            EConnectionType::Electrical;

    FPathSet Output;

    const FPathSet Before = Output;

    const FResult Result =
        FWriter::PrepareTemporaryFile(
            Fixture.BaseName,
            Fixture.Original,
            Fixture.Registry,
            Output
        );

    CheckFailure(
        *this,
        Result,
        Before,
        Output
    );

    TestTrue(
        TEXT("Topology validation errors are reported"),
        Result.ValidationReport.HasErrors()
    );

    TestTrue(
        TEXT("Incompatible connection issue is preserved"),
        Result.ValidationReport.HasIssue(
            ECode::IncompatibleConnectionType
        )
    );

    TestFalse(
        TEXT("Main design file is not created"),
        Fixture.EntryExists(
            Fixture.InitialPaths.DesignFilePath
        )
    );

    return true;
}

// =========================================================
// 13 - UNIQUE TEMPORARY FILES
// =========================================================

MB_FILE_WRITER_TEST(GenerateUniqueTemporaryFiles)
{
    MB_WRITER_FIXTURE(true);

    TSet<FString> GeneratedPaths;

    constexpr int32 OperationCount = 8;

    for (int32 Index = 0;
         Index < OperationCount;
         ++Index)
    {
        MB_WRITER_REQUIRE(Fixture.Prepare());

        const FString& Path =
            Fixture.PreparedPaths.TemporaryFilePath;

        TestFalse(
            TEXT("Temporary path is unique"),
            GeneratedPaths.Contains(Path)
        );

        GeneratedPaths.Add(Path);

        TestTrue(
            TEXT("Temporary file exists"),
            Fixture.PlatformFile.FileExists(*Path)
        );

        TestEqual(
            TEXT("Main destination remains stable"),
            Fixture.PreparedPaths.DesignFilePath,
            Fixture.InitialPaths.DesignFilePath
        );
    }

    TestEqual(
        TEXT("All operation paths are distinct"),
        GeneratedPaths.Num(),
        OperationCount
    );

    for (const FString& Path : GeneratedPaths)
    {
        TestTrue(
            TEXT("Earlier temporary files remain available"),
            Fixture.PlatformFile.FileExists(*Path)
        );
    }

    return true;
}

// =========================================================
// 14 - PRESERVE EXISTING DESIGN FILE
// =========================================================

MB_FILE_WRITER_TEST(PreserveExistingDesignFile)
{
    MB_WRITER_FIXTURE(true);

    const TArray<uint8> OriginalBytes =
    {
        0x4F, 0x4C, 0x44,
        0x20,
        0x44, 0x45, 0x53, 0x49, 0x47, 0x4E
    };

    MB_WRITER_REQUIRE(
        Fixture.CreateExistingFile(
            Fixture.InitialPaths.DesignFilePath,
            OriginalBytes
        )
    );

    MB_WRITER_REQUIRE(Fixture.Prepare());

    TArray<uint8> Actual;

    MB_WRITER_REQUIRE(
        Fixture.ReadBytes(
            Fixture.InitialPaths.DesignFilePath,
            Actual
        )
    );

    TestTrue(
        TEXT("Existing main file remains byte-identical"),
        Actual == OriginalBytes
    );

    TestTrue(
        TEXT("Prepared file exists separately"),
        Fixture.PlatformFile.FileExists(
            *Fixture.PreparedPaths.TemporaryFilePath
        )
    );

    return true;
}

// =========================================================
// 15 - PRESERVE EXISTING BACKUP FILE
// =========================================================

MB_FILE_WRITER_TEST(PreserveExistingBackupFile)
{
    MB_WRITER_FIXTURE(true);

    const TArray<uint8> BackupBytes =
    {
        0x4F, 0x4C, 0x44,
        0x20,
        0x42, 0x41, 0x43, 0x4B, 0x55, 0x50
    };

    MB_WRITER_REQUIRE(
        Fixture.CreateExistingFile(
            Fixture.InitialPaths.BackupFilePath,
            BackupBytes
        )
    );

    MB_WRITER_REQUIRE(Fixture.Prepare());

    TArray<uint8> Actual;

    MB_WRITER_REQUIRE(
        Fixture.ReadBytes(
            Fixture.InitialPaths.BackupFilePath,
            Actual
        )
    );

    TestTrue(
        TEXT("Existing backup remains byte-identical"),
        Actual == BackupBytes
    );

    TestFalse(
        TEXT("Temporary backup is not created yet"),
        Fixture.EntryExists(
            Fixture.PreparedPaths.TemporaryBackupFilePath
        )
    );

    return true;
}

// =========================================================
// 16 - REPORT TEMPORARY FILE PATH
// =========================================================

MB_FILE_WRITER_TEST(ReportTemporaryFilePath)
{
    MB_WRITER_FIXTURE(true);

    MB_WRITER_REQUIRE(Fixture.Prepare());

    TestEqual(
        TEXT("Result reports prepared temporary path"),
        Fixture.PrepareResult.FilePath,
        Fixture.PreparedPaths.TemporaryFilePath
    );

    TestTrue(
        TEXT("Reported path ends with tmp"),
        Fixture.PrepareResult.FilePath.EndsWith(
            TEXT(".tmp")
        )
    );

    TestTrue(
        TEXT("Temporary path differs from final destination"),
        Fixture.PreparedPaths.TemporaryFilePath !=
            Fixture.PreparedPaths.DesignFilePath
    );

    return true;
}

// =========================================================
// 17 - REPORT PAYLOAD SIZE
// =========================================================

MB_FILE_WRITER_TEST(ReportPayloadSize)
{
    MB_WRITER_FIXTURE(true);

    Fixture.Data.Description =
        TEXT("\u0141\u00F3d\u017A ")
        TEXT("\u65E5\u672C\u8A9E ")
        TEXT("\U0001F680");

    MB_WRITER_REQUIRE(
        Fixture.RebuildDesign()
    );

    TArray<uint8> Expected;

    MB_WRITER_REQUIRE(
        Fixture.GetExpectedBytes(Expected)
    );

    MB_WRITER_REQUIRE(Fixture.Prepare());

    TestEqual(
        TEXT("Reported size matches encoded payload"),
        Fixture.PrepareResult.JsonSizeBytes,
        static_cast<int64>(Expected.Num())
    );

    TestEqual(
        TEXT("Reported size matches physical file"),
        Fixture.PrepareResult.JsonSizeBytes,
        Fixture.PlatformFile.FileSize(
            *Fixture.PreparedPaths.TemporaryFilePath
        )
    );

    return true;
}

// =========================================================
// 18 - REPORT ELEMENT COUNTS
// =========================================================

MB_FILE_WRITER_TEST(ReportElementCounts)
{
    MB_WRITER_FIXTURE(true);

    MB_WRITER_REQUIRE(Fixture.Prepare());

    TestEqual(
        TEXT("Node count is preserved"),
        Fixture.PrepareResult.NodeCount,
        Fixture.Original.GetNodeCount()
    );

    TestEqual(
        TEXT("Connection count is preserved"),
        Fixture.PrepareResult.ConnectionCount,
        Fixture.Original.GetConnectionCount()
    );

    TestEqual(
        TEXT("Expected node count"),
        Fixture.PrepareResult.NodeCount,
        3
    );

    TestEqual(
        TEXT("Expected connection count"),
        Fixture.PrepareResult.ConnectionCount,
        2
    );

    return true;
}

// =========================================================
// 19 - OUTPUT PATH ATOMICITY
// =========================================================

MB_FILE_WRITER_TEST(PreserveOutputPathsOnFailure)
{
    MB_WRITER_FIXTURE(true);

    MB_WRITER_REQUIRE(Fixture.Prepare());

    const FPathSet Before =
        Fixture.PreparedPaths;

    TArray<uint8> BeforeBytes;

    MB_WRITER_REQUIRE(
        Fixture.ReadPreparedBytes(BeforeBytes)
    );

    const FMachineDesign InvalidDesign;

    const FResult Failed =
        FWriter::PrepareTemporaryFile(
            Fixture.BaseName,
            InvalidDesign,
            Fixture.Registry,
            Fixture.PreparedPaths
        );

    CheckFailure(
        *this,
        Failed,
        Before,
        Fixture.PreparedPaths
    );

    TArray<uint8> AfterBytes;

    MB_WRITER_REQUIRE(
        Fixture.ReadBytes(
            Before.TemporaryFilePath,
            AfterBytes
        )
    );

    TestTrue(
        TEXT("Previously prepared file remains unchanged"),
        BeforeBytes == AfterBytes
    );

    return true;
}

// =========================================================
// 20 - RETRY AFTER FAILURE
// =========================================================

MB_FILE_WRITER_TEST(RetryAfterFailure)
{
    MB_WRITER_FIXTURE(true);

    MB_WRITER_REQUIRE(Fixture.Prepare());

    const FPathSet Before =
        Fixture.PreparedPaths;

    // Simulate a registered definition becoming invalid.

    Fixture.Definition->MassKg = -1.0f;

    const FResult Failed =
        FWriter::PrepareTemporaryFile(
            Fixture.BaseName,
            Fixture.Original,
            Fixture.Registry,
            Fixture.PreparedPaths
        );

    CheckFailure(
        *this,
        Failed,
        Before,
        Fixture.PreparedPaths
    );

    // Restore the valid definition and retry.

    Fixture.Definition->MassKg = 10.0f;

    MB_WRITER_REQUIRE(Fixture.Prepare());

    CheckSuccess(*this, Fixture);

    TestTrue(
        TEXT("Retry produces a new temporary file"),
        Fixture.PreparedPaths.TemporaryFilePath !=
            Before.TemporaryFilePath
    );

    TestTrue(
        TEXT("Original temporary file still exists"),
        Fixture.PlatformFile.FileExists(
            *Before.TemporaryFilePath
        )
    );

    MB_WRITER_REQUIRE(
        Fixture.ReadPreparedDesign()
    );

    TestTrue(
        TEXT("Successful retry preserves complete design"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Restored
        )
    );

    return true;
}

#undef MB_WRITER_REQUIRE
#undef MB_WRITER_FIXTURE
#undef MB_FILE_WRITER_TEST

#endif
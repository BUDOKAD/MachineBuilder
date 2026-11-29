#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"

#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformFile.h"

#include "Persistence/MachineDesignFileReader.h"
#include "Persistence/MachineDesignFilePaths.h"
#include "Persistence/MachineDesignJsonSchema.h"
#include "Persistence/MachineDesignSerializer.h"
#include "Persistence/MachineDesignRestoration.h"
#include "Persistence/MachineDesignUtf8Codec.h"

#include "Design/MachineDesign.h"
#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

#include "Serialization/JsonReader.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"

#include "UObject/UObjectGlobals.h"
#include "UObject/StrongObjectPtr.h"

namespace MachineDesignFileReaderTests
{
    using FReader = FMachineDesignFileReader;
    using FResult = FMachineDesignPersistenceResult;
    using FSchema = FMachineDesignJsonSchema;
    using FCodec = FMachineDesignUtf8Codec;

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
    // FILE TEST FIXTURE
    // =================================================

    struct FFixture
    {
        IPlatformFile& PlatformFile;

        FString BaseName;

        FMachineDesignFilePathSet Paths;

        TStrongObjectPtr<UMachinePartDefinition> Definition;

        FMachinePartRegistry Registry;

        FMachineDesignRestorationData Data;

        FMachineDesign Original;
        FMachineDesign Loaded;

        FResult LoadResult;

        FString Json;
        FString Error;

        bool bReady = false;
        bool bOwnsFile = false;
        bool bOwnsDirectory = false;

        explicit FFixture(bool bPopulated = true)
            : PlatformFile(
                FPlatformFileManager::Get().GetPlatformFile()
            )
        {
            BaseName =
                TEXT("MBTest_") +
                FGuid::NewGuid().ToString(
                    EGuidFormats::Digits
                );

            const FResult PathResult =
                FMachineDesignFilePaths::BuildPaths(
                    BaseName,
                    Paths
                );

            if (!PathResult.IsSuccess())
            {
                Error = PathResult.Message.ToString();
                return;
            }

            if (!PlatformFile.DirectoryExists(
                *Paths.RootDirectory))
            {
                if (!PlatformFile.CreateDirectoryTree(
                    *Paths.RootDirectory))
                {
                    Error =
                        TEXT("Test storage directory creation failed.");

                    return;
                }
            }

            // Never overwrite an existing filesystem entry.

            if (PlatformFile.FileExists(
                    *Paths.DesignFilePath) ||
                PlatformFile.DirectoryExists(
                    *Paths.DesignFilePath))
            {
                Error =
                    TEXT("Test filename collision detected.");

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
                TEXT("File Reader Test Machine");

            Data.Description =
                TEXT("Original test design.");

            if (bPopulated && !CreateTopology())
            {
                return;
            }

            bReady = RebuildJson();
        }

        ~FFixture()
        {
            // Delete only entries owned by this fixture.
            // Never delete the shared storage directory.

            if (bOwnsFile)
            {
                PlatformFile.DeleteFile(
                    *Paths.DesignFilePath
                );
            }

            if (bOwnsDirectory)
            {
                PlatformFile.DeleteDirectory(
                    *Paths.DesignFilePath
                );
            }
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
                    TEXT("Test definition creation failed.");

                return false;
            }

            Definition->PartID =
                FName(TEXT("FileReaderTestPart"));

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
                        FVector(1.0, 1.0, 1.0)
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

        bool RebuildJson()
        {
            const FResult RestoreResult =
                FMachineDesignRestoration::Restore(
                    Data,
                    Registry,
                    Original
                );

            if (!RestoreResult.IsSuccess())
            {
                Error =
                    RestoreResult.Message.ToString();

                return false;
            }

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

            return true;
        }

        bool WriteBytes(const TArray<uint8>& Bytes)
        {
            if (bOwnsDirectory ||
                PlatformFile.DirectoryExists(
                    *Paths.DesignFilePath))
            {
                Error =
                    TEXT("Test path is occupied by a directory.");

                return false;
            }

            if (!bOwnsFile &&
                PlatformFile.FileExists(
                    *Paths.DesignFilePath))
            {
                Error =
                    TEXT("Unexpected test file collision.");

                return false;
            }

            TUniquePtr<IFileHandle> Handle(
                PlatformFile.OpenWrite(
                    *Paths.DesignFilePath,
                    false,
                    false
                )
            );

            if (!Handle)
            {
                Error =
                    TEXT("Unable to open test file for writing.");

                return false;
            }

            bOwnsFile = true;

            if (Bytes.Num() > 0 &&
                !Handle->Write(
                    Bytes.GetData(),
                    Bytes.Num()))
            {
                Error =
                    TEXT("Unable to write test file bytes.");

                return false;
            }

            if (!Handle->Flush(true))
            {
                Error =
                    TEXT("Unable to flush test file.");

                return false;
            }

            Handle.Reset();

            return true;
        }

        bool WriteText(
            const FString& Text,
            bool bIncludeBom = false)
        {
            TArray<uint8> Bytes;

            const FResult EncodeResult =
                FCodec::Encode(Text, Bytes);

            if (!EncodeResult.IsSuccess())
            {
                Error =
                    EncodeResult.Message.ToString();

                return false;
            }

            if (bIncludeBom)
            {
                TArray<uint8> WithBom =
                {
                    0xEF, 0xBB, 0xBF
                };

                WithBom.Append(Bytes);

                return WriteBytes(WithBom);
            }

            return WriteBytes(Bytes);
        }

        bool WriteDesign(bool bIncludeBom = false)
        {
            return WriteText(Json, bIncludeBom);
        }

        bool Load()
        {
            LoadResult =
                FReader::Load(
                    BaseName,
                    Registry,
                    Loaded
                );

            if (!LoadResult.IsSuccess())
            {
                Error =
                    LoadResult.Message.ToString();

                return false;
            }

            return true;
        }

        bool CreateDirectoryAtFilePath()
        {
            if (PlatformFile.FileExists(
                    *Paths.DesignFilePath) ||
                PlatformFile.DirectoryExists(
                    *Paths.DesignFilePath))
            {
                Error =
                    TEXT("Test directory path is already occupied.");

                return false;
            }

            bOwnsDirectory =
                PlatformFile.CreateDirectory(
                    *Paths.DesignFilePath
                );

            if (!bOwnsDirectory)
            {
                Error =
                    TEXT("Unable to create test directory.");
            }

            return bOwnsDirectory;
        }

        bool CreateOversizedFile()
        {
            if (bOwnsFile ||
                bOwnsDirectory ||
                PlatformFile.FileExists(
                    *Paths.DesignFilePath) ||
                PlatformFile.DirectoryExists(
                    *Paths.DesignFilePath))
            {
                Error =
                    TEXT("Oversized test path is already occupied.");

                return false;
            }

            TUniquePtr<IFileHandle> Handle(
                PlatformFile.OpenWrite(
                    *Paths.DesignFilePath,
                    false,
                    false
                )
            );

            if (!Handle)
            {
                Error =
                    TEXT("Unable to create oversized test file.");

                return false;
            }

            bOwnsFile = true;

            // Write in small chunks rather than
            // allocating a complete oversized buffer.

            TArray<uint8> Chunk;

            Chunk.Init(0x20, 64 * 1024);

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
                    Error =
                        TEXT("Oversized test file write failed.");

                    return false;
                }

                Remaining -= Count;
            }

            if (!Handle->Flush(true))
            {
                Error =
                    TEXT("Oversized test file flush failed.");

                return false;
            }

            Handle.Reset();

            return PlatformFile.FileSize(
                *Paths.DesignFilePath
            ) == FSchema::MaxJsonSizeBytes + 1;
        }

        TSharedPtr<FJsonObject> ParseJson() const
        {
            TSharedPtr<FJsonObject> Root;

            const TSharedRef<TJsonReader<>> Reader =
                TJsonReaderFactory<>::Create(Json);

            if (!FJsonSerializer::Deserialize(
                    Reader,
                    Root))
            {
                return nullptr;
            }

            return Root;
        }

        bool WriteJsonObject(
            const TSharedPtr<FJsonObject>& Root)
        {
            if (!Root.IsValid())
            {
                Error =
                    TEXT("Invalid test JSON object.");

                return false;
            }

            FString ModifiedJson;

            const TSharedRef<TJsonWriter<>> Writer =
                TJsonWriterFactory<>::Create(
                    &ModifiedJson
                );

            if (!FJsonSerializer::Serialize(
                    Root.ToSharedRef(),
                    Writer))
            {
                Error =
                    TEXT("Test JSON serialization failed.");

                return false;
            }

            return WriteText(ModifiedJson);
        }
    };

    // =================================================
    // FAILURE VERIFICATION
    // =================================================

    static FResult ExpectFailure(
        FAutomationTestBase& Test,
        FFixture& Fixture,
        EStatus ExpectedStatus)
    {
        Fixture.Loaded = Fixture.Original;

        const FMachineDesign Before =
            Fixture.Loaded;

        const FResult Result =
            FReader::Load(
                Fixture.BaseName,
                Fixture.Registry,
                Fixture.Loaded
            );

        Test.TestFalse(
            TEXT("File load fails"),
            Result.IsSuccess()
        );

        const bool bExpectedStatus =
            Result.Status == ExpectedStatus;

        Test.TestTrue(
            TEXT("Expected failure status"),
            bExpectedStatus
        );

        if (!bExpectedStatus)
        {
            Test.AddError(
                FString::Printf(
                    TEXT("Expected status %d, received %d: %s"),
                    static_cast<int32>(ExpectedStatus),
                    static_cast<int32>(Result.Status),
                    *Result.Message.ToString()
                )
            );
        }

        Test.TestFalse(
            TEXT("Failure includes a diagnostic"),
            Result.Message.IsEmpty()
        );

        Test.TestEqual(
            TEXT("Failed operation publishes no node count"),
            Result.NodeCount,
            0
        );

        Test.TestEqual(
            TEXT("Failed operation publishes no connection count"),
            Result.ConnectionCount,
            0
        );

        Test.TestEqual(
            TEXT("Failure reports canonical file path"),
            Result.FilePath,
            Fixture.Paths.DesignFilePath
        );

        Test.TestTrue(
            TEXT("Previous design remains unchanged"),
            DesignsMatch(
                Before,
                Fixture.Loaded
            )
        );

        return Result;
    }
}

#define MB_FILE_READER_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineFileReader##TestName##Test, \
        "MachineBuilder.Persistence.FileReader." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineFileReader##TestName##Test::RunTest( \
        const FString& Parameters \
    )

#define MB_FILE_FIXTURE(Populated) \
    using namespace MachineDesignFileReaderTests; \
    FFixture Fixture(Populated); \
    if (!Fixture.bReady) \
    { \
        AddError(Fixture.Error); \
        return false; \
    }

#define MB_FILE_REQUIRE(Expression) \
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

MB_FILE_READER_TEST(LoadEmptyDesign)
{
    MB_FILE_FIXTURE(false);

    MB_FILE_REQUIRE(Fixture.WriteDesign());
    MB_FILE_REQUIRE(Fixture.Load());

    TestTrue(
        TEXT("Loaded design is empty"),
        Fixture.Loaded.IsEmpty()
    );

    TestTrue(
        TEXT("Empty design uses Success status"),
        Fixture.LoadResult.Status == EStatus::Success
    );

    TestTrue(
        TEXT("Original empty design is preserved"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Loaded
        )
    );

    return true;
}

// =========================================================
// 02 - POPULATED DESIGN
// =========================================================

MB_FILE_READER_TEST(LoadPopulatedDesign)
{
    MB_FILE_FIXTURE(true);

    MB_FILE_REQUIRE(Fixture.WriteDesign());
    MB_FILE_REQUIRE(Fixture.Load());

    TestEqual(
        TEXT("Three nodes loaded"),
        Fixture.Loaded.GetNodeCount(),
        3
    );

    TestEqual(
        TEXT("Two connections loaded"),
        Fixture.Loaded.GetConnectionCount(),
        2
    );

    TestEqual(
        TEXT("Result reports three nodes"),
        Fixture.LoadResult.NodeCount,
        3
    );

    TestEqual(
        TEXT("Result reports two connections"),
        Fixture.LoadResult.ConnectionCount,
        2
    );

    TestTrue(
        TEXT("Complete design survives file loading"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Loaded
        )
    );

    return true;
}

// =========================================================
// 03 - UNICODE DESIGN
// =========================================================

MB_FILE_READER_TEST(LoadUnicodeDesign)
{
    MB_FILE_FIXTURE(true);

    Fixture.Data.DisplayName =
        TEXT("Za\u017C\u00F3\u0142\u0107 Machine");

    Fixture.Data.Description =
        TEXT("Polish: \u0141\u00F3d\u017A\n")
        TEXT("Japanese: \u65E5\u672C\u8A9E\n")
        TEXT("Emoji: \U0001F680\n")
        TEXT("Quotes: \"Test\"");

    MB_FILE_REQUIRE(Fixture.RebuildJson());
    MB_FILE_REQUIRE(Fixture.WriteDesign());
    MB_FILE_REQUIRE(Fixture.Load());

    TestTrue(
        TEXT("Unicode metadata survives disk loading"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Loaded
        )
    );

    return true;
}

// =========================================================
// 04 - UTF-8 BOM
// =========================================================

MB_FILE_READER_TEST(LoadUtf8WithBom)
{
    MB_FILE_FIXTURE(true);

    MB_FILE_REQUIRE(Fixture.WriteDesign(true));
    MB_FILE_REQUIRE(Fixture.Load());

    TestTrue(
        TEXT("UTF-8 BOM does not alter restored design"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Loaded
        )
    );

    TestEqual(
        TEXT("Reported payload excludes BOM"),
        Fixture.LoadResult.JsonSizeBytes,
        Fixture.PlatformFile.FileSize(
            *Fixture.Paths.DesignFilePath
        ) - 3
    );

    return true;
}

// =========================================================
// 05 - DESIGN IDENTITY
// =========================================================

MB_FILE_READER_TEST(PreserveDesignIdentity)
{
    MB_FILE_FIXTURE(true);

    Fixture.Loaded =
        FMachineDesign::CreateNew(
            TEXT("Previous Design")
        );

    const FMachineDesignIdentity Previous =
        Fixture.Loaded.GetIdentity();

    MB_FILE_REQUIRE(Fixture.WriteDesign());
    MB_FILE_REQUIRE(Fixture.Load());

    TestTrue(
        TEXT("Original family and revision GUIDs are preserved"),
        Fixture.Loaded.GetIdentity() ==
            Fixture.Original.GetIdentity()
    );

    TestTrue(
        TEXT("Parent revision is preserved"),
        Fixture.Loaded.GetParentRevisionID() ==
            Fixture.Original.GetParentRevisionID()
    );

    TestFalse(
        TEXT("Previous output identity is replaced"),
        Fixture.Loaded.GetIdentity() == Previous
    );

    return true;
}

// =========================================================
// 06 - COMPLETE TOPOLOGY
// =========================================================

MB_FILE_READER_TEST(PreserveCompleteTopology)
{
    MB_FILE_FIXTURE(true);

    MB_FILE_REQUIRE(Fixture.WriteDesign());
    MB_FILE_REQUIRE(Fixture.Load());

    for (const FMachineDesignNode& Node :
         Fixture.Original.GetNodes())
    {
        const FMachineDesignNode* Actual =
            Fixture.Loaded.FindNode(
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
            TEXT("Node transform is preserved"),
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
            Fixture.Loaded.FindConnection(
                Connection.DesignConnectionID
            )
        );
    }

    TestTrue(
        TEXT("Complete topology remains unchanged"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Loaded
        )
    );

    return true;
}

// =========================================================
// 07 - MISSING DEFINITIONS
// =========================================================

MB_FILE_READER_TEST(LoadWithMissingDefinitions)
{
    MB_FILE_FIXTURE(true);

    MB_FILE_REQUIRE(Fixture.WriteDesign());

    Fixture.Registry.Clear();

    MB_FILE_REQUIRE(Fixture.Load());

    TestTrue(
        TEXT("Missing definitions produce warnings"),
        Fixture.LoadResult.Status ==
            EStatus::SuccessWithWarnings
    );

    TestTrue(
        TEXT("Missing definition diagnostic is preserved"),
        Fixture.LoadResult.ValidationReport.HasIssue(
            ECode::MissingPartDefinition
        )
    );

    TestFalse(
        TEXT("No validation errors"),
        Fixture.LoadResult.ValidationReport.HasErrors()
    );

    TestTrue(
        TEXT("Unresolved design retains complete data"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Loaded
        )
    );

    return true;
}

// =========================================================
// 08 - INVALID FILENAME
// =========================================================

MB_FILE_READER_TEST(RejectInvalidFileName)
{
    MB_FILE_FIXTURE(true);

    const TCHAR* Cases[] =
    {
        TEXT(""),
        TEXT("../Machine"),
        TEXT("C:\\Machine"),
        TEXT("CON"),
        TEXT("Machine.mbdesign.json"),
        TEXT("Machine*")
    };

    for (const TCHAR* Name : Cases)
    {
        Fixture.Loaded = Fixture.Original;

        const FMachineDesign Before =
            Fixture.Loaded;

        const FResult Result =
            FReader::Load(
                Name,
                Fixture.Registry,
                Fixture.Loaded
            );

        TestFalse(
            TEXT("Invalid filename is rejected"),
            Result.IsSuccess()
        );

        TestTrue(
            TEXT("Expected InvalidFilePath status"),
            Result.Status == EStatus::InvalidFilePath
        );

        TestTrue(
            TEXT("Output remains unchanged"),
            DesignsMatch(
                Before,
                Fixture.Loaded
            )
        );
    }

    return true;
}

// =========================================================
// 09 - MISSING FILE
// =========================================================

MB_FILE_READER_TEST(RejectMissingFile)
{
    MB_FILE_FIXTURE(true);

    TestFalse(
        TEXT("Test file does not exist"),
        Fixture.PlatformFile.FileExists(
            *Fixture.Paths.DesignFilePath
        )
    );

    ExpectFailure(
        *this,
        Fixture,
        EStatus::FileNotFound
    );

    TestFalse(
        TEXT("Loading does not create a missing file"),
        Fixture.PlatformFile.FileExists(
            *Fixture.Paths.DesignFilePath
        )
    );

    return true;
}

// =========================================================
// 10 - DIRECTORY INSTEAD OF FILE
// =========================================================

MB_FILE_READER_TEST(RejectDirectoryPath)
{
    MB_FILE_FIXTURE(true);

    MB_FILE_REQUIRE(
        Fixture.CreateDirectoryAtFilePath()
    );

    ExpectFailure(
        *this,
        Fixture,
        EStatus::InvalidFilePath
    );

    TestTrue(
        TEXT("Reader does not remove the directory"),
        Fixture.PlatformFile.DirectoryExists(
            *Fixture.Paths.DesignFilePath
        )
    );

    return true;
}

// =========================================================
// 11 - EMPTY FILE
// =========================================================

MB_FILE_READER_TEST(RejectEmptyFile)
{
    MB_FILE_FIXTURE(true);

    MB_FILE_REQUIRE(Fixture.WriteBytes({}));

    TestEqual(
        TEXT("Test file contains zero bytes"),
        Fixture.PlatformFile.FileSize(
            *Fixture.Paths.DesignFilePath
        ),
        int64(0)
    );

    ExpectFailure(
        *this,
        Fixture,
        EStatus::InvalidJson
    );

    return true;
}

// =========================================================
// 12 - OVERSIZED FILE
// =========================================================

MB_FILE_READER_TEST(RejectOversizedFile)
{
    MB_FILE_FIXTURE(true);

    MB_FILE_REQUIRE(
        Fixture.CreateOversizedFile()
    );

    TestEqual(
        TEXT("File exceeds size limit by one byte"),
        Fixture.PlatformFile.FileSize(
            *Fixture.Paths.DesignFilePath
        ),
        static_cast<int64>(
            FSchema::MaxJsonSizeBytes + 1
        )
    );

    ExpectFailure(
        *this,
        Fixture,
        EStatus::LimitExceeded
    );

    return true;
}

// =========================================================
// 13 - INVALID UTF-8
// =========================================================

MB_FILE_READER_TEST(RejectInvalidUtf8)
{
    MB_FILE_FIXTURE(true);

    const TArray<TArray<uint8>> Cases =
    {
        {0xC0, 0xAF},
        {0xED, 0xA0, 0x80},
        {0xF0, 0x9F, 0x9A},
        {0xF4, 0x90, 0x80, 0x80},
        {0x7B, 0x7D, 0x00}
    };

    for (const TArray<uint8>& Bytes : Cases)
    {
        MB_FILE_REQUIRE(Fixture.WriteBytes(Bytes));

        ExpectFailure(
            *this,
            Fixture,
            EStatus::InvalidEncoding
        );
    }

    return true;
}

// =========================================================
// 14 - UTF-16 FILE
// =========================================================

MB_FILE_READER_TEST(RejectUtf16File)
{
    MB_FILE_FIXTURE(true);

    const TArray<TArray<uint8>> Cases =
    {
        {
            0xFF, 0xFE,
            0x7B, 0x00,
            0x7D, 0x00
        },
        {
            0xFE, 0xFF,
            0x00, 0x7B,
            0x00, 0x7D
        }
    };

    for (const TArray<uint8>& Bytes : Cases)
    {
        MB_FILE_REQUIRE(Fixture.WriteBytes(Bytes));

        ExpectFailure(
            *this,
            Fixture,
            EStatus::InvalidEncoding
        );
    }

    return true;
}

// =========================================================
// 15 - MALFORMED JSON
// =========================================================

MB_FILE_READER_TEST(RejectMalformedJson)
{
    MB_FILE_FIXTURE(true);

    const TCHAR* Cases[] =
    {
        TEXT("{"),
        TEXT("{\"format\":}"),
        TEXT("{\"design\":{},}"),
        TEXT("{}{}")
    };

    for (const TCHAR* Json : Cases)
    {
        MB_FILE_REQUIRE(Fixture.WriteText(Json));

        ExpectFailure(
            *this,
            Fixture,
            EStatus::InvalidJson
        );
    }

    return true;
}

// =========================================================
// 16 - UNSUPPORTED SCHEMA
// =========================================================

MB_FILE_READER_TEST(RejectUnsupportedSchema)
{
    MB_FILE_FIXTURE(true);

    const TSharedPtr<FJsonObject> Root =
        Fixture.ParseJson();

    if (!TestTrue(
        TEXT("Original JSON parses"),
        Root.IsValid()))
    {
        return false;
    }

    Root->SetNumberField(
        TEXT("schemaVersion"),
        999.0
    );

    MB_FILE_REQUIRE(
        Fixture.WriteJsonObject(Root)
    );

    const FResult Result =
        ExpectFailure(
            *this,
            Fixture,
            EStatus::UnsupportedSchemaVersion
        );

    TestEqual(
        TEXT("Document schema field is reported"),
        Result.FieldPath,
        FString(TEXT("$.schemaVersion"))
    );

    return true;
}

// =========================================================
// 17 - INVALID TOPOLOGY
// =========================================================

MB_FILE_READER_TEST(RejectInvalidTopology)
{
    MB_FILE_FIXTURE(true);

    const TSharedPtr<FJsonObject> Root =
        Fixture.ParseJson();

    if (!TestTrue(
        TEXT("Original JSON parses"),
        Root.IsValid()))
    {
        return false;
    }

    const TSharedPtr<FJsonObject>* DesignObject =
        nullptr;

    if (!Root->TryGetObjectField(
            TEXT("design"),
            DesignObject) ||
        DesignObject == nullptr ||
        !DesignObject->IsValid())
    {
        AddError(TEXT("Missing design object."));
        return false;
    }

    const TArray<TSharedPtr<FJsonValue>>* Connections =
        nullptr;

    if (!(*DesignObject)->TryGetArrayField(
            TEXT("connections"),
            Connections) ||
        Connections == nullptr ||
        Connections->IsEmpty())
    {
        AddError(TEXT("Missing test connections."));
        return false;
    }

    const TSharedPtr<FJsonValue>& Value =
        Connections->Last();

    if (!Value.IsValid() ||
        Value->Type != EJson::Object)
    {
        AddError(TEXT("Invalid connection object."));
        return false;
    }

    const TSharedPtr<FJsonObject> Connection =
        Value->AsObject();

    if (!Connection.IsValid())
    {
        AddError(TEXT("Missing connection object."));
        return false;
    }

    Connection->SetStringField(
        TEXT("nodeB"),
        FGuid::NewGuid().ToString(
            EGuidFormats::DigitsWithHyphens
        ).ToLower()
    );

    MB_FILE_REQUIRE(
        Fixture.WriteJsonObject(Root)
    );

    const FResult Result =
        ExpectFailure(
            *this,
            Fixture,
            EStatus::ValidationFailed
        );

    TestTrue(
        TEXT("Missing endpoint validation issue is preserved"),
        Result.ValidationReport.HasIssue(
            ECode::MissingConnectionNode
        )
    );

    return true;
}

// =========================================================
// 18 - FILE PATH REPORTING
// =========================================================

MB_FILE_READER_TEST(ReportFilePath)
{
    MB_FILE_FIXTURE(true);

    MB_FILE_REQUIRE(Fixture.WriteDesign());
    MB_FILE_REQUIRE(Fixture.Load());

    TestEqual(
        TEXT("Successful load reports canonical path"),
        Fixture.LoadResult.FilePath,
        Fixture.Paths.DesignFilePath
    );

    MB_FILE_REQUIRE(
        Fixture.WriteText(TEXT("{"))
    );

    const FResult Failed =
        ExpectFailure(
            *this,
            Fixture,
            EStatus::InvalidJson
        );

    TestEqual(
        TEXT("Failed load also reports canonical path"),
        Failed.FilePath,
        Fixture.Paths.DesignFilePath
    );

    return true;
}

// =========================================================
// 19 - UTF-8 PAYLOAD SIZE
// =========================================================

MB_FILE_READER_TEST(ReportUtf8PayloadSize)
{
    MB_FILE_FIXTURE(true);

    Fixture.Data.Description =
        TEXT("\u0141\u00F3d\u017A ")
        TEXT("\u65E5\u672C\u8A9E ")
        TEXT("\U0001F680");

    MB_FILE_REQUIRE(Fixture.RebuildJson());

    TArray<uint8> ExpectedBytes;

    const FResult EncodeResult =
        FCodec::Encode(
            Fixture.Json,
            ExpectedBytes
        );

    if (!TestTrue(
        TEXT("Expected payload can be encoded"),
        EncodeResult.IsSuccess()))
    {
        return false;
    }

    MB_FILE_REQUIRE(Fixture.WriteDesign());
    MB_FILE_REQUIRE(Fixture.Load());

    TestEqual(
        TEXT("Plain file reports exact payload bytes"),
        Fixture.LoadResult.JsonSizeBytes,
        static_cast<int64>(ExpectedBytes.Num())
    );

    MB_FILE_REQUIRE(Fixture.WriteDesign(true));
    MB_FILE_REQUIRE(Fixture.Load());

    TestEqual(
        TEXT("BOM file reports the same JSON payload size"),
        Fixture.LoadResult.JsonSizeBytes,
        static_cast<int64>(ExpectedBytes.Num())
    );

    TestEqual(
        TEXT("Physical file includes three additional bytes"),
        Fixture.PlatformFile.FileSize(
            *Fixture.Paths.DesignFilePath
        ),
        static_cast<int64>(ExpectedBytes.Num()) + 3
    );

    return true;
}

// =========================================================
// 20 - OUTPUT ATOMICITY
// =========================================================

MB_FILE_READER_TEST(PreserveOutputOnFailure)
{
    MB_FILE_FIXTURE(true);

    MB_FILE_REQUIRE(Fixture.WriteDesign());
    MB_FILE_REQUIRE(Fixture.Load());

    const FMachineDesign Before =
        Fixture.Loaded;

    // Replace disk contents with malformed JSON.

    MB_FILE_REQUIRE(
        Fixture.WriteText(TEXT("{\"broken\":"))
    );

    const FResult Failed =
        FReader::Load(
            Fixture.BaseName,
            Fixture.Registry,
            Fixture.Loaded
        );

    TestFalse(
        TEXT("Corrupted file cannot be loaded"),
        Failed.IsSuccess()
    );

    TestTrue(
        TEXT("Previously loaded design survives failure"),
        DesignsMatch(
            Before,
            Fixture.Loaded
        )
    );

    // Prepare a different valid design.

    Fixture.Data.Identity.MachineDesignID =
        FGuid::NewGuid();

    Fixture.Data.Identity.RevisionID =
        FGuid::NewGuid();

    Fixture.Data.DisplayName =
        TEXT("Replacement Machine");

    MB_FILE_REQUIRE(Fixture.RebuildJson());
    MB_FILE_REQUIRE(Fixture.WriteDesign());
    MB_FILE_REQUIRE(Fixture.Load());

    TestFalse(
        TEXT("Successful retry replaces the original identity"),
        Fixture.Loaded.GetIdentity() ==
            Before.GetIdentity()
    );

    TestTrue(
        TEXT("Replacement design is loaded completely"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Loaded
        )
    );

    return true;
}

#undef MB_FILE_REQUIRE
#undef MB_FILE_FIXTURE
#undef MB_FILE_READER_TEST

#endif
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Persistence/MachineDesignSerializer.h"
#include "Persistence/MachineDesignDeserializer.h"
#include "Persistence/MachineDesignRestoration.h"
#include "Persistence/MachineDesignJsonSchema.h"

#include "Design/MachineDesign.h"
#include "Design/MachineDesignValidator.h"

#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

#include "Serialization/JsonReader.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"

#include "Containers/StringConv.h"

#include "UObject/UObjectGlobals.h"
#include "UObject/StrongObjectPtr.h"

namespace MachineDesignDeserializationTests
{
    using FSerializer = FMachineDesignSerializer;
    using FDeserializer = FMachineDesignDeserializer;
    using FRestoration = FMachineDesignRestoration;

    using FData = FMachineDesignRestorationData;
    using FResult = FMachineDesignPersistenceResult;

    using EStatus = EMachineDesignPersistenceStatus;
    using ECode = EMachineDesignValidationCode;

    // =================================================
    // GENERAL HELPERS
    // =================================================

    static FString GuidString(const FGuid& Guid)
    {
        return Guid.ToString(
            EGuidFormats::DigitsWithHyphens
        ).ToLower();
    }

    static TSharedPtr<FJsonObject> ParseObject(
        const FString& Json
    )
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

    static bool WriteObject(
        const TSharedPtr<FJsonObject>& Root,
        FString& OutJson
    )
    {
        if (!Root.IsValid())
        {
            return false;
        }

        FString Candidate;

        const TSharedRef<TJsonWriter<>> Writer =
            TJsonWriterFactory<>::Create(
                &Candidate
            );

        if (!FJsonSerializer::Serialize(
            Root.ToSharedRef(),
            Writer))
        {
            return false;
        }

        OutJson = MoveTemp(Candidate);

        return true;
    }

    static TSharedPtr<FJsonObject> GetObject(
        const TSharedPtr<FJsonObject>& Parent,
        const TCHAR* Field
    )
    {
        if (!Parent.IsValid())
        {
            return nullptr;
        }

        const TSharedPtr<FJsonObject>* Value =
            nullptr;

        if (!Parent->TryGetObjectField(
                Field,
                Value) ||
            Value == nullptr)
        {
            return nullptr;
        }

        return *Value;
    }

    static TSharedPtr<FJsonObject> GetArrayObject(
        const TSharedPtr<FJsonObject>& Parent,
        const TCHAR* Field,
        int32 Index
    )
    {
        if (!Parent.IsValid())
        {
            return nullptr;
        }

        const TArray<TSharedPtr<FJsonValue>>* Values =
            nullptr;

        if (!Parent->TryGetArrayField(
                Field,
                Values) ||
            Values == nullptr ||
            !Values->IsValidIndex(Index))
        {
            return nullptr;
        }

        const TSharedPtr<FJsonValue>& Value =
            (*Values)[Index];

        if (!Value.IsValid() ||
            Value->Type != EJson::Object)
        {
            return nullptr;
        }

        return Value->AsObject();
    }

    static void SetNumberArray(
        FJsonObject& Object,
        const TCHAR* Field,
        const TArray<double>& Numbers
    )
    {
        TArray<TSharedPtr<FJsonValue>> Values;

        for (double Number : Numbers)
        {
            Values.Add(
                MakeShared<FJsonValueNumber>(
                    Number
                )
            );
        }

        Object.SetArrayField(
            Field,
            Values
        );
    }

    // =================================================
    // DESIGN COMPARISON
    // =================================================

    static bool NodesMatch(
        const FMachineDesignNode& A,
        const FMachineDesignNode& B
    )
    {
        return
            A.DesignNodeID == B.DesignNodeID &&
            A.DefinitionIdentity ==
                B.DefinitionIdentity &&
            A.RelativeTransform.Equals(
                B.RelativeTransform,
                1.0e-6
            );
    }

    static bool ConnectionsMatch(
        const FMachineDesignConnection& A,
        const FMachineDesignConnection& B
    )
    {
        return
            A.DesignConnectionID ==
                B.DesignConnectionID &&
            A.NodeA == B.NodeA &&
            A.NodeB == B.NodeB &&
            A.SocketA == B.SocketA &&
            A.SocketB == B.SocketB &&
            A.ConnectionType ==
                B.ConnectionType;
    }

    static bool DesignsMatch(
        const FMachineDesign& A,
        const FMachineDesign& B
    )
    {
        if (!(A.GetIdentity() == B.GetIdentity()) ||
            A.GetSchemaVersion() !=
                B.GetSchemaVersion() ||
            A.GetParentRevisionID() !=
                B.GetParentRevisionID() ||
            !A.GetDisplayName().Equals(
                B.GetDisplayName(),
                ESearchCase::CaseSensitive
            ) ||
            !A.GetDescription().Equals(
                B.GetDescription(),
                ESearchCase::CaseSensitive
            ) ||
            A.GetNodeCount() !=
                B.GetNodeCount() ||
            A.GetConnectionCount() !=
                B.GetConnectionCount())
        {
            return false;
        }

        for (int32 Index = 0;
             Index < A.GetNodeCount();
             ++Index)
        {
            if (!NodesMatch(
                A.GetNodes()[Index],
                B.GetNodes()[Index]))
            {
                return false;
            }
        }

        for (int32 Index = 0;
             Index < A.GetConnectionCount();
             ++Index)
        {
            if (!ConnectionsMatch(
                A.GetConnections()[Index],
                B.GetConnections()[Index]))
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
        TStrongObjectPtr<UMachinePartDefinition> Version1;
        TStrongObjectPtr<UMachinePartDefinition> Version2;

        FMachinePartRegistry Registry;

        FData Data;

        FMachineDesign Original;
        FMachineDesign Restored;

        FString Json;
        FString Error;

        FResult SerializationResult;
        FResult DeserializationResult;

        TSharedPtr<FJsonObject> Root;
        TSharedPtr<FJsonObject> DesignObject;

        bool bReady = false;

        explicit FFixture(
            EConnectionType Type =
                EConnectionType::Structural
        )
            : Version1(
                NewObject<UMachinePartDefinition>(
                    GetTransientPackage(),
                    NAME_None,
                    RF_Transient
                )
            )
        {
            if (!Version1.Get())
            {
                Error =
                    TEXT("Definition creation failed.");

                return;
            }

            Version1->PartID =
                FName(TEXT("DeserializationTestPart"));

            Version1->MassKg = 10.0f;

            FMachineAttachmentPoint SocketA;

            SocketA.SocketName =
                FName(TEXT("MountA"));

            SocketA.ConnectionType = Type;

            FMachineAttachmentPoint SocketB =
                SocketA;

            SocketB.SocketName =
                FName(TEXT("MountB"));

            Version1->AttachmentPoints.Add(SocketA);
            Version1->AttachmentPoints.Add(SocketB);

            Version1->InitializeDefinitionIdentity();

            Version2.Reset(
                DuplicateObject<UMachinePartDefinition>(
                    Version1.Get(),
                    GetTransientPackage()
                )
            );

            if (!Version2.Get())
            {
                Error =
                    TEXT("Definition duplication failed.");

                return;
            }

            Version2->AdvanceDefinitionVersion();
            Version2->MassKg = 15.0f;

            if (!Registry.RegisterDefinition(
                    Version1.Get(),
                    Error) ||
                !Registry.RegisterDefinition(
                    Version2.Get(),
                    Error))
            {
                return;
            }

            // -----------------------------------------
            // DESIGN METADATA
            // -----------------------------------------

            Data.SchemaVersion =
                FMachineDesign::CurrentSchemaVersion;

            Data.Identity.MachineDesignID =
                FGuid::NewGuid();

            Data.Identity.RevisionID =
                FGuid::NewGuid();

            Data.ParentRevisionID =
                FGuid::NewGuid();

            Data.DisplayName =
                TEXT("Deserialization Test Machine");

            Data.Description =
                TEXT("Original design description.");

            // -----------------------------------------
            // NODES
            // -----------------------------------------

            FMachineDesignNode NodeA;

            NodeA.DesignNodeID =
                FGuid::NewGuid();

            NodeA.DefinitionIdentity =
                Version1->GetDefinitionIdentity();

            NodeA.RelativeTransform =
                FTransform::Identity;

            FMachineDesignNode NodeB;

            NodeB.DesignNodeID =
                FGuid::NewGuid();

            NodeB.DefinitionIdentity =
                Version2->GetDefinitionIdentity();

            NodeB.RelativeTransform =
                FTransform(
                    FRotator(12.5, 37.25, -18.75),
                    FVector(
                        123.456789,
                        -234.567891,
                        345.678912
                    ),
                    FVector(1.25, 0.75, 2.5)
                );

            FMachineDesignNode NodeC;

            NodeC.DesignNodeID =
                FGuid::NewGuid();

            NodeC.DefinitionIdentity =
                Version1->GetDefinitionIdentity();

            NodeC.RelativeTransform =
                FTransform(
                    FQuat::Identity,
                    FVector(-100.0, 50.0, 25.0),
                    FVector::OneVector
                );

            Data.Nodes =
            {
                NodeA,
                NodeB,
                NodeC
            };

            // -----------------------------------------
            // CONNECTIONS
            // -----------------------------------------

            FMachineDesignConnection ConnectionA;

            ConnectionA.DesignConnectionID =
                FGuid::NewGuid();

            ConnectionA.NodeA =
                NodeA.DesignNodeID;

            ConnectionA.NodeB =
                NodeB.DesignNodeID;

            ConnectionA.SocketA =
                FName(TEXT("MountA"));

            ConnectionA.SocketB =
                FName(TEXT("MountB"));

            ConnectionA.ConnectionType = Type;

            FMachineDesignConnection ConnectionB;

            ConnectionB.DesignConnectionID =
                FGuid::NewGuid();

            ConnectionB.NodeA =
                NodeB.DesignNodeID;

            ConnectionB.NodeB =
                NodeC.DesignNodeID;

            ConnectionB.SocketA =
                FName(TEXT("MountA"));

            ConnectionB.SocketB =
                FName(TEXT("MountB"));

            ConnectionB.ConnectionType = Type;

            Data.Connections =
            {
                ConnectionA,
                ConnectionB
            };

            bReady = RebuildJson();
        }

        bool RebuildJson()
        {
            const FResult RestoreResult =
                FRestoration::Restore(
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

            SerializationResult =
                FSerializer::Serialize(
                    Original,
                    Registry,
                    Json
                );

            if (!SerializationResult.IsSuccess())
            {
                Error =
                    SerializationResult.Message.ToString();

                return false;
            }

            Root = ParseObject(Json);

            DesignObject =
                GetObject(
                    Root,
                    TEXT("design")
                );

            if (!Root.IsValid() ||
                !DesignObject.IsValid())
            {
                Error =
                    TEXT("Fixture JSON parsing failed.");

                return false;
            }

            return true;
        }

        bool Deserialize()
        {
            DeserializationResult =
                FDeserializer::Deserialize(
                    Json,
                    Registry,
                    Restored
                );

            if (!DeserializationResult.IsSuccess())
            {
                Error =
                    DeserializationResult.Message.ToString();

                return false;
            }

            return true;
        }

        bool UpdateJson()
        {
            if (!WriteObject(Root, Json))
            {
                Error =
                    TEXT("Modified JSON generation failed.");

                return false;
            }

            return true;
        }

        TSharedPtr<FJsonObject> Node(
            int32 Index
        ) const
        {
            return GetArrayObject(
                DesignObject,
                TEXT("nodes"),
                Index
            );
        }

        TSharedPtr<FJsonObject> Connection(
            int32 Index
        ) const
        {
            return GetArrayObject(
                DesignObject,
                TEXT("connections"),
                Index
            );
        }

        TSharedPtr<FJsonObject> Definition(
            int32 Index
        ) const
        {
            return GetObject(
                Node(Index),
                TEXT("definition")
            );
        }

        TSharedPtr<FJsonObject> Transform(
            int32 Index
        ) const
        {
            return GetObject(
                Node(Index),
                TEXT("transform")
            );
        }
    };

    // =================================================
    // FAILURE VERIFICATION
    // =================================================

    static void ExpectFailure(
        FAutomationTestBase& Test,
        FFixture& Fixture,
        EStatus ExpectedStatus,
        const FString& ExpectedPath = FString()
    )
    {
        // Start with a valid populated output design.
        Fixture.Restored = Fixture.Original;

        const FMachineDesign Before =
            Fixture.Restored;

        const FResult Result =
            FDeserializer::Deserialize(
                Fixture.Json,
                Fixture.Registry,
                Fixture.Restored
            );

        Fixture.DeserializationResult = Result;

        Test.TestFalse(
            TEXT("Invalid document is rejected"),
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
                    TEXT("Expected status %d, received %d. %s"),
                    static_cast<int32>(ExpectedStatus),
                    static_cast<int32>(Result.Status),
                    *Result.Message.ToString()
                )
            );
        }

        Test.TestFalse(
            TEXT("Failure includes diagnostic message"),
            Result.Message.IsEmpty()
        );

        if (!ExpectedPath.IsEmpty())
        {
            Test.TestEqual(
                TEXT("Expected JSON field path"),
                Result.FieldPath,
                ExpectedPath
            );
        }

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

        Test.TestTrue(
            TEXT("Original output design remains unchanged"),
            DesignsMatch(
                Before,
                Fixture.Restored
            )
        );
    }

    static void ExpectValidationFailure(
        FAutomationTestBase& Test,
        FFixture& Fixture,
        ECode ExpectedCode
    )
    {
        ExpectFailure(
            Test,
            Fixture,
            EStatus::ValidationFailed,
            TEXT("$.design")
        );

        Test.TestTrue(
            TEXT("Validation errors are preserved"),
            Fixture.DeserializationResult
                .ValidationReport.HasErrors()
        );

        Test.TestTrue(
            TEXT("Expected validation issue is present"),
            Fixture.DeserializationResult
                .ValidationReport.HasIssue(
                    ExpectedCode
                )
        );
    }
}

#define MB_DESERIALIZATION_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineDeserialization##TestName##Test, \
        "MachineBuilder.Persistence.Deserialization." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineDeserialization##TestName##Test::RunTest( \
        const FString& Parameters \
    )

#define MB_DESERIALIZATION_FIXTURE() \
    using namespace MachineDesignDeserializationTests; \
    FFixture Fixture; \
    if (!Fixture.bReady) \
    { \
        AddError(Fixture.Error); \
        return false; \
    }

#define MB_DESERIALIZE() \
    if (!Fixture.Deserialize()) \
    { \
        AddError(Fixture.Error); \
        return false; \
    }

#define MB_UPDATE_JSON() \
    if (!Fixture.UpdateJson()) \
    { \
        AddError(Fixture.Error); \
        return false; \
    }

#define MB_REQUIRE_JSON_OBJECT(Object) \
    if (!(Object).IsValid()) \
    { \
        AddError(TEXT("Expected fixture JSON object is missing.")); \
        return false; \
    }

// =========================================================
// 01 - EMPTY DESIGN
// =========================================================

MB_DESERIALIZATION_TEST(DeserializeEmptyDesign)
{
    using namespace MachineDesignDeserializationTests;

    FMachinePartRegistry Registry;

    const FMachineDesign Original =
        FMachineDesign::CreateNew(
            TEXT("Empty Design")
        );

    FString Json;

    const FResult SaveResult =
        FSerializer::Serialize(
            Original,
            Registry,
            Json
        );

    if (!SaveResult.IsSuccess())
    {
        AddError(SaveResult.Message.ToString());
        return false;
    }

    FMachineDesign Restored;

    const FResult Result =
        FDeserializer::Deserialize(
            Json,
            Registry,
            Restored
        );

    TestTrue(
        TEXT("Empty design deserializes successfully"),
        Result.IsSuccess()
    );

    TestTrue(
        TEXT("Empty design uses Success status"),
        Result.Status == EStatus::Success
    );

    TestTrue(
        TEXT("Restored design is empty"),
        Restored.IsEmpty()
    );

    TestTrue(
        TEXT("Empty design information is retained"),
        Result.ValidationReport.HasIssue(
            ECode::EmptyDesign
        )
    );

    TestTrue(
        TEXT("Original and restored designs match"),
        DesignsMatch(Original, Restored)
    );

    return true;
}

// =========================================================
// 02 - POPULATED DESIGN
// =========================================================

MB_DESERIALIZATION_TEST(DeserializePopulatedDesign)
{
    MB_DESERIALIZATION_FIXTURE();
    MB_DESERIALIZE();

    TestTrue(
        TEXT("Populated design restores without warnings"),
        Fixture.DeserializationResult.Status ==
            EStatus::Success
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

    TestEqual(
        TEXT("Result reports three nodes"),
        Fixture.DeserializationResult.NodeCount,
        3
    );

    TestEqual(
        TEXT("Result reports two connections"),
        Fixture.DeserializationResult.ConnectionCount,
        2
    );

    TestTrue(
        TEXT("Complete round-trip preserves design"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Restored
        )
    );

    return true;
}

// =========================================================
// 03 - DESIGN IDENTITY
// =========================================================

MB_DESERIALIZATION_TEST(PreserveDesignIdentity)
{
    MB_DESERIALIZATION_FIXTURE();

    Fixture.Restored =
        FMachineDesign::CreateNew(
            TEXT("Previous Design")
        );

    const FMachineDesignIdentity PreviousIdentity =
        Fixture.Restored.GetIdentity();

    MB_DESERIALIZE();

    TestTrue(
        TEXT("Machine family GUID is preserved"),
        Fixture.Restored.GetIdentity().MachineDesignID ==
            Fixture.Original.GetIdentity().MachineDesignID
    );

    TestTrue(
        TEXT("Revision GUID is preserved"),
        Fixture.Restored.GetIdentity().RevisionID ==
            Fixture.Original.GetIdentity().RevisionID
    );

    TestFalse(
        TEXT("Previous output identity is replaced"),
        Fixture.Restored.GetIdentity() ==
            PreviousIdentity
    );

    MB_DESERIALIZE();

    TestTrue(
        TEXT("Repeated imports do not generate new GUIDs"),
        Fixture.Restored.GetIdentity() ==
            Fixture.Original.GetIdentity()
    );

    return true;
}

// =========================================================
// 04 - PARENT REVISION
// =========================================================

MB_DESERIALIZATION_TEST(PreserveParentRevision)
{
    MB_DESERIALIZATION_FIXTURE();
    MB_DESERIALIZE();

    TestTrue(
        TEXT("Original parent revision is valid"),
        Fixture.Data.ParentRevisionID.IsValid()
    );

    TestTrue(
        TEXT("Parent revision GUID is preserved"),
        Fixture.Restored.GetParentRevisionID() ==
            Fixture.Data.ParentRevisionID
    );

    Fixture.Data.ParentRevisionID = FGuid();

    if (!Fixture.RebuildJson())
    {
        AddError(Fixture.Error);
        return false;
    }

    MB_DESERIALIZE();

    TestFalse(
        TEXT("Null parent revision is restored"),
        Fixture.Restored.GetParentRevisionID().IsValid()
    );

    return true;
}

// =========================================================
// 05 - NODE IDENTITIES
// =========================================================

MB_DESERIALIZATION_TEST(PreserveNodeIdentity)
{
    MB_DESERIALIZATION_FIXTURE();
    MB_DESERIALIZE();

    for (const FMachineDesignNode& Expected :
         Fixture.Original.GetNodes())
    {
        const FMachineDesignNode* Actual =
            Fixture.Restored.FindNode(
                Expected.DesignNodeID
            );

        if (!TestNotNull(
            TEXT("Original node GUID exists"),
            Actual))
        {
            return false;
        }

        TestTrue(
            TEXT("Node identity and contents are preserved"),
            NodesMatch(Expected, *Actual)
        );
    }

    return true;
}

// =========================================================
// 06 - CONNECTION IDENTITIES
// =========================================================

MB_DESERIALIZATION_TEST(PreserveConnectionIdentity)
{
    MB_DESERIALIZATION_FIXTURE();
    MB_DESERIALIZE();

    for (const FMachineDesignConnection& Expected :
         Fixture.Original.GetConnections())
    {
        const FMachineDesignConnection* Actual =
            Fixture.Restored.FindConnection(
                Expected.DesignConnectionID
            );

        if (!TestNotNull(
            TEXT("Original connection GUID exists"),
            Actual))
        {
            return false;
        }

        TestTrue(
            TEXT("Connection identity and endpoints are preserved"),
            ConnectionsMatch(Expected, *Actual)
        );
    }

    return true;
}

// =========================================================
// 07 - DEFINITION VERSIONS
// =========================================================

MB_DESERIALIZATION_TEST(PreserveDefinitionVersions)
{
    MB_DESERIALIZATION_FIXTURE();
    MB_DESERIALIZE();

    if (!TestEqual(
        TEXT("Expected restored node count"),
        Fixture.Restored.GetNodeCount(),
        3))
    {
        return false;
    }

    const FMachineDesignNode& A =
        Fixture.Restored.GetNodes()[0];

    const FMachineDesignNode& B =
        Fixture.Restored.GetNodes()[1];

    TestEqual(
        TEXT("Definition version one preserved"),
        A.DefinitionIdentity.DefinitionVersion,
        1
    );

    TestEqual(
        TEXT("Definition version two preserved"),
        B.DefinitionIdentity.DefinitionVersion,
        2
    );

    TestTrue(
        TEXT("Historical versions share original family"),
        A.DefinitionIdentity.PartDefinitionID ==
            B.DefinitionIdentity.PartDefinitionID
    );

    TestTrue(
        TEXT("Complete versioned identities are preserved"),
        A.DefinitionIdentity ==
            Fixture.Version1->GetDefinitionIdentity() &&
        B.DefinitionIdentity ==
            Fixture.Version2->GetDefinitionIdentity()
    );

    return true;
}

// =========================================================
// 08 - TRANSFORMS
// =========================================================

MB_DESERIALIZATION_TEST(PreserveTransforms)
{
    MB_DESERIALIZATION_FIXTURE();
    MB_DESERIALIZE();

    constexpr double Tolerance = 1.0e-6;

    for (const FMachineDesignNode& Expected :
         Fixture.Original.GetNodes())
    {
        const FMachineDesignNode* Actual =
            Fixture.Restored.FindNode(
                Expected.DesignNodeID
            );

        if (!TestNotNull(
            TEXT("Restored node exists"),
            Actual))
        {
            return false;
        }

        TestTrue(
            TEXT("Translation is preserved"),
            Actual->RelativeTransform.GetTranslation()
                .Equals(
                    Expected.RelativeTransform
                        .GetTranslation(),
                    Tolerance
                )
        );

        TestTrue(
            TEXT("Quaternion is preserved"),
            Actual->RelativeTransform.GetRotation()
                .Equals(
                    Expected.RelativeTransform
                        .GetRotation(),
                    Tolerance
                )
        );

        TestTrue(
            TEXT("Scale is preserved"),
            Actual->RelativeTransform.GetScale3D()
                .Equals(
                    Expected.RelativeTransform
                        .GetScale3D(),
                    Tolerance
                )
        );

        TestTrue(
            TEXT("Rotation remains normalized"),
            Actual->RelativeTransform
                .IsRotationNormalized()
        );
    }

    return true;
}

// =========================================================
// 09 - METADATA
// =========================================================

MB_DESERIALIZATION_TEST(PreserveMetadata)
{
    MB_DESERIALIZATION_FIXTURE();

    Fixture.Data.DisplayName =
        TEXT("  Exact Machine Name  ");

    Fixture.Data.Description =
        TEXT("Exact description.\nSecond line.\tEnd.");

    if (!Fixture.RebuildJson())
    {
        AddError(Fixture.Error);
        return false;
    }

    MB_DESERIALIZE();

    TestTrue(
        TEXT("Display name is not silently trimmed"),
        Fixture.Restored.GetDisplayName().Equals(
            Fixture.Data.DisplayName,
            ESearchCase::CaseSensitive
        )
    );

    TestTrue(
        TEXT("Description is preserved exactly"),
        Fixture.Restored.GetDescription().Equals(
            Fixture.Data.Description,
            ESearchCase::CaseSensitive
        )
    );

    TestEqual(
        TEXT("Design schema is preserved"),
        Fixture.Restored.GetSchemaVersion(),
        Fixture.Data.SchemaVersion
    );

    return true;
}

// =========================================================
// 10 - ELEMENT ORDERING
// =========================================================

MB_DESERIALIZATION_TEST(PreserveElementOrdering)
{
    MB_DESERIALIZATION_FIXTURE();

    Fixture.Data.Nodes.Swap(0, 2);
    Fixture.Data.Connections.Swap(0, 1);

    if (!Fixture.RebuildJson())
    {
        AddError(Fixture.Error);
        return false;
    }

    MB_DESERIALIZE();

    TestTrue(
        TEXT("Node and connection ordering is preserved"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Restored
        )
    );

    return true;
}

// =========================================================
// 11 - UNICODE
// =========================================================

MB_DESERIALIZATION_TEST(DeserializeUnicode)
{
    MB_DESERIALIZATION_FIXTURE();

    Fixture.Data.DisplayName =
        TEXT("Za\u017C\u00F3\u0142\u0107 ")
        TEXT("g\u0119\u015Bl\u0105 ja\u017A\u0144");

    Fixture.Data.Description =
        TEXT("Polish: \u0141\u00F3d\u017A\n")
        TEXT("Japanese: \u65E5\u672C\u8A9E\n")
        TEXT("Emoji: \U0001F680\n")
        TEXT("Quotes: \"Test\"\n")
        TEXT("Path: C:\\Machines\\Test\tEnd");

    if (!Fixture.RebuildJson())
    {
        AddError(Fixture.Error);
        return false;
    }

    MB_DESERIALIZE();

    TestTrue(
        TEXT("Unicode name survives complete round-trip"),
        Fixture.Restored.GetDisplayName().Equals(
            Fixture.Data.DisplayName,
            ESearchCase::CaseSensitive
        )
    );

    TestTrue(
        TEXT("Unicode description survives round-trip"),
        Fixture.Restored.GetDescription().Equals(
            Fixture.Data.Description,
            ESearchCase::CaseSensitive
        )
    );

    return true;
}

// =========================================================
// 12 - ALL CONNECTION TYPES
// =========================================================

MB_DESERIALIZATION_TEST(DeserializeConnectionTypes)
{
    using namespace MachineDesignDeserializationTests;

    const EConnectionType Types[] =
    {
        EConnectionType::Structural,
        EConnectionType::Fixed,
        EConnectionType::Revolute,
        EConnectionType::Prismatic,
        EConnectionType::BallSocket,
        EConnectionType::Electrical,
        EConnectionType::Data
    };

    for (EConnectionType Type : Types)
    {
        FFixture Fixture(Type);

        if (!Fixture.bReady ||
            !Fixture.Deserialize())
        {
            AddError(Fixture.Error);
            return false;
        }

        TestTrue(
            TEXT("Connection type survives round-trip"),
            DesignsMatch(
                Fixture.Original,
                Fixture.Restored
            )
        );

        for (const FMachineDesignConnection& Connection :
             Fixture.Restored.GetConnections())
        {
            TestTrue(
                TEXT("Expected connection type is restored"),
                Connection.ConnectionType == Type
            );
        }
    }

    return true;
}

// =========================================================
// 13 - UNKNOWN FIELDS
// =========================================================

MB_DESERIALIZATION_TEST(AcceptUnknownFields)
{
    MB_DESERIALIZATION_FIXTURE();

    Fixture.Root->SetStringField(
        TEXT("futureRootField"),
        TEXT("Unknown")
    );

    Fixture.DesignObject->SetBoolField(
        TEXT("futureDesignField"),
        true
    );

    const auto Node = Fixture.Node(0);
    const auto Definition = Fixture.Definition(0);
    const auto Transform = Fixture.Transform(0);
    const auto Connection = Fixture.Connection(0);

    MB_REQUIRE_JSON_OBJECT(Node);
    MB_REQUIRE_JSON_OBJECT(Definition);
    MB_REQUIRE_JSON_OBJECT(Transform);
    MB_REQUIRE_JSON_OBJECT(Connection);

    Node->SetNumberField(
        TEXT("futureNodeField"),
        42.0
    );

    Definition->SetStringField(
        TEXT("futureDefinitionField"),
        TEXT("Unknown")
    );

    Transform->SetBoolField(
        TEXT("futureTransformField"),
        true
    );

    Connection->SetStringField(
        TEXT("futureConnectionField"),
        TEXT("Unknown")
    );

    MB_UPDATE_JSON();
    MB_DESERIALIZE();

    TestTrue(
        TEXT("Unknown fields do not alter known design data"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Restored
        )
    );

    FString Reserialized;

    const FResult Result =
        FSerializer::Serialize(
            Fixture.Restored,
            Fixture.Registry,
            Reserialized
        );

    TestTrue(
        TEXT("Imported design can be serialized again"),
        Result.IsSuccess()
    );

    TestFalse(
        TEXT("Unknown fields are not automatically preserved"),
        Reserialized.Contains(
            TEXT("futureRootField")
        )
    );

    return true;
}

// =========================================================
// 14 - MALFORMED JSON
// =========================================================

MB_DESERIALIZATION_TEST(RejectInvalidJson)
{
    MB_DESERIALIZATION_FIXTURE();

    const TCHAR* Cases[] =
    {
        TEXT(""),
        TEXT("{"),
        TEXT("{\"format\":}"),
        TEXT("{\"design\":{},}"),
        TEXT("{\"value\":NaN}"),
        TEXT("{}{}")
    };

    for (const TCHAR* Json : Cases)
    {
        Fixture.Json = Json;

        ExpectFailure(
            *this,
            Fixture,
            EStatus::InvalidJson
        );
    }

    return true;
}

// =========================================================
// 15 - INVALID FORMAT
// =========================================================

MB_DESERIALIZATION_TEST(RejectInvalidFormat)
{
    MB_DESERIALIZATION_FIXTURE();

    const TCHAR* Formats[] =
    {
        TEXT(""),
        TEXT("OtherGame.MachineDesign"),
        TEXT("MachineBuilder.SaveGame"),
        TEXT("machinebuilder.machinedesign")
    };

    for (const TCHAR* Format : Formats)
    {
        Fixture.Root->SetStringField(
            TEXT("format"),
            Format
        );

        MB_UPDATE_JSON();

        ExpectFailure(
            *this,
            Fixture,
            EStatus::InvalidFormat,
            TEXT("$.format")
        );
    }

    Fixture.Json = TEXT("[]");

    ExpectFailure(
        *this,
        Fixture,
        EStatus::InvalidFormat
    );

    return true;
}

// =========================================================
// 16 - DOCUMENT SCHEMA VERSION
// =========================================================

MB_DESERIALIZATION_TEST(RejectUnsupportedDocumentSchema)
{
    MB_DESERIALIZATION_FIXTURE();

    const int32 Versions[] =
    {
        -1,
        0,
        2,
        MAX_int32
    };

    for (int32 Version : Versions)
    {
        Fixture.Root->SetNumberField(
            TEXT("schemaVersion"),
            Version
        );

        MB_UPDATE_JSON();

        ExpectFailure(
            *this,
            Fixture,
            EStatus::UnsupportedSchemaVersion,
            TEXT("$.schemaVersion")
        );
    }

    return true;
}

// =========================================================
// 17 - DESIGN SCHEMA VERSION
// =========================================================

MB_DESERIALIZATION_TEST(RejectUnsupportedDesignSchema)
{
    MB_DESERIALIZATION_FIXTURE();

    const int32 Versions[] =
    {
        -1,
        0,
        FMachineDesign::CurrentSchemaVersion + 1,
        MAX_int32
    };

    for (int32 Version : Versions)
    {
        Fixture.DesignObject->SetNumberField(
            TEXT("schemaVersion"),
            Version
        );

        MB_UPDATE_JSON();

        ExpectFailure(
            *this,
            Fixture,
            EStatus::UnsupportedSchemaVersion,
            TEXT("$.design.schemaVersion")
        );
    }

    return true;
}

// =========================================================
// 18 - REQUIRED FIELDS
// =========================================================

MB_DESERIALIZATION_TEST(RejectMissingRequiredFields)
{
    MB_DESERIALIZATION_FIXTURE();

    const TCHAR* RootFields[] =
    {
        TEXT("format"),
        TEXT("schemaVersion"),
        TEXT("design")
    };

    for (const TCHAR* Field : RootFields)
    {
        if (!Fixture.RebuildJson())
        {
            AddError(Fixture.Error);
            return false;
        }

        Fixture.Root->RemoveField(Field);

        MB_UPDATE_JSON();

        ExpectFailure(
            *this,
            Fixture,
            EStatus::MissingRequiredField,
            FString(TEXT("$.")) + Field
        );
    }

    const TCHAR* DesignFields[] =
    {
        TEXT("schemaVersion"),
        TEXT("machineDesignId"),
        TEXT("revisionId"),
        TEXT("parentRevisionId"),
        TEXT("displayName"),
        TEXT("description"),
        TEXT("nodes"),
        TEXT("connections")
    };

    for (const TCHAR* Field : DesignFields)
    {
        if (!Fixture.RebuildJson())
        {
            AddError(Fixture.Error);
            return false;
        }

        Fixture.DesignObject->RemoveField(Field);

        MB_UPDATE_JSON();

        ExpectFailure(
            *this,
            Fixture,
            EStatus::MissingRequiredField,
            FString(TEXT("$.design.")) + Field
        );
    }

    const TCHAR* NodeFields[] =
    {
        TEXT("nodeId"),
        TEXT("definition"),
        TEXT("transform")
    };

    for (const TCHAR* Field : NodeFields)
    {
        if (!Fixture.RebuildJson())
        {
            AddError(Fixture.Error);
            return false;
        }

        const auto Node = Fixture.Node(0);

        MB_REQUIRE_JSON_OBJECT(Node);

        Node->RemoveField(Field);

        MB_UPDATE_JSON();

        ExpectFailure(
            *this,
            Fixture,
            EStatus::MissingRequiredField,
            FString(TEXT("$.design.nodes[0].")) + Field
        );
    }

    const TCHAR* ConnectionFields[] =
    {
        TEXT("connectionId"),
        TEXT("nodeA"),
        TEXT("nodeB"),
        TEXT("socketA"),
        TEXT("socketB"),
        TEXT("type")
    };

    for (const TCHAR* Field : ConnectionFields)
    {
        if (!Fixture.RebuildJson())
        {
            AddError(Fixture.Error);
            return false;
        }

        const auto Connection =
            Fixture.Connection(0);

        MB_REQUIRE_JSON_OBJECT(Connection);

        Connection->RemoveField(Field);

        MB_UPDATE_JSON();

        ExpectFailure(
            *this,
            Fixture,
            EStatus::MissingRequiredField,
            FString(TEXT("$.design.connections[0].")) +
                Field
        );
    }

    return true;
}

// =========================================================
// 19 - INCORRECT FIELD TYPES
// =========================================================

MB_DESERIALIZATION_TEST(RejectInvalidFieldTypes)
{
    MB_DESERIALIZATION_FIXTURE();

    Fixture.Root->SetStringField(
        TEXT("schemaVersion"),
        TEXT("1")
    );

    MB_UPDATE_JSON();

    ExpectFailure(
        *this,
        Fixture,
        EStatus::InvalidFieldType,
        TEXT("$.schemaVersion")
    );

    if (!Fixture.RebuildJson())
    {
        AddError(Fixture.Error);
        return false;
    }

    Fixture.DesignObject->SetNumberField(
        TEXT("displayName"),
        123.0
    );

    MB_UPDATE_JSON();

    ExpectFailure(
        *this,
        Fixture,
        EStatus::InvalidFieldType,
        TEXT("$.design.displayName")
    );

    if (!Fixture.RebuildJson())
    {
        AddError(Fixture.Error);
        return false;
    }

    Fixture.DesignObject->SetObjectField(
        TEXT("nodes"),
        MakeShared<FJsonObject>()
    );

    MB_UPDATE_JSON();

    ExpectFailure(
        *this,
        Fixture,
        EStatus::InvalidFieldType,
        TEXT("$.design.nodes")
    );

    if (!Fixture.RebuildJson())
    {
        AddError(Fixture.Error);
        return false;
    }

    TArray<TSharedPtr<FJsonValue>> InvalidNodes;

    InvalidNodes.Add(
        MakeShared<FJsonValueNumber>(42.0)
    );

    Fixture.DesignObject->SetArrayField(
        TEXT("nodes"),
        InvalidNodes
    );

    MB_UPDATE_JSON();

    ExpectFailure(
        *this,
        Fixture,
        EStatus::InvalidFieldType,
        TEXT("$.design.nodes[0]")
    );

    return true;
}

// =========================================================
// 20 - DUPLICATE JSON FIELDS
// =========================================================

MB_DESERIALIZATION_TEST(RejectDuplicateJsonFields)
{
    MB_DESERIALIZATION_FIXTURE();

    const FString OriginalJson =
        Fixture.Json;

    if (!TestTrue(
        TEXT("Serializer output starts with root object"),
        OriginalJson.StartsWith(TEXT("{"))))
    {
        return false;
    }

    const TCHAR* DuplicateFields[] =
    {
        TEXT("\"format\":\"Duplicate\","),
        TEXT("\"FORMAT\":\"Duplicate\","),
        TEXT("\"\\u0066ormat\":\"Duplicate\",")
    };

    for (const TCHAR* Duplicate : DuplicateFields)
    {
        Fixture.Json =
            FString(TEXT("{")) +
            Duplicate +
            OriginalJson.Mid(1);

        ExpectFailure(
            *this,
            Fixture,
            EStatus::DuplicateField
        );
    }

    return true;
}

// =========================================================
// 21 - INVALID GUID
// =========================================================

MB_DESERIALIZATION_TEST(RejectInvalidGuid)
{
    MB_DESERIALIZATION_FIXTURE();

    const TCHAR* InvalidGuids[] =
    {
        TEXT(""),
        TEXT("not-a-guid"),
        TEXT("00000000-0000-0000-0000-000000000000"),
        TEXT("g0000000-0000-0000-0000-000000000001")
    };

    for (const TCHAR* Guid : InvalidGuids)
    {
        Fixture.DesignObject->SetStringField(
            TEXT("machineDesignId"),
            Guid
        );

        MB_UPDATE_JSON();

        ExpectFailure(
            *this,
            Fixture,
            EStatus::InvalidFieldValue,
            TEXT("$.design.machineDesignId")
        );
    }

    if (!Fixture.RebuildJson())
    {
        AddError(Fixture.Error);
        return false;
    }

    const auto Node = Fixture.Node(1);

    MB_REQUIRE_JSON_OBJECT(Node);

    Node->SetStringField(
        TEXT("nodeId"),
        TEXT("invalid-node")
    );

    MB_UPDATE_JSON();

    ExpectFailure(
        *this,
        Fixture,
        EStatus::InvalidFieldValue,
        TEXT("$.design.nodes[1].nodeId")
    );

    return true;
}

// =========================================================
// 22 - INVALID DEFINITION VERSION
// =========================================================

MB_DESERIALIZATION_TEST(RejectInvalidDefinitionVersion)
{
    MB_DESERIALIZATION_FIXTURE();

    const auto Definition =
        Fixture.Definition(1);

    MB_REQUIRE_JSON_OBJECT(Definition);

    const double Versions[] =
    {
        0.0,
        -1.0,
        1.5,
        2147483648.0
    };

    for (double Version : Versions)
    {
        Definition->SetNumberField(
            TEXT("version"),
            Version
        );

        MB_UPDATE_JSON();

        ExpectFailure(
            *this,
            Fixture,
            EStatus::InvalidFieldValue,
            TEXT("$.design.nodes[1].definition.version")
        );
    }

    Definition->SetStringField(
        TEXT("version"),
        TEXT("2")
    );

    MB_UPDATE_JSON();

    ExpectFailure(
        *this,
        Fixture,
        EStatus::InvalidFieldType,
        TEXT("$.design.nodes[1].definition.version")
    );

    return true;
}

// =========================================================
// 23 - INVALID TRANSFORM
// =========================================================

MB_DESERIALIZATION_TEST(RejectInvalidTransform)
{
    MB_DESERIALIZATION_FIXTURE();

    const auto Transform =
        Fixture.Transform(1);

    MB_REQUIRE_JSON_OBJECT(Transform);

    SetNumberArray(
        *Transform,
        TEXT("scale"),
        {1.0, 0.0, 1.0}
    );

    MB_UPDATE_JSON();

    ExpectFailure(
        *this,
        Fixture,
        EStatus::InvalidFieldValue,
        TEXT("$.design.nodes[1].transform.scale[1]")
    );

    SetNumberArray(
        *Transform,
        TEXT("scale"),
        {1.0, 1.0, 1.0}
    );

    SetNumberArray(
        *Transform,
        TEXT("rotation"),
        {0.0, 0.0, 0.0, 0.5}
    );

    MB_UPDATE_JSON();

    ExpectFailure(
        *this,
        Fixture,
        EStatus::InvalidFieldValue,
        TEXT("$.design.nodes[1].transform.rotation")
    );

    SetNumberArray(
        *Transform,
        TEXT("rotation"),
        {0.0, 0.0, 0.0, 1.0}
    );

    SetNumberArray(
        *Transform,
        TEXT("translation"),
        {1.0, 2.0}
    );

    MB_UPDATE_JSON();

    ExpectFailure(
        *this,
        Fixture,
        EStatus::InvalidFieldValue,
        TEXT("$.design.nodes[1].transform.translation")
    );

    return true;
}

// =========================================================
// 24 - DUPLICATE NODE ID
// =========================================================

MB_DESERIALIZATION_TEST(RejectDuplicateNodeID)
{
    MB_DESERIALIZATION_FIXTURE();

    const auto Node = Fixture.Node(1);

    MB_REQUIRE_JSON_OBJECT(Node);

    Node->SetStringField(
        TEXT("nodeId"),
        GuidString(
            Fixture.Data.Nodes[0].DesignNodeID
        )
    );

    MB_UPDATE_JSON();

    ExpectValidationFailure(
        *this,
        Fixture,
        ECode::DuplicateNodeID
    );

    return true;
}

// =========================================================
// 25 - DUPLICATE CONNECTION ID
// =========================================================

MB_DESERIALIZATION_TEST(RejectDuplicateConnectionID)
{
    MB_DESERIALIZATION_FIXTURE();

    const auto Connection =
        Fixture.Connection(1);

    MB_REQUIRE_JSON_OBJECT(Connection);

    Connection->SetStringField(
        TEXT("connectionId"),
        GuidString(
            Fixture.Data.Connections[0]
                .DesignConnectionID
        )
    );

    MB_UPDATE_JSON();

    ExpectValidationFailure(
        *this,
        Fixture,
        ECode::DuplicateConnectionID
    );

    return true;
}

// =========================================================
// 26 - MISSING CONNECTION ENDPOINT
// =========================================================

MB_DESERIALIZATION_TEST(RejectMissingEndpoint)
{
    MB_DESERIALIZATION_FIXTURE();

    const auto Connection =
        Fixture.Connection(0);

    MB_REQUIRE_JSON_OBJECT(Connection);

    Connection->SetStringField(
        TEXT("nodeB"),
        GuidString(FGuid::NewGuid())
    );

    MB_UPDATE_JSON();

    ExpectValidationFailure(
        *this,
        Fixture,
        ECode::MissingConnectionNode
    );

    return true;
}

// =========================================================
// 27 - ONE MISSING DEFINITION
// =========================================================

MB_DESERIALIZATION_TEST(MissingDefinitionWarnings)
{
    MB_DESERIALIZATION_FIXTURE();

    if (!TestTrue(
        TEXT("Version two can be removed from catalogue"),
        Fixture.Registry.UnregisterDefinition(
            Fixture.Version2->GetDefinitionIdentity()
        )))
    {
        return false;
    }

    MB_DESERIALIZE();

    TestTrue(
        TEXT("Missing definition produces warnings"),
        Fixture.DeserializationResult.Status ==
            EStatus::SuccessWithWarnings
    );

    TestTrue(
        TEXT("Missing definition diagnostic is present"),
        Fixture.DeserializationResult
            .ValidationReport.HasIssue(
                ECode::MissingPartDefinition
            )
    );

    TestFalse(
        TEXT("Missing definition is not a validation error"),
        Fixture.DeserializationResult
            .ValidationReport.HasErrors()
    );

    TestTrue(
        TEXT("Unavailable definition is not removed or replaced"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Restored
        )
    );

    return true;
}

// =========================================================
// 28 - ALL DEFINITIONS MISSING
// =========================================================

MB_DESERIALIZATION_TEST(AllDefinitionsMissing)
{
    MB_DESERIALIZATION_FIXTURE();

    Fixture.Registry.Clear();

    MB_DESERIALIZE();

    TestTrue(
        TEXT("Empty catalogue does not prevent import"),
        Fixture.DeserializationResult.Status ==
            EStatus::SuccessWithWarnings
    );

    TestTrue(
        TEXT("All unresolved data is preserved"),
        DesignsMatch(
            Fixture.Original,
            Fixture.Restored
        )
    );

    TestEqual(
        TEXT("All nodes are retained"),
        Fixture.Restored.GetNodeCount(),
        3
    );

    TestEqual(
        TEXT("All connections are retained"),
        Fixture.Restored.GetConnectionCount(),
        2
    );

    FString Reserialized;

    const FResult SaveResult =
        FSerializer::Serialize(
            Fixture.Restored,
            Fixture.Registry,
            Reserialized
        );

    TestTrue(
        TEXT("Unresolved design can be saved again"),
        SaveResult.Status ==
            EStatus::SuccessWithWarnings
    );

    return true;
}

// =========================================================
// 29 - DESERIALIZATION ATOMICITY
// =========================================================

MB_DESERIALIZATION_TEST(DeserializationAtomicity)
{
    MB_DESERIALIZATION_FIXTURE();
    MB_DESERIALIZE();

    const FMachineDesign Before =
        Fixture.Restored;

    const FString ValidJson =
        Fixture.Json;

    // Prepare a different design identity.

    Fixture.DesignObject->SetStringField(
        TEXT("machineDesignId"),
        GuidString(FGuid::NewGuid())
    );

    Fixture.DesignObject->SetStringField(
        TEXT("revisionId"),
        GuidString(FGuid::NewGuid())
    );

    Fixture.DesignObject->SetStringField(
        TEXT("displayName"),
        TEXT("Replacement Design")
    );

    // Introduce an error in the final connection.

    const auto Connection =
        Fixture.Connection(1);

    MB_REQUIRE_JSON_OBJECT(Connection);

    Connection->SetStringField(
        TEXT("nodeB"),
        GuidString(FGuid::NewGuid())
    );

    MB_UPDATE_JSON();

    const FResult FailedResult =
        FDeserializer::Deserialize(
            Fixture.Json,
            Fixture.Registry,
            Fixture.Restored
        );

    TestFalse(
        TEXT("Invalid replacement is rejected"),
        FailedResult.IsSuccess()
    );

    TestTrue(
        TEXT("Previous design remains completely unchanged"),
        DesignsMatch(
            Before,
            Fixture.Restored
        )
    );

    // Repair the final connection.

    Connection->SetStringField(
        TEXT("nodeB"),
        GuidString(
            Fixture.Data.Nodes[2].DesignNodeID
        )
    );

    MB_UPDATE_JSON();
    MB_DESERIALIZE();

    TestEqual(
        TEXT("Successful replacement is published"),
        Fixture.Restored.GetDisplayName(),
        FString(TEXT("Replacement Design"))
    );

    TestFalse(
        TEXT("Replacement identity is different"),
        Fixture.Restored.GetIdentity() ==
            Before.GetIdentity()
    );

    // Original document can still be imported.

    Fixture.Json = ValidJson;

    MB_DESERIALIZE();

    TestTrue(
        TEXT("Original document restores its original identity"),
        DesignsMatch(
            Before,
            Fixture.Restored
        )
    );

    return true;
}

// =========================================================
// 30 - UTF-8 BYTE COUNT
// =========================================================

MB_DESERIALIZATION_TEST(Utf8ByteCount)
{
    MB_DESERIALIZATION_FIXTURE();

    Fixture.Data.Description =
        TEXT("\u0141\u00F3d\u017A ")
        TEXT("\u65E5\u672C\u8A9E ")
        TEXT("\U0001F680");

    if (!Fixture.RebuildJson())
    {
        AddError(Fixture.Error);
        return false;
    }

    MB_DESERIALIZE();

    const FTCHARToUTF8 Utf8(
        *Fixture.Json,
        Fixture.Json.Len()
    );

    const int64 ExpectedSize =
        static_cast<int64>(Utf8.Length());

    TestEqual(
        TEXT("Deserializer reports actual UTF-8 byte count"),
        Fixture.DeserializationResult.JsonSizeBytes,
        ExpectedSize
    );

    TestEqual(
        TEXT("Serializer and deserializer agree on byte count"),
        Fixture.SerializationResult.JsonSizeBytes,
        Fixture.DeserializationResult.JsonSizeBytes
    );

    TestTrue(
        TEXT("Document size is greater than zero"),
        ExpectedSize > 0
    );

    return true;
}

#undef MB_REQUIRE_JSON_OBJECT
#undef MB_UPDATE_JSON
#undef MB_DESERIALIZE
#undef MB_DESERIALIZATION_FIXTURE
#undef MB_DESERIALIZATION_TEST

#endif
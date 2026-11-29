
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Persistence/MachineDesignSerializer.h"
#include "Persistence/MachineDesignJsonSchema.h"

#include "Design/MachineDesign.h"
#include "Design/MachineDesignOperations.h"

#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"

#include "Containers/StringConv.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#include "UObject/UObjectGlobals.h"
#include "UObject/StrongObjectPtr.h"

namespace MachineDesignSerializationTests
{
    using FSerializer = FMachineDesignSerializer;
    using FResult = FMachineDesignPersistenceResult;
    using FSchema = FMachineDesignJsonSchema;

    using FCommand = FMachineDesignCommand;
    using FOperations = FMachineDesignOperations;

    using EStatus = EMachineDesignPersistenceStatus;
    using ECode = EMachineDesignValidationCode;

    // =================================================
    // TEST HELPERS
    // =================================================

    static FString GuidString(const FGuid& Guid)
    {
        return Guid.ToString(
            EGuidFormats::DigitsWithHyphens
        ).ToLower();
    }

    static FString RepeatCharacter(
        TCHAR Character,
        int32 Count
    )
    {
        return FString::ChrN(Count, Character);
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

    static TSharedPtr<FJsonObject> GetObject(
        const TSharedPtr<FJsonObject>& Parent,
        const TCHAR* FieldName
    )
    {
        if (!Parent.IsValid())
        {
            return nullptr;
        }

        const TSharedPtr<FJsonObject>* Object = nullptr;

        if (!Parent->TryGetObjectField(
                FieldName,
                Object) ||
            Object == nullptr)
        {
            return nullptr;
        }

        return *Object;
    }

    static TSharedPtr<FJsonObject> GetArrayObject(
        const TSharedPtr<FJsonObject>& Parent,
        const TCHAR* FieldName,
        int32 Index
    )
    {
        if (!Parent.IsValid())
        {
            return nullptr;
        }

        const TArray<TSharedPtr<FJsonValue>>* Array =
            nullptr;

        if (!Parent->TryGetArrayField(
                FieldName,
                Array) ||
            Array == nullptr ||
            !Array->IsValidIndex(Index))
        {
            return nullptr;
        }

        const TSharedPtr<FJsonValue>& Value =
            (*Array)[Index];

        if (!Value.IsValid() ||
            Value->Type != EJson::Object)
        {
            return nullptr;
        }

        return Value->AsObject();
    }

    static int32 GetArrayCount(
        const TSharedPtr<FJsonObject>& Parent,
        const TCHAR* FieldName
    )
    {
        if (!Parent.IsValid())
        {
            return INDEX_NONE;
        }

        const TArray<TSharedPtr<FJsonValue>>* Array =
            nullptr;

        if (!Parent->TryGetArrayField(
                FieldName,
                Array) ||
            Array == nullptr)
        {
            return INDEX_NONE;
        }

        return Array->Num();
    }

    static bool StringFieldEquals(
        const TSharedPtr<FJsonObject>& Object,
        const TCHAR* FieldName,
        const FString& Expected
    )
    {
        FString Actual;

        return
            Object.IsValid() &&
            Object->TryGetStringField(
                FieldName,
                Actual
            ) &&
            Actual.Equals(
                Expected,
                ESearchCase::CaseSensitive
            );
    }

    static bool NumberFieldEquals(
        const TSharedPtr<FJsonObject>& Object,
        const TCHAR* FieldName,
        double Expected
    )
    {
        double Actual = 0.0;

        return
            Object.IsValid() &&
            Object->TryGetNumberField(
                FieldName,
                Actual
            ) &&
            Actual == Expected;
    }

    static bool ReadNumberArray(
        const TSharedPtr<FJsonObject>& Object,
        const TCHAR* FieldName,
        int32 ExpectedCount,
        TArray<double>& OutValues
    )
    {
        OutValues.Reset();

        if (!Object.IsValid())
        {
            return false;
        }

        const TArray<TSharedPtr<FJsonValue>>* Array =
            nullptr;

        if (!Object->TryGetArrayField(
                FieldName,
                Array) ||
            Array == nullptr ||
            Array->Num() != ExpectedCount)
        {
            return false;
        }

        for (const TSharedPtr<FJsonValue>& Value : *Array)
        {
            if (!Value.IsValid() ||
                Value->Type != EJson::Number)
            {
                return false;
            }

            const double Number = Value->AsNumber();

            if (!FMath::IsFinite(Number))
            {
                return false;
            }

            OutValues.Add(Number);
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

        FMachineDesign Design =
            FMachineDesign::CreateNew(
                TEXT("Serialization Test Machine")
            );

        FGuid NodeA;
        FGuid NodeB;
        FGuid ConnectionID;

        FResult Result;

        FString Json;
        FString Error;

        TSharedPtr<FJsonObject> Root;
        TSharedPtr<FJsonObject> DesignObject;

        bool bReady = false;

        explicit FFixture(
            EConnectionType ConnectionType =
                EConnectionType::Structural,
            FName SocketNameA =
                FName(TEXT("MountA"))
        )
            : Version1(
                NewObject<UMachinePartDefinition>(
                    GetTransientPackage(),
                    NAME_None,
                    RF_Transient
                )
            )
        {
            Version1->PartID =
                FName(TEXT("SerializationTestPart"));

            Version1->MassKg = 10.0f;

            FMachineAttachmentPoint SocketA;

            SocketA.SocketName = SocketNameA;

            SocketA.ConnectionType =
                ConnectionType;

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

            const FCommand AddA =
                FCommand::MakeAddNode(
                    Version1->GetDefinitionIdentity(),
                    FTransform::Identity
                );

            const FCommand AddB =
                FCommand::MakeAddNode(
                    Version2->GetDefinitionIdentity(),
                    FTransform(
                        FRotator(12.5, 37.25, -18.75),
                        FVector(
                            123.456789,
                            -234.567891,
                            345.678912
                        ),
                        FVector(1.25, 0.75, 2.5)
                    )
                );

            NodeA = AddA.Node.DesignNodeID;
            NodeB = AddB.Node.DesignNodeID;

            const FCommand Connect =
                FCommand::MakeAddConnection(
                    NodeA,
                    SocketNameA,
                    NodeB,
                    FName(TEXT("MountB")),
                    ConnectionType
                );

            ConnectionID =
                Connect.Connection.DesignConnectionID;

            const TArray<FCommand> Commands =
            {
                AddA,
                AddB,
                Connect,
                FCommand::MakeSetDescription(
                    TEXT("Serialization test description.")
                )
            };

            const FMachineDesignOperationResult
                SetupResult =
                    FOperations::ExecuteTransaction(
                        Design,
                        Commands,
                        Registry
                    );

            if (!SetupResult.IsSuccess())
            {
                Error = SetupResult.Message.ToString();

                return;
            }

            bReady = true;
        }

        bool Serialize()
        {
            Result = FSerializer::Serialize(
                Design,
                Registry,
                Json
            );

            if (!Result.IsSuccess())
            {
                Error = Result.Message.ToString();

                return false;
            }

            Root = ParseObject(Json);

            if (!Root.IsValid())
            {
                Error =
                    TEXT("Generated JSON could not be parsed.");

                return false;
            }

            DesignObject = GetObject(
                Root,
                TEXT("design")
            );

            if (!DesignObject.IsValid())
            {
                Error =
                    TEXT("Generated design object is missing.");

                return false;
            }

            return true;
        }

        bool Execute(const FCommand& Command)
        {
            const FMachineDesignOperationResult
                OperationResult =
                    FOperations::ExecuteCommand(
                        Design,
                        Command,
                        Registry
                    );

            if (!OperationResult.IsSuccess())
            {
                Error =
                    OperationResult.Message.ToString();

                return false;
            }

            return true;
        }
    };

    // =================================================
    // SOURCE DESIGN COMPARISON
    // =================================================

    static bool DesignsMatch(
        const FMachineDesign& A,
        const FMachineDesign& B
    )
    {
        if (!(A.GetIdentity() == B.GetIdentity()) ||
            A.GetSchemaVersion() != B.GetSchemaVersion() ||
            A.GetParentRevisionID() !=
                B.GetParentRevisionID() ||
            A.GetDisplayName() != B.GetDisplayName() ||
            A.GetDescription() != B.GetDescription() ||
            A.GetNodeCount() != B.GetNodeCount() ||
            A.GetConnectionCount() !=
                B.GetConnectionCount())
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
                X.DefinitionIdentity !=
                    Y.DefinitionIdentity ||
                !X.RelativeTransform.Equals(
                    Y.RelativeTransform,
                    0.0))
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

            if (X.DesignConnectionID !=
                    Y.DesignConnectionID ||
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
}

#define MB_SERIALIZATION_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineSerialization##TestName##Test, \
        "MachineBuilder.Persistence.Serialization." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineSerialization##TestName##Test::RunTest( \
        const FString& Parameters \
    )

#define MB_SERIALIZATION_FIXTURE() \
    using namespace MachineDesignSerializationTests; \
    FFixture Fixture; \
    if (!Fixture.bReady) \
    { \
        AddError(Fixture.Error); \
        return false; \
    }

#define MB_SERIALIZE() \
    if (!Fixture.Serialize()) \
    { \
        AddError(Fixture.Error); \
        return false; \
    }

// =========================================================
// EMPTY DESIGN
// =========================================================

MB_SERIALIZATION_TEST(SerializeEmptyDesign)
{
    using namespace MachineDesignSerializationTests;

    FMachinePartRegistry Registry;

    const FMachineDesign Design =
        FMachineDesign::CreateNew(
            TEXT("Empty Workshop")
        );

    FString Json;

    const FResult Result =
        FSerializer::Serialize(
            Design,
            Registry,
            Json
        );

    if (!TestTrue(
        TEXT("Empty design can be serialized"),
        Result.IsSuccess()))
    {
        AddError(Result.Message.ToString());
        return false;
    }

    TestTrue(
        TEXT("Empty design uses Success status"),
        Result.Status == EStatus::Success
    );

    TestFalse(
        TEXT("Empty design is not a warning"),
        Result.HasWarnings()
    );

    TestTrue(
        TEXT("Empty design information is preserved"),
        Result.ValidationReport.HasIssue(
            ECode::EmptyDesign
        )
    );

    const TSharedPtr<FJsonObject> Root =
        ParseObject(Json);

    const TSharedPtr<FJsonObject> Object =
        GetObject(Root, TEXT("design"));

    TestTrue(
        TEXT("Correct format identifier"),
        StringFieldEquals(
            Root,
            TEXT("format"),
            TEXT("MachineBuilder.MachineDesign")
        )
    );

    TestTrue(
        TEXT("Document schema version is 1"),
        NumberFieldEquals(
            Root,
            TEXT("schemaVersion"),
            1.0
        )
    );

    TestTrue(
        TEXT("Design schema version is 1"),
        NumberFieldEquals(
            Object,
            TEXT("schemaVersion"),
            1.0
        )
    );

    TestEqual(
        TEXT("Empty nodes array"),
        GetArrayCount(Object, TEXT("nodes")),
        0
    );

    TestEqual(
        TEXT("Empty connections array"),
        GetArrayCount(Object, TEXT("connections")),
        0
    );

    return true;
}

// =========================================================
// POPULATED DESIGN
// =========================================================

MB_SERIALIZATION_TEST(SerializePopulatedDesign)
{
    MB_SERIALIZATION_FIXTURE();
    MB_SERIALIZE();

    TestTrue(
        TEXT("Serialization succeeds without warnings"),
        Fixture.Result.Status == EStatus::Success
    );

    TestFalse(
        TEXT("Generated JSON is not empty"),
        Fixture.Json.IsEmpty()
    );

    TestEqual(
        TEXT("Result contains two nodes"),
        Fixture.Result.NodeCount,
        2
    );

    TestEqual(
        TEXT("Result contains one connection"),
        Fixture.Result.ConnectionCount,
        1
    );

    TestEqual(
        TEXT("JSON contains two nodes"),
        GetArrayCount(
            Fixture.DesignObject,
            TEXT("nodes")
        ),
        2
    );

    TestEqual(
        TEXT("JSON contains one connection"),
        GetArrayCount(
            Fixture.DesignObject,
            TEXT("connections")
        ),
        1
    );

    return true;
}

// =========================================================
// DESIGN IDENTITY
// =========================================================

MB_SERIALIZATION_TEST(PreserveDesignIdentity)
{
    MB_SERIALIZATION_FIXTURE();
    MB_SERIALIZE();

    TestTrue(
        TEXT("Machine design GUID is preserved"),
        StringFieldEquals(
            Fixture.DesignObject,
            TEXT("machineDesignId"),
            GuidString(
                Fixture.Design.GetIdentity()
                    .MachineDesignID
            )
        )
    );

    TestTrue(
        TEXT("Revision GUID is preserved"),
        StringFieldEquals(
            Fixture.DesignObject,
            TEXT("revisionId"),
            GuidString(
                Fixture.Design.GetIdentity()
                    .RevisionID
            )
        )
    );

    const TSharedPtr<FJsonValue>* Parent =
        Fixture.DesignObject->Values.Find(
            TEXT("parentRevisionId")
        );

    TestTrue(
        TEXT("Missing parent revision is JSON null"),
        Parent != nullptr &&
        Parent->IsValid() &&
        (*Parent)->Type == EJson::Null
    );

    return true;
}

// =========================================================
// NODE IDENTITY
// =========================================================

MB_SERIALIZATION_TEST(PreserveNodeIdentity)
{
    MB_SERIALIZATION_FIXTURE();
    MB_SERIALIZE();

    TestTrue(
        TEXT("First node GUID is preserved"),
        StringFieldEquals(
            GetArrayObject(
                Fixture.DesignObject,
                TEXT("nodes"),
                0
            ),
            TEXT("nodeId"),
            GuidString(Fixture.NodeA)
        )
    );

    TestTrue(
        TEXT("Second node GUID is preserved"),
        StringFieldEquals(
            GetArrayObject(
                Fixture.DesignObject,
                TEXT("nodes"),
                1
            ),
            TEXT("nodeId"),
            GuidString(Fixture.NodeB)
        )
    );

    return true;
}

// =========================================================
// CONNECTION IDENTITY
// =========================================================

MB_SERIALIZATION_TEST(PreserveConnectionIdentity)
{
    MB_SERIALIZATION_FIXTURE();
    MB_SERIALIZE();

    const TSharedPtr<FJsonObject> Connection =
        GetArrayObject(
            Fixture.DesignObject,
            TEXT("connections"),
            0
        );

    TestTrue(
        TEXT("Connection GUID is preserved"),
        StringFieldEquals(
            Connection,
            TEXT("connectionId"),
            GuidString(Fixture.ConnectionID)
        )
    );

    TestTrue(
        TEXT("First endpoint is preserved"),
        StringFieldEquals(
            Connection,
            TEXT("nodeA"),
            GuidString(Fixture.NodeA)
        )
    );

    TestTrue(
        TEXT("Second endpoint is preserved"),
        StringFieldEquals(
            Connection,
            TEXT("nodeB"),
            GuidString(Fixture.NodeB)
        )
    );

    TestTrue(
        TEXT("First socket is preserved"),
        StringFieldEquals(
            Connection,
            TEXT("socketA"),
            TEXT("MountA")
        )
    );

    TestTrue(
        TEXT("Second socket is preserved"),
        StringFieldEquals(
            Connection,
            TEXT("socketB"),
            TEXT("MountB")
        )
    );

    return true;
}

// =========================================================
// DEFINITION VERSIONS
// =========================================================

MB_SERIALIZATION_TEST(PreserveDefinitionVersions)
{
    MB_SERIALIZATION_FIXTURE();
    MB_SERIALIZE();

    const TSharedPtr<FJsonObject> DefinitionA =
        GetObject(
            GetArrayObject(
                Fixture.DesignObject,
                TEXT("nodes"),
                0
            ),
            TEXT("definition")
        );

    const TSharedPtr<FJsonObject> DefinitionB =
        GetObject(
            GetArrayObject(
                Fixture.DesignObject,
                TEXT("nodes"),
                1
            ),
            TEXT("definition")
        );

    const FString FamilyID =
        GuidString(
            Fixture.Version1->GetDefinitionIdentity()
                .PartDefinitionID
        );

    TestTrue(
        TEXT("First definition family is preserved"),
        StringFieldEquals(
            DefinitionA,
            TEXT("id"),
            FamilyID
        )
    );

    TestTrue(
        TEXT("Second definition uses same family"),
        StringFieldEquals(
            DefinitionB,
            TEXT("id"),
            FamilyID
        )
    );

    TestTrue(
        TEXT("Definition version 1 is preserved"),
        NumberFieldEquals(
            DefinitionA,
            TEXT("version"),
            1.0
        )
    );

    TestTrue(
        TEXT("Definition version 2 is preserved"),
        NumberFieldEquals(
            DefinitionB,
            TEXT("version"),
            2.0
        )
    );

    return true;
}

// =========================================================
// TRANSFORM SERIALIZATION
// =========================================================

MB_SERIALIZATION_TEST(PreserveTransforms)
{
    MB_SERIALIZATION_FIXTURE();
    MB_SERIALIZE();

    const TSharedPtr<FJsonObject> Transform =
        GetObject(
            GetArrayObject(
                Fixture.DesignObject,
                TEXT("nodes"),
                1
            ),
            TEXT("transform")
        );

    TArray<double> Position;
    TArray<double> Rotation;
    TArray<double> Scale;

    if (!TestTrue(
            TEXT("Translation contains three numbers"),
            ReadNumberArray(
                Transform,
                TEXT("translation"),
                3,
                Position
            )) ||
        !TestTrue(
            TEXT("Rotation contains four numbers"),
            ReadNumberArray(
                Transform,
                TEXT("rotation"),
                4,
                Rotation
            )) ||
        !TestTrue(
            TEXT("Scale contains three numbers"),
            ReadNumberArray(
                Transform,
                TEXT("scale"),
                3,
                Scale
            )))
    {
        return false;
    }

    const FMachineDesignNode* Source =
        Fixture.Design.FindNode(
            Fixture.NodeB
        );

    if (!TestNotNull(
        TEXT("Source node exists"),
        Source))
    {
        return false;
    }

    const FVector ActualPosition(
        Position[0],
        Position[1],
        Position[2]
    );

    const FQuat ActualRotation(
        Rotation[0],
        Rotation[1],
        Rotation[2],
        Rotation[3]
    );

    const FVector ActualScale(
        Scale[0],
        Scale[1],
        Scale[2]
    );

    constexpr double Tolerance = 1.0e-6;

    TestTrue(
        TEXT("Translation precision is preserved"),
        ActualPosition.Equals(
            Source->RelativeTransform.GetTranslation(),
            Tolerance
        )
    );

    TestTrue(
        TEXT("Quaternion precision is preserved"),
        ActualRotation.Equals(
            Source->RelativeTransform.GetRotation(),
            Tolerance
        )
    );

    TestTrue(
        TEXT("Scale precision is preserved"),
        ActualScale.Equals(
            Source->RelativeTransform.GetScale3D(),
            Tolerance
        )
    );

    TestTrue(
        TEXT("Serialized quaternion is normalized"),
        ActualRotation.IsNormalized()
    );

    return true;
}

// =========================================================
// METADATA
// =========================================================

MB_SERIALIZATION_TEST(PreserveMetadata)
{
    MB_SERIALIZATION_FIXTURE();
    MB_SERIALIZE();

    TestTrue(
        TEXT("Display name is preserved"),
        StringFieldEquals(
            Fixture.DesignObject,
            TEXT("displayName"),
            Fixture.Design.GetDisplayName()
        )
    );

    TestTrue(
        TEXT("Description is preserved"),
        StringFieldEquals(
            Fixture.DesignObject,
            TEXT("description"),
            Fixture.Design.GetDescription()
        )
    );

    return true;
}

// =========================================================
// CONNECTION TYPE TOKENS
// =========================================================

MB_SERIALIZATION_TEST(SerializeConnectionTypes)
{
    using namespace MachineDesignSerializationTests;

    struct FTestCase
    {
        EConnectionType Type;
        const TCHAR* ExpectedToken;
    };

    const FTestCase Cases[] =
    {
        {
            EConnectionType::Structural,
            TEXT("Structural")
        },
        {
            EConnectionType::Fixed,
            TEXT("Fixed")
        },
        {
            EConnectionType::Revolute,
            TEXT("Revolute")
        },
        {
            EConnectionType::Prismatic,
            TEXT("Prismatic")
        },
        {
            EConnectionType::BallSocket,
            TEXT("BallSocket")
        },
        {
            EConnectionType::Electrical,
            TEXT("Electrical")
        },
        {
            EConnectionType::Data,
            TEXT("Data")
        }
    };

    for (const FTestCase& Case : Cases)
    {
        FFixture Fixture(Case.Type);

        if (!Fixture.bReady ||
            !Fixture.Serialize())
        {
            AddError(Fixture.Error);

            return false;
        }

        const TSharedPtr<FJsonObject> Connection =
            GetArrayObject(
                Fixture.DesignObject,
                TEXT("connections"),
                0
            );

        TestTrue(
            FString::Printf(
                TEXT("Stable connection token: %s"),
                Case.ExpectedToken
            ),
            StringFieldEquals(
                Connection,
                TEXT("type"),
                Case.ExpectedToken
            )
        );
    }

    return true;
}

// =========================================================
// MISSING DEFINITION RECOVERY
// =========================================================

MB_SERIALIZATION_TEST(MissingDefinitionWarnings)
{
    MB_SERIALIZATION_FIXTURE();

    if (!TestTrue(
        TEXT("Version 2 is removed from catalogue"),
        Fixture.Registry.UnregisterDefinition(
            Fixture.Version2->GetDefinitionIdentity()
        )))
    {
        return false;
    }

    MB_SERIALIZE();

    TestTrue(
        TEXT("Missing definition produces warnings"),
        Fixture.Result.Status ==
            EStatus::SuccessWithWarnings
    );

    TestTrue(
        TEXT("Missing definition issue is reported"),
        Fixture.Result.ValidationReport.HasIssue(
            ECode::MissingPartDefinition
        )
    );

    TestEqual(
        TEXT("Both nodes are still serialized"),
        GetArrayCount(
            Fixture.DesignObject,
            TEXT("nodes")
        ),
        2
    );

    TestEqual(
        TEXT("Connection remains serialized"),
        GetArrayCount(
            Fixture.DesignObject,
            TEXT("connections")
        ),
        1
    );

    const TSharedPtr<FJsonObject> Definition =
        GetObject(
            GetArrayObject(
                Fixture.DesignObject,
                TEXT("nodes"),
                1
            ),
            TEXT("definition")
        );

    TestTrue(
        TEXT("Unavailable version is not substituted"),
        NumberFieldEquals(
            Definition,
            TEXT("version"),
            2.0
        )
    );

    TestTrue(
        TEXT("Unavailable definition GUID is preserved"),
        StringFieldEquals(
            Definition,
            TEXT("id"),
            GuidString(
                Fixture.Version2->GetDefinitionIdentity()
                    .PartDefinitionID
            )
        )
    );

    return true;
}

// =========================================================
// INVALID DESIGN
// =========================================================

MB_SERIALIZATION_TEST(RejectInvalidDesign)
{
    using namespace MachineDesignSerializationTests;

    FMachinePartRegistry Registry;

    const FMachineDesign InvalidDesign;

    FString Json;

    const FResult Result =
        FSerializer::Serialize(
            InvalidDesign,
            Registry,
            Json
        );

    TestFalse(
        TEXT("Uninitialized design is rejected"),
        Result.IsSuccess()
    );

    TestTrue(
        TEXT("Status identifies invalid design"),
        Result.Status == EStatus::InvalidDesign
    );

    TestTrue(
        TEXT("Validation errors are retained"),
        Result.ValidationReport.HasErrors()
    );

    TestTrue(
        TEXT("Invalid identity issue is retained"),
        Result.ValidationReport.HasIssue(
            ECode::InvalidDesignIdentity
        )
    );

    TestTrue(
        TEXT("No invalid JSON is published"),
        Json.IsEmpty()
    );

    return true;
}

// =========================================================
// DISPLAY NAME LIMIT
// =========================================================

MB_SERIALIZATION_TEST(RejectDisplayNameLimit)
{
    using namespace MachineDesignSerializationTests;

    FMachinePartRegistry Registry;

    FString Json;

    const FMachineDesign Boundary =
        FMachineDesign::CreateNew(
            RepeatCharacter(
                TEXT('A'),
                FSchema::MaxDisplayNameLength
            )
        );

    const FResult BoundaryResult =
        FSerializer::Serialize(
            Boundary,
            Registry,
            Json
        );

    TestTrue(
        TEXT("Maximum allowed name is accepted"),
        BoundaryResult.IsSuccess()
    );

    const FMachineDesign Invalid =
        FMachineDesign::CreateNew(
            RepeatCharacter(
                TEXT('A'),
                FSchema::MaxDisplayNameLength + 1
            )
        );

    const FResult Result =
        FSerializer::Serialize(
            Invalid,
            Registry,
            Json
        );

    TestFalse(
        TEXT("Oversized display name is rejected"),
        Result.IsSuccess()
    );

    TestTrue(
        TEXT("Status identifies exceeded limit"),
        Result.Status == EStatus::LimitExceeded
    );

    TestEqual(
        TEXT("Correct field path"),
        Result.FieldPath,
        FString(TEXT("$.design.displayName"))
    );

    return true;
}

// =========================================================
// DESCRIPTION LIMIT
// =========================================================

MB_SERIALIZATION_TEST(RejectDescriptionLimit)
{
    MB_SERIALIZATION_FIXTURE();

    if (!Fixture.Execute(
        FCommand::MakeSetDescription(
            RepeatCharacter(
                TEXT('D'),
                FSchema::MaxDescriptionLength
            )
        )))
    {
        AddError(Fixture.Error);

        return false;
    }

    MB_SERIALIZE();

    if (!Fixture.Execute(
        FCommand::MakeSetDescription(
            RepeatCharacter(
                TEXT('D'),
                FSchema::MaxDescriptionLength + 1
            )
        )))
    {
        AddError(Fixture.Error);

        return false;
    }

    const FResult Result =
        FSerializer::Serialize(
            Fixture.Design,
            Fixture.Registry,
            Fixture.Json
        );

    TestFalse(
        TEXT("Oversized description is rejected"),
        Result.IsSuccess()
    );

    TestTrue(
        TEXT("Status identifies exceeded limit"),
        Result.Status == EStatus::LimitExceeded
    );

    TestEqual(
        TEXT("Correct field path"),
        Result.FieldPath,
        FString(TEXT("$.design.description"))
    );

    return true;
}

// =========================================================
// SOCKET NAME LIMIT
// =========================================================

MB_SERIALIZATION_TEST(RejectSocketNameLimit)
{
    using namespace MachineDesignSerializationTests;

    const FString BoundaryName =
        RepeatCharacter(
            TEXT('S'),
            FSchema::MaxSocketNameLength
        );

    FFixture ValidFixture(
        EConnectionType::Structural,
        FName(*BoundaryName)
    );

    if (!ValidFixture.bReady ||
        !ValidFixture.Serialize())
    {
        AddError(ValidFixture.Error);

        return false;
    }

    const FString InvalidName =
        RepeatCharacter(
            TEXT('S'),
            FSchema::MaxSocketNameLength + 1
        );

    FFixture InvalidFixture(
        EConnectionType::Structural,
        FName(*InvalidName)
    );

    if (!InvalidFixture.bReady)
    {
        AddError(InvalidFixture.Error);

        return false;
    }

    const FResult Result =
        FSerializer::Serialize(
            InvalidFixture.Design,
            InvalidFixture.Registry,
            InvalidFixture.Json
        );

    TestFalse(
        TEXT("Oversized socket name is rejected"),
        Result.IsSuccess()
    );

    TestTrue(
        TEXT("Status identifies exceeded limit"),
        Result.Status == EStatus::LimitExceeded
    );

    TestEqual(
        TEXT("Correct socket field path"),
        Result.FieldPath,
        FString(
            TEXT("$.design.connections[0].socketA")
        )
    );

    return true;
}

// =========================================================
// UNICODE AND JSON ESCAPING
// =========================================================

MB_SERIALIZATION_TEST(SerializeUnicode)
{
    MB_SERIALIZATION_FIXTURE();

    const FString Name =
        TEXT("Za\u017C\u00F3\u0142\u0107 g\u0119\u015Bl\u0105 ja\u017A\u0144");

    const FString Description =
        TEXT("Polish: \u0141\u00F3d\u017A\n")
        TEXT("Japanese: \u65E5\u672C\u8A9E\n")
        TEXT("Emoji: \U0001F680\n")
        TEXT("Quotes: \"Test\"\n")
        TEXT("Backslash: C:\\Machines\\Test\tEnd");

    if (!Fixture.Execute(
            FCommand::MakeSetDisplayName(Name)) ||
        !Fixture.Execute(
            FCommand::MakeSetDescription(Description)))
    {
        AddError(Fixture.Error);

        return false;
    }

    MB_SERIALIZE();

    TestTrue(
        TEXT("Unicode display name is preserved"),
        StringFieldEquals(
            Fixture.DesignObject,
            TEXT("displayName"),
            Name
        )
    );

    TestTrue(
        TEXT("Unicode and escaped characters are preserved"),
        StringFieldEquals(
            Fixture.DesignObject,
            TEXT("description"),
            Description
        )
    );

    return true;
}

// =========================================================
// UTF-8 BYTE COUNT
// =========================================================

MB_SERIALIZATION_TEST(Utf8ByteCount)
{
    MB_SERIALIZATION_FIXTURE();

    if (!Fixture.Execute(
        FCommand::MakeSetDescription(
            TEXT("\u0141\u00F3d\u017A \u65E5\u672C\u8A9E \U0001F680")
        )))
    {
        AddError(Fixture.Error);

        return false;
    }

    MB_SERIALIZE();

    const FTCHARToUTF8 Utf8(
        *Fixture.Json,
        Fixture.Json.Len()
    );

    TestEqual(
        TEXT("Reported size matches UTF-8 bytes"),
        Fixture.Result.JsonSizeBytes,
        static_cast<int64>(Utf8.Length())
    );

    TestTrue(
        TEXT("Generated document has nonzero byte size"),
        Fixture.Result.JsonSizeBytes > 0
    );

    TestTrue(
        TEXT("Document remains within size limit"),
        Fixture.Result.JsonSizeBytes <=
            FSchema::MaxJsonSizeBytes
    );

    return true;
}

// =========================================================
// SERIALIZATION ATOMICITY
// =========================================================

MB_SERIALIZATION_TEST(SerializationAtomicity)
{
    MB_SERIALIZATION_FIXTURE();
    MB_SERIALIZE();

    const FString PreviousJson =
        Fixture.Json;

    const FMachineDesign InvalidDesign;

    const FResult Result =
        FSerializer::Serialize(
            InvalidDesign,
            Fixture.Registry,
            Fixture.Json
        );

    TestFalse(
        TEXT("Invalid serialization fails"),
        Result.IsSuccess()
    );

    TestTrue(
        TEXT("Previous successful JSON remains unchanged"),
        Fixture.Json.Equals(
            PreviousJson,
            ESearchCase::CaseSensitive
        )
    );

    // Also verify failure after metadata checks,
    // using an invalid registered definition.

    Fixture.Version2->MassKg = -1.0f;

    const FResult ValidationResult =
        FSerializer::Serialize(
            Fixture.Design,
            Fixture.Registry,
            Fixture.Json
        );

    TestFalse(
        TEXT("Invalid definition prevents serialization"),
        ValidationResult.IsSuccess()
    );

    TestTrue(
        TEXT("Validation failure status is returned"),
        ValidationResult.Status ==
            EStatus::ValidationFailed
    );

    TestTrue(
        TEXT("Validation failure preserves previous output"),
        Fixture.Json.Equals(
            PreviousJson,
            ESearchCase::CaseSensitive
        )
    );

    return true;
}

// =========================================================
// SOURCE IMMUTABILITY
// =========================================================

MB_SERIALIZATION_TEST(SourceDesignUnchanged)
{
    MB_SERIALIZATION_FIXTURE();

    const FMachineDesign Before =
        Fixture.Design;

    MB_SERIALIZE();

    TestTrue(
        TEXT("Source design remains unchanged"),
        DesignsMatch(
            Before,
            Fixture.Design
        )
    );

    if (!TestTrue(
        TEXT("One definition is unregistered"),
        Fixture.Registry.UnregisterDefinition(
            Fixture.Version2->GetDefinitionIdentity()
        )))
    {
        return false;
    }

    MB_SERIALIZE();

    TestTrue(
        TEXT("Unresolved design also remains unchanged"),
        DesignsMatch(
            Before,
            Fixture.Design
        )
    );

    TestTrue(
        TEXT("Unresolved design still reports warnings"),
        Fixture.Result.HasWarnings()
    );

    return true;
}

#undef MB_SERIALIZE
#undef MB_SERIALIZATION_FIXTURE
#undef MB_SERIALIZATION_TEST

#endif

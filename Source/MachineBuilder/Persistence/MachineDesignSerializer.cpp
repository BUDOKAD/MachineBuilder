
#include "Persistence/MachineDesignSerializer.h"

#include "Persistence/MachineDesignJsonSchema.h"
#include "Design/MachineDesign.h"
#include "Design/MachineDesignValidator.h"
#include "Catalogue/MachinePartRegistry.h"

#include "Containers/StringConv.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Policies/PrettyJsonPrintPolicy.h"

namespace MachineDesignSerialization
{
    using FSchema = FMachineDesignJsonSchema;
    using FResult = FMachineDesignPersistenceResult;
    using EStatus = EMachineDesignPersistenceStatus;

    static FResult Fail(
        EStatus Status,
        const FString& Message,
        const FString& FieldPath = FString()
    )
    {
        return FResult::MakeFailure(
            Status,
            FText::FromString(Message),
            FieldPath
        );
    }

    // =================================================
    // GUID SERIALIZATION
    // =================================================

    static FString GuidToString(const FGuid& Guid)
    {
        return Guid.ToString(
            EGuidFormats::DigitsWithHyphens
        ).ToLower();
    }

    // =================================================
    // TEXT VALIDATION
    // =================================================

    static bool IsValidText(const FString& Value)
    {
        // Reject embedded null characters and invalid
        // Unicode surrogate sequences.

        for (int32 Index = 0;
             Index < Value.Len();
             ++Index)
        {
            const uint32 Code =
                static_cast<uint32>(Value[Index]);

            if (Code == 0)
            {
                return false;
            }

            if constexpr (sizeof(TCHAR) == 2)
            {
                if (Code >= 0xD800 &&
                    Code <= 0xDBFF)
                {
                    if (Index + 1 >= Value.Len())
                    {
                        return false;
                    }

                    const uint32 Next =
                        static_cast<uint32>(
                            Value[Index + 1]
                        );

                    if (Next < 0xDC00 ||
                        Next > 0xDFFF)
                    {
                        return false;
                    }

                    ++Index;
                }
                else if (Code >= 0xDC00 &&
                         Code <= 0xDFFF)
                {
                    return false;
                }
            }
            else
            {
                if (Code > 0x10FFFF ||
                    (Code >= 0xD800 &&
                     Code <= 0xDFFF))
                {
                    return false;
                }
            }
        }

        return true;
    }

    // =================================================
    // CONNECTION TYPE MAPPING
    // =================================================

    static const TCHAR* ConnectionTypeToToken(
        EConnectionType Type
    )
    {
        switch (Type)
        {
            case EConnectionType::Structural:
                return FSchema::StructuralToken;

            case EConnectionType::Fixed:
                return FSchema::FixedToken;

            case EConnectionType::Revolute:
                return FSchema::RevoluteToken;

            case EConnectionType::Prismatic:
                return FSchema::PrismaticToken;

            case EConnectionType::BallSocket:
                return FSchema::BallSocketToken;

            case EConnectionType::Electrical:
                return FSchema::ElectricalToken;

            case EConnectionType::Data:
                return FSchema::DataToken;

            default:
                return nullptr;
        }
    }

    // =================================================
    // TRANSFORM SERIALIZATION
    // =================================================

    static TArray<TSharedPtr<FJsonValue>> MakeVectorArray(
        const FVector& Vector
    )
    {
        TArray<TSharedPtr<FJsonValue>> Values;

        Values.Reserve(3);

        Values.Add(
            MakeShared<FJsonValueNumber>(Vector.X)
        );

        Values.Add(
            MakeShared<FJsonValueNumber>(Vector.Y)
        );

        Values.Add(
            MakeShared<FJsonValueNumber>(Vector.Z)
        );

        return Values;
    }

    static TArray<TSharedPtr<FJsonValue>> MakeQuaternionArray(
        const FQuat& Rotation
    )
    {
        TArray<TSharedPtr<FJsonValue>> Values;

        Values.Reserve(4);

        Values.Add(
            MakeShared<FJsonValueNumber>(Rotation.X)
        );

        Values.Add(
            MakeShared<FJsonValueNumber>(Rotation.Y)
        );

        Values.Add(
            MakeShared<FJsonValueNumber>(Rotation.Z)
        );

        Values.Add(
            MakeShared<FJsonValueNumber>(Rotation.W)
        );

        return Values;
    }

    static TSharedRef<FJsonObject> MakeTransformObject(
        const FTransform& Transform
    )
    {
        TSharedRef<FJsonObject> Object =
            MakeShared<FJsonObject>();

        Object->SetArrayField(
            FSchema::Translation,
            MakeVectorArray(
                Transform.GetTranslation()
            )
        );

        Object->SetArrayField(
            FSchema::Rotation,
            MakeQuaternionArray(
                Transform.GetRotation()
            )
        );

        Object->SetArrayField(
            FSchema::Scale,
            MakeVectorArray(
                Transform.GetScale3D()
            )
        );

        return Object;
    }

    // =================================================
    // DEFINITION IDENTITY SERIALIZATION
    // =================================================

    static TSharedRef<FJsonObject> MakeDefinitionObject(
        const FMachinePartDefinitionIdentity& Identity
    )
    {
        TSharedRef<FJsonObject> Object =
            MakeShared<FJsonObject>();

        Object->SetStringField(
            FSchema::DefinitionId,
            GuidToString(
                Identity.PartDefinitionID
            )
        );

        Object->SetNumberField(
            FSchema::DefinitionVersion,
            Identity.DefinitionVersion
        );

        return Object;
    }

    // =================================================
    // NODE SERIALIZATION
    // =================================================

    static TSharedRef<FJsonObject> MakeNodeObject(
        const FMachineDesignNode& Node
    )
    {
        TSharedRef<FJsonObject> Object =
            MakeShared<FJsonObject>();

        Object->SetStringField(
            FSchema::NodeId,
            GuidToString(Node.DesignNodeID)
        );

        Object->SetObjectField(
            FSchema::Definition,
            MakeDefinitionObject(
                Node.DefinitionIdentity
            )
        );

        Object->SetObjectField(
            FSchema::Transform,
            MakeTransformObject(
                Node.RelativeTransform
            )
        );

        return Object;
    }

    // =================================================
    // CONNECTION SERIALIZATION
    // =================================================

    static TSharedRef<FJsonObject> MakeConnectionObject(
        const FMachineDesignConnection& Connection,
        const TCHAR* TypeToken
    )
    {
        TSharedRef<FJsonObject> Object =
            MakeShared<FJsonObject>();

        Object->SetStringField(
            FSchema::ConnectionId,
            GuidToString(
                Connection.DesignConnectionID
            )
        );

        Object->SetStringField(
            FSchema::NodeA,
            GuidToString(Connection.NodeA)
        );

        Object->SetStringField(
            FSchema::SocketA,
            Connection.SocketA.ToString()
        );

        Object->SetStringField(
            FSchema::NodeB,
            GuidToString(Connection.NodeB)
        );

        Object->SetStringField(
            FSchema::SocketB,
            Connection.SocketB.ToString()
        );

        Object->SetStringField(
            FSchema::ConnectionType,
            TypeToken
        );

        return Object;
    }

    // =================================================
    // DOCUMENT LIMIT VALIDATION
    // =================================================

    static FResult ValidateDocumentLimits(
        const FMachineDesign& Design
    )
    {
        if (Design.GetNodeCount() >
            FSchema::MaxNodeCount)
        {
            return Fail(
                EStatus::LimitExceeded,
                TEXT("Maximum node count exceeded."),
                TEXT("$.design.nodes")
            );
        }

        if (Design.GetConnectionCount() >
            FSchema::MaxConnectionCount)
        {
            return Fail(
                EStatus::LimitExceeded,
                TEXT("Maximum connection count exceeded."),
                TEXT("$.design.connections")
            );
        }

        if (Design.GetDisplayName().Len() >
            FSchema::MaxDisplayNameLength)
        {
            return Fail(
                EStatus::LimitExceeded,
                TEXT("Maximum display name length exceeded."),
                TEXT("$.design.displayName")
            );
        }

        if (Design.GetDescription().Len() >
            FSchema::MaxDescriptionLength)
        {
            return Fail(
                EStatus::LimitExceeded,
                TEXT("Maximum description length exceeded."),
                TEXT("$.design.description")
            );
        }

        if (!IsValidText(Design.GetDisplayName()))
        {
            return Fail(
                EStatus::InvalidFieldValue,
                TEXT("Display name contains invalid text."),
                TEXT("$.design.displayName")
            );
        }

        if (!IsValidText(Design.GetDescription()))
        {
            return Fail(
                EStatus::InvalidFieldValue,
                TEXT("Description contains invalid text."),
                TEXT("$.design.description")
            );
        }

        const TArray<FMachineDesignConnection>& Connections =
            Design.GetConnections();

        for (int32 Index = 0;
             Index < Connections.Num();
             ++Index)
        {
            const FMachineDesignConnection& Connection =
                Connections[Index];

            const FString SocketA =
                Connection.SocketA.ToString();

            const FString SocketB =
                Connection.SocketB.ToString();

            const FString BasePath =
                FString::Printf(
                    TEXT("$.design.connections[%d]"),
                    Index
                );

            if (SocketA.Len() >
                FSchema::MaxSocketNameLength)
            {
                return Fail(
                    EStatus::LimitExceeded,
                    TEXT("Maximum socket name length exceeded."),
                    BasePath + TEXT(".socketA")
                );
            }

            if (SocketB.Len() >
                FSchema::MaxSocketNameLength)
            {
                return Fail(
                    EStatus::LimitExceeded,
                    TEXT("Maximum socket name length exceeded."),
                    BasePath + TEXT(".socketB")
                );
            }

            if (!IsValidText(SocketA))
            {
                return Fail(
                    EStatus::InvalidFieldValue,
                    TEXT("Socket A contains invalid text."),
                    BasePath + TEXT(".socketA")
                );
            }

            if (!IsValidText(SocketB))
            {
                return Fail(
                    EStatus::InvalidFieldValue,
                    TEXT("Socket B contains invalid text."),
                    BasePath + TEXT(".socketB")
                );
            }
        }

        FResult Result;

        Result.Status = EStatus::Success;

        return Result;
    }
}

// =========================================================
// PUBLIC SERIALIZATION API
// =========================================================

FMachineDesignPersistenceResult
FMachineDesignSerializer::Serialize(
    const FMachineDesign& Design,
    const FMachinePartRegistry& Registry,
    FString& OutJson
)
{
    using namespace MachineDesignSerialization;

    // -------------------------------------------------
    // EXECUTION REQUIREMENTS
    // -------------------------------------------------

    if (!IsInGameThread())
    {
        return Fail(
            EStatus::InvalidExecutionThread,
            TEXT("Serialization requires the game thread.")
        );
    }

    // -------------------------------------------------
    // DOCUMENT LIMITS
    // -------------------------------------------------

    const FResult LimitResult =
        ValidateDocumentLimits(Design);

    if (!LimitResult.IsSuccess())
    {
        return LimitResult;
    }

    // -------------------------------------------------
    // DESIGN METADATA
    // -------------------------------------------------

    const FMachineDesignValidationReport MetadataReport =
        FMachineDesignValidator::ValidateMetadata(
            Design
        );

    if (MetadataReport.HasErrors())
    {
        FResult Result = Fail(
            EStatus::InvalidDesign,
            TEXT("Design metadata is invalid."),
            TEXT("$.design")
        );

        Result.ValidationReport = MetadataReport;

        return Result;
    }

    // -------------------------------------------------
    // COMPLETE DESIGN VALIDATION
    // -------------------------------------------------

    const FMachineDesignValidationReport Report =
        FMachineDesignValidator::Validate(
            Design,
            Registry
        );

    if (Report.HasErrors())
    {
        FResult Result = Fail(
            EStatus::ValidationFailed,
            TEXT("Design failed serialization validation."),
            TEXT("$.design")
        );

        Result.ValidationReport = Report;

        return Result;
    }

    // Missing definitions are warnings.
    // Never remove unresolved nodes or connections.

    // -------------------------------------------------
    // ROOT DOCUMENT
    // -------------------------------------------------

    TSharedRef<FJsonObject> Root =
        MakeShared<FJsonObject>();

    Root->SetStringField(
        FSchema::Format,
        FSchema::FormatIdentifier
    );

    Root->SetNumberField(
        FSchema::SchemaVersion,
        FSchema::CurrentSchemaVersion
    );

    // -------------------------------------------------
    // DESIGN METADATA OBJECT
    // -------------------------------------------------

    TSharedRef<FJsonObject> DesignObject =
        MakeShared<FJsonObject>();

    DesignObject->SetNumberField(
        FSchema::SchemaVersion,
        Design.GetSchemaVersion()
    );

    const FMachineDesignIdentity& Identity =
        Design.GetIdentity();

    DesignObject->SetStringField(
        FSchema::MachineDesignId,
        GuidToString(Identity.MachineDesignID)
    );

    DesignObject->SetStringField(
        FSchema::RevisionId,
        GuidToString(Identity.RevisionID)
    );

    if (Design.GetParentRevisionID().IsValid())
    {
        DesignObject->SetStringField(
            FSchema::ParentRevisionId,
            GuidToString(
                Design.GetParentRevisionID()
            )
        );
    }
    else
    {
        DesignObject->SetField(
            FSchema::ParentRevisionId,
            MakeShared<FJsonValueNull>()
        );
    }

    DesignObject->SetStringField(
        FSchema::DisplayName,
        Design.GetDisplayName()
    );

    DesignObject->SetStringField(
        FSchema::Description,
        Design.GetDescription()
    );

    // -------------------------------------------------
    // DESIGN NODES
    // -------------------------------------------------

    TArray<TSharedPtr<FJsonValue>> NodeValues;

    NodeValues.Reserve(
        Design.GetNodeCount()
    );

    for (const FMachineDesignNode& Node :
         Design.GetNodes())
    {
        NodeValues.Add(
            MakeShared<FJsonValueObject>(
                MakeNodeObject(Node)
            )
        );
    }

    DesignObject->SetArrayField(
        FSchema::Nodes,
        NodeValues
    );

    // -------------------------------------------------
    // DESIGN CONNECTIONS
    // -------------------------------------------------

    TArray<TSharedPtr<FJsonValue>> ConnectionValues;

    ConnectionValues.Reserve(
        Design.GetConnectionCount()
    );

    const TArray<FMachineDesignConnection>& Connections =
        Design.GetConnections();

    for (int32 Index = 0;
         Index < Connections.Num();
         ++Index)
    {
        const FMachineDesignConnection& Connection =
            Connections[Index];

        const TCHAR* TypeToken =
            ConnectionTypeToToken(
                Connection.ConnectionType
            );

        if (TypeToken == nullptr)
        {
            return Fail(
                EStatus::InvalidFieldValue,
                TEXT("Unsupported connection type."),
                FString::Printf(
                    TEXT("$.design.connections[%d].type"),
                    Index
                )
            );
        }

        ConnectionValues.Add(
            MakeShared<FJsonValueObject>(
                MakeConnectionObject(
                    Connection,
                    TypeToken
                )
            )
        );
    }

    DesignObject->SetArrayField(
        FSchema::Connections,
        ConnectionValues
    );

    Root->SetObjectField(
        FSchema::Design,
        DesignObject
    );

    // -------------------------------------------------
    // SERIALIZE INTO TEMPORARY OUTPUT
    // -------------------------------------------------

    FString CandidateJson;

    const TSharedRef<
        TJsonWriter<
            TCHAR,
            TPrettyJsonPrintPolicy<TCHAR>
        >
    > Writer =
        TJsonWriterFactory<
            TCHAR,
            TPrettyJsonPrintPolicy<TCHAR>
        >::Create(&CandidateJson);

    if (!FJsonSerializer::Serialize(
        Root,
        Writer
    ))
    {
        return Fail(
            EStatus::SerializationFailed,
            TEXT("Failed to generate JSON document.")
        );
    }

    if (CandidateJson.IsEmpty())
    {
        return Fail(
            EStatus::SerializationFailed,
            TEXT("Generated JSON document is empty.")
        );
    }

    // -------------------------------------------------
    // UTF-8 DOCUMENT SIZE
    // -------------------------------------------------

    const FTCHARToUTF8 Utf8(
        *CandidateJson,
        CandidateJson.Len()
    );

    const int64 JsonSizeBytes =
        static_cast<int64>(Utf8.Length());

    if (JsonSizeBytes >
        FSchema::MaxJsonSizeBytes)
    {
        return Fail(
            EStatus::LimitExceeded,
            TEXT("Maximum UTF-8 JSON document size exceeded."),
            TEXT("$")
        );
    }

    // -------------------------------------------------
    // FINAL RESULT
    // -------------------------------------------------

    FResult Result = FResult::MakeSuccess(
        Design.GetNodeCount(),
        Design.GetConnectionCount(),
        JsonSizeBytes,
        Report
    );

    if (!Result.IsSuccess())
    {
        return Result;
    }

    // Publish only after every operation succeeds.
    OutJson = MoveTemp(CandidateJson);

    return Result;
}

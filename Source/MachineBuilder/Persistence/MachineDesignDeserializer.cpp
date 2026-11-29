#include "Persistence/MachineDesignDeserializer.h"

#include "Persistence/MachineDesignJsonDocumentGuard.h"
#include "Persistence/MachineDesignJsonFieldReader.h"
#include "Persistence/MachineDesignJsonSchema.h"
#include "Persistence/MachineDesignRestoration.h"

#include "Design/MachineDesign.h"
#include "Catalogue/MachinePartRegistry.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace MachineDesignDeserialization
{
    using FSchema = FMachineDesignJsonSchema;
    using FReader = FMachineDesignJsonFieldReader;
    using FResult = FMachineDesignPersistenceResult;
    using FData = FMachineDesignRestorationData;
    using EStatus = EMachineDesignPersistenceStatus;

    // =================================================
    // ERROR HANDLING
    // =================================================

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
    // DOCUMENT HEADER
    // =================================================

    static FResult ReadDocumentHeader(
        const FJsonObject& Root,
        TSharedPtr<FJsonObject>& OutDesignObject
    )
    {
        FReader Reader;

        FString FormatIdentifier;

        if (!Reader.ReadString(
            Root,
            FSchema::Format,
            TEXT("$"),
            128,
            FormatIdentifier))
        {
            return Reader.GetResult();
        }

        if (!FormatIdentifier.Equals(
            FSchema::FormatIdentifier,
            ESearchCase::CaseSensitive))
        {
            return Fail(
                EStatus::InvalidFormat,
                TEXT("Unknown machine design document format."),
                TEXT("$.format")
            );
        }

        int32 DocumentVersion = 0;

        if (!Reader.ReadInt32(
            Root,
            FSchema::SchemaVersion,
            TEXT("$"),
            MIN_int32,
            MAX_int32,
            DocumentVersion))
        {
            return Reader.GetResult();
        }

        if (!FSchema::IsSupportedSchemaVersion(
            DocumentVersion))
        {
            return Fail(
                EStatus::UnsupportedSchemaVersion,
                FString::Printf(
                    TEXT("Unsupported document schema version: %d."),
                    DocumentVersion
                ),
                TEXT("$.schemaVersion")
            );
        }

        if (!Reader.ReadObject(
            Root,
            FSchema::Design,
            TEXT("$"),
            OutDesignObject))
        {
            return Reader.GetResult();
        }

        return Reader.GetResult();
    }

    // =================================================
    // DESIGN METADATA
    // =================================================

    static FResult ReadDesignMetadata(
        const FJsonObject& Object,
        FData& OutData
    )
    {
        FReader Reader;

        const FString Path =
            TEXT("$.design");

        FData Candidate;

        // Read the model schema before interpreting
        // any version-dependent design fields.

        if (!Reader.ReadInt32(
            Object,
            FSchema::SchemaVersion,
            Path,
            MIN_int32,
            MAX_int32,
            Candidate.SchemaVersion))
        {
            return Reader.GetResult();
        }

        if (Candidate.SchemaVersion !=
            FMachineDesign::CurrentSchemaVersion)
        {
            return Fail(
                EStatus::UnsupportedSchemaVersion,
                FString::Printf(
                    TEXT("Unsupported design schema version: %d."),
                    Candidate.SchemaVersion
                ),
                TEXT("$.design.schemaVersion")
            );
        }

        if (!Reader.ReadGuid(
                Object,
                FSchema::MachineDesignId,
                Path,
                Candidate.Identity.MachineDesignID) ||

            !Reader.ReadGuid(
                Object,
                FSchema::RevisionId,
                Path,
                Candidate.Identity.RevisionID) ||

            !Reader.ReadNullableGuid(
                Object,
                FSchema::ParentRevisionId,
                Path,
                Candidate.ParentRevisionID) ||

            !Reader.ReadString(
                Object,
                FSchema::DisplayName,
                Path,
                FSchema::MaxDisplayNameLength,
                Candidate.DisplayName) ||

            !Reader.ReadString(
                Object,
                FSchema::Description,
                Path,
                FSchema::MaxDescriptionLength,
                Candidate.Description))
        {
            return Reader.GetResult();
        }

        // Reject invalid metadata before reading
        // the complete design topology.

        if (!Candidate.Identity.IsValid())
        {
            return Fail(
                EStatus::InvalidDesign,
                TEXT("Machine design identity is invalid."),
                Path
            );
        }

        if (Candidate.ParentRevisionID.IsValid() &&
            Candidate.ParentRevisionID ==
                Candidate.Identity.RevisionID)
        {
            return Fail(
                EStatus::InvalidDesign,
                TEXT("A revision cannot be its own parent."),
                TEXT("$.design.parentRevisionId")
            );
        }

        if (Candidate.DisplayName
            .TrimStartAndEnd().IsEmpty())
        {
            return Fail(
                EStatus::InvalidDesign,
                TEXT("Design display name must not be empty."),
                TEXT("$.design.displayName")
            );
        }

        // Validation must not trim, replace or
        // otherwise modify the original metadata.

        OutData = MoveTemp(Candidate);

        return Reader.GetResult();
    }

    // =================================================
    // ARRAY ELEMENT OBJECT
    // =================================================

    static FResult ReadArrayElementObject(
        const TSharedPtr<FJsonValue>& Value,
        const FString& Path,
        TSharedPtr<FJsonObject>& OutObject
    )
    {
        if (!Value.IsValid() ||
            Value->Type != EJson::Object)
        {
            return Fail(
                EStatus::InvalidFieldType,
                TEXT("Expected a JSON object in array."),
                Path
            );
        }

        const TSharedPtr<FJsonObject> Candidate =
            Value->AsObject();

        if (!Candidate.IsValid())
        {
            return Fail(
                EStatus::InvalidFieldValue,
                TEXT("Array element contains an invalid object."),
                Path
            );
        }

        OutObject = Candidate;

        FResult Result;

        Result.Status = EStatus::Success;

        return Result;
    }

    // =================================================
    // SINGLE NODE
    // =================================================

    static FResult ReadNode(
        const FJsonObject& Object,
        const FString& Path,
        FMachineDesignNode& OutNode
    )
    {
        FReader Reader;

        FMachineDesignNode Candidate;

        if (!Reader.ReadGuid(
                Object,
                FSchema::NodeId,
                Path,
                Candidate.DesignNodeID) ||

            !Reader.ReadDefinitionIdentity(
                Object,
                FSchema::Definition,
                Path,
                Candidate.DefinitionIdentity) ||

            !Reader.ReadTransform(
                Object,
                FSchema::Transform,
                Path,
                Candidate.RelativeTransform))
        {
            return Reader.GetResult();
        }

        OutNode = MoveTemp(Candidate);

        return Reader.GetResult();
    }

    // =================================================
    // ALL NODES
    // =================================================

    static FResult ReadNodes(
        const FJsonObject& Object,
        TArray<FMachineDesignNode>& OutNodes
    )
    {
        FReader Reader;

        TArray<TSharedPtr<FJsonValue>> Values;

        if (!Reader.ReadArray(
            Object,
            FSchema::Nodes,
            TEXT("$.design"),
            FSchema::MaxNodeCount,
            Values))
        {
            return Reader.GetResult();
        }

        TArray<FMachineDesignNode> Candidate;

        Candidate.Reserve(Values.Num());

        for (int32 Index = 0;
             Index < Values.Num();
             ++Index)
        {
            const FString Path =
                FString::Printf(
                    TEXT("$.design.nodes[%d]"),
                    Index
                );

            TSharedPtr<FJsonObject> NodeObject;

            const FResult ObjectResult =
                ReadArrayElementObject(
                    Values[Index],
                    Path,
                    NodeObject
                );

            if (!ObjectResult.IsSuccess())
            {
                return ObjectResult;
            }

            FMachineDesignNode Node;

            const FResult NodeResult =
                ReadNode(
                    *NodeObject,
                    Path,
                    Node
                );

            if (!NodeResult.IsSuccess())
            {
                return NodeResult;
            }

            Candidate.Add(MoveTemp(Node));
        }

        // Preserve original document ordering.

        OutNodes = MoveTemp(Candidate);

        return Reader.GetResult();
    }

    // =================================================
    // SINGLE CONNECTION
    // =================================================

    static FResult ReadConnection(
        const FJsonObject& Object,
        const FString& Path,
        FMachineDesignConnection& OutConnection
    )
    {
        FReader Reader;

        FMachineDesignConnection Candidate;

        if (!Reader.ReadGuid(
                Object,
                FSchema::ConnectionId,
                Path,
                Candidate.DesignConnectionID) ||

            !Reader.ReadGuid(
                Object,
                FSchema::NodeA,
                Path,
                Candidate.NodeA) ||

            !Reader.ReadSocketName(
                Object,
                FSchema::SocketA,
                Path,
                Candidate.SocketA) ||

            !Reader.ReadGuid(
                Object,
                FSchema::NodeB,
                Path,
                Candidate.NodeB) ||

            !Reader.ReadSocketName(
                Object,
                FSchema::SocketB,
                Path,
                Candidate.SocketB) ||

            !Reader.ReadConnectionType(
                Object,
                FSchema::ConnectionType,
                Path,
                Candidate.ConnectionType))
        {
            return Reader.GetResult();
        }

        OutConnection = MoveTemp(Candidate);

        return Reader.GetResult();
    }

    // =================================================
    // ALL CONNECTIONS
    // =================================================

    static FResult ReadConnections(
        const FJsonObject& Object,
        TArray<FMachineDesignConnection>& OutConnections
    )
    {
        FReader Reader;

        TArray<TSharedPtr<FJsonValue>> Values;

        if (!Reader.ReadArray(
            Object,
            FSchema::Connections,
            TEXT("$.design"),
            FSchema::MaxConnectionCount,
            Values))
        {
            return Reader.GetResult();
        }

        TArray<FMachineDesignConnection> Candidate;

        Candidate.Reserve(Values.Num());

        for (int32 Index = 0;
             Index < Values.Num();
             ++Index)
        {
            const FString Path =
                FString::Printf(
                    TEXT("$.design.connections[%d]"),
                    Index
                );

            TSharedPtr<FJsonObject> ConnectionObject;

            const FResult ObjectResult =
                ReadArrayElementObject(
                    Values[Index],
                    Path,
                    ConnectionObject
                );

            if (!ObjectResult.IsSuccess())
            {
                return ObjectResult;
            }

            FMachineDesignConnection Connection;

            const FResult ConnectionResult =
                ReadConnection(
                    *ConnectionObject,
                    Path,
                    Connection
                );

            if (!ConnectionResult.IsSuccess())
            {
                return ConnectionResult;
            }

            Candidate.Add(MoveTemp(Connection));
        }

        OutConnections = MoveTemp(Candidate);

        return Reader.GetResult();
    }
}

// =====================================================
// PUBLIC DESERIALIZATION API
// =====================================================

FMachineDesignPersistenceResult
FMachineDesignDeserializer::Deserialize(
    const FString& Json,
    const FMachinePartRegistry& Registry,
    FMachineDesign& OutDesign
)
{
    using namespace MachineDesignDeserialization;

    // =================================================
    // EXECUTION REQUIREMENTS
    // =================================================

    if (!IsInGameThread())
    {
        return Fail(
            EStatus::InvalidExecutionThread,
            TEXT("Deserialization requires the game thread.")
        );
    }

    // =================================================
    // DOCUMENT GUARD
    // =================================================

    const FResult GuardResult =
        FMachineDesignJsonDocumentGuard::Validate(
            Json
        );

    if (!GuardResult.IsSuccess())
    {
        return GuardResult;
    }

    // =================================================
    // UNREAL JSON PARSER
    // =================================================

    TSharedPtr<FJsonObject> Root;

    const TSharedRef<TJsonReader<>> JsonReader =
        TJsonReaderFactory<>::Create(Json);

    if (!FJsonSerializer::Deserialize(
            JsonReader,
            Root) ||
        !Root.IsValid())
    {
        return Fail(
            EStatus::InvalidJson,
            TEXT("Unreal JSON parser could not read the document."),
            TEXT("$")
        );
    }

    // =================================================
    // DOCUMENT HEADER
    // =================================================

    TSharedPtr<FJsonObject> DesignObject;

    const FResult HeaderResult =
        ReadDocumentHeader(
            *Root,
            DesignObject
        );

    if (!HeaderResult.IsSuccess())
    {
        return HeaderResult;
    }

    // =================================================
    // DESIGN METADATA
    // =================================================

    FData Data;

    const FResult MetadataResult =
        ReadDesignMetadata(
            *DesignObject,
            Data
        );

    if (!MetadataResult.IsSuccess())
    {
        return MetadataResult;
    }

    // =================================================
    // DESIGN NODES
    // =================================================

    const FResult NodeResult =
        ReadNodes(
            *DesignObject,
            Data.Nodes
        );

    if (!NodeResult.IsSuccess())
    {
        return NodeResult;
    }

    // =================================================
    // DESIGN CONNECTIONS
    // =================================================

    const FResult ConnectionResult =
        ReadConnections(
            *DesignObject,
            Data.Connections
        );

    if (!ConnectionResult.IsSuccess())
    {
        return ConnectionResult;
    }

    // Release the JSON object tree before restoring
    // and validating the complete machine design.

    DesignObject.Reset();
    Root.Reset();

    // =================================================
    // CONTROLLED DESIGN RESTORATION
    // =================================================

    FMachineDesign Candidate;

    FResult Result =
        FMachineDesignRestoration::Restore(
            Data,
            Registry,
            Candidate
        );

    if (!Result.IsSuccess())
    {
        return Result;
    }

    // Missing definitions are preserved.
    // Restoration warnings remain in the result.

    Result.JsonSizeBytes =
        GuardResult.JsonSizeBytes;

    // =================================================
    // ATOMIC OUTPUT PUBLICATION
    // =================================================

    OutDesign = MoveTemp(Candidate);

    return Result;
}
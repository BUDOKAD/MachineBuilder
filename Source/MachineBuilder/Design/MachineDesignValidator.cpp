
#include "Design/MachineDesignValidator.h"
#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"

#define LOCTEXT_NAMESPACE "MachineDesignValidator"

FMachineDesignValidationReport
FMachineDesignValidator::Validate(
    const FMachineDesign& Design,
    const FMachinePartRegistry& Registry
)
{
    FMachineDesignValidationReport Report =
        ValidateMetadata(Design);

    Report.Append(
        ValidateTopology(
            Design.GetNodes(),
            Design.GetConnections(),
            Registry
        )
    );

    return Report;
}

FMachineDesignValidationReport
FMachineDesignValidator::ValidateMetadata(
    const FMachineDesign& Design
)
{
    FMachineDesignValidationReport Report;

    using Severity = EMachineDesignValidationSeverity;
    using Code = EMachineDesignValidationCode;

    if (!Design.HasValidIdentity())
    {
        Report.AddIssue(
            Severity::Error,
            Code::InvalidDesignIdentity,
            LOCTEXT(
                "InvalidDesignIdentity",
                "The machine design identity is invalid."
            )
        );
    }

    if (Design.GetSchemaVersion() !=
        FMachineDesign::CurrentSchemaVersion)
    {
        Report.AddIssue(
            Severity::Error,
            Code::UnsupportedSchemaVersion,
            LOCTEXT(
                "UnsupportedSchemaVersion",
                "The machine design schema version is unsupported."
            )
        );
    }

    if (Design.GetParentRevisionID().IsValid() &&
        Design.GetParentRevisionID() ==
        Design.GetIdentity().RevisionID)
    {
        Report.AddIssue(
            Severity::Error,
            Code::InvalidParentRevision,
            LOCTEXT(
                "InvalidParentRevision",
                "A revision cannot be its own parent."
            )
        );
    }

    if (Design.GetDisplayName().TrimStartAndEnd().IsEmpty())
    {
        Report.AddIssue(
            Severity::Error,
            Code::InvalidDisplayName,
            LOCTEXT(
                "InvalidDisplayName",
                "The machine design name cannot be empty."
            )
        );
    }

    return Report;
}

bool FMachineDesignValidator::IsValidNodeTransform(
    const FTransform& Transform
)
{
    if (Transform.ContainsNaN())
    {
        return false;
    }

    if (!Transform.IsRotationNormalized())
    {
        return false;
    }

    const FVector Scale = Transform.GetScale3D();

    return Scale.X > 0.0 &&
           Scale.Y > 0.0 &&
           Scale.Z > 0.0;
}

bool FMachineDesignValidator::IsValidConnectionType(
    EConnectionType ConnectionType
)
{
    switch (ConnectionType)
    {
        case EConnectionType::Structural:
        case EConnectionType::Fixed:
        case EConnectionType::Revolute:
        case EConnectionType::Prismatic:
        case EConnectionType::BallSocket:
        case EConnectionType::Electrical:
        case EConnectionType::Data:
            return true;

        default:
            return false;
    }
}

FMachineDesignValidationReport
FMachineDesignValidator::ValidateTopology(
    const TArray<FMachineDesignNode>& Nodes,
    const TArray<FMachineDesignConnection>& Connections,
    const FMachinePartRegistry& Registry
)
{
    FMachineDesignValidationReport Report;

    using Severity = EMachineDesignValidationSeverity;
    using Code = EMachineDesignValidationCode;

    if (Nodes.IsEmpty() && Connections.IsEmpty())
    {
        Report.AddIssue(
            Severity::Info,
            Code::EmptyDesign,
            LOCTEXT(
                "EmptyDesign",
                "The machine design contains no parts."
            )
        );
    }

    TMap<FGuid, const FMachineDesignNode*> NodeLookup;

    TMap<FGuid, const UMachinePartDefinition*>
        DefinitionLookup;

    TSet<FGuid> ConnectionIDs;

    TMap<FGuid, TSet<FName>> OccupiedSockets;

    // Validate nodes and resolve part definitions.

    for (const FMachineDesignNode& Node : Nodes)
    {
        if (!Node.DesignNodeID.IsValid())
        {
            Report.AddIssue(
                Severity::Error,
                Code::InvalidNodeID,
                LOCTEXT(
                    "InvalidNodeID",
                    "A design node has an invalid identifier."
                ),
                Node.DesignNodeID
            );

            continue;
        }

        if (NodeLookup.Contains(Node.DesignNodeID))
        {
            Report.AddIssue(
                Severity::Error,
                Code::DuplicateNodeID,
                LOCTEXT(
                    "DuplicateNodeID",
                    "Multiple nodes share the same identifier."
                ),
                Node.DesignNodeID
            );

            continue;
        }

        NodeLookup.Add(Node.DesignNodeID, &Node);

        if (!IsValidNodeTransform(Node.RelativeTransform))
        {
            Report.AddIssue(
                Severity::Error,
                Code::InvalidNodeTransform,
                LOCTEXT(
                    "InvalidNodeTransform",
                    "The design node transform is invalid."
                ),
                Node.DesignNodeID
            );
        }

        if (!Node.DefinitionIdentity.IsValid())
        {
            Report.AddIssue(
                Severity::Error,
                Code::InvalidDefinitionIdentity,
                LOCTEXT(
                    "InvalidDefinitionIdentity",
                    "The node has an invalid part definition identity."
                ),
                Node.DesignNodeID
            );

            continue;
        }

        const UMachinePartDefinition* Definition =
            Registry.FindDefinition(
                Node.DefinitionIdentity
            );

        if (Definition == nullptr)
        {
            Report.AddIssue(
                Severity::Warning,
                Code::MissingPartDefinition,
                LOCTEXT(
                    "MissingPartDefinition",
                    "The requested part definition is unavailable."
                ),
                Node.DesignNodeID
            );

            continue;
        }

        FString DefinitionError;

        if (!Definition->ValidateDefinition(DefinitionError))
        {
            Report.AddIssue(
                Severity::Error,
                Code::InvalidPartDefinition,
                FText::Format(
                    LOCTEXT(
                        "InvalidPartDefinition",
                        "The part definition is invalid: {0}"
                    ),
                    FText::FromString(DefinitionError)
                ),
                Node.DesignNodeID
            );

            continue;
        }

        DefinitionLookup.Add(
            Node.DesignNodeID,
            Definition
        );
    }

    // Validate connections.

    for (const FMachineDesignConnection& Connection :
         Connections)
    {
        const FGuid& ConnectionID =
            Connection.DesignConnectionID;

        if (!ConnectionID.IsValid())
        {
            Report.AddIssue(
                Severity::Error,
                Code::InvalidConnectionID,
                LOCTEXT(
                    "InvalidConnectionID",
                    "A connection has an invalid identifier."
                ),
                FGuid(),
                ConnectionID
            );

            continue;
        }

        if (ConnectionIDs.Contains(ConnectionID))
        {
            Report.AddIssue(
                Severity::Error,
                Code::DuplicateConnectionID,
                LOCTEXT(
                    "DuplicateConnectionID",
                    "Multiple connections share the same identifier."
                ),
                FGuid(),
                ConnectionID
            );

            continue;
        }

        ConnectionIDs.Add(ConnectionID);

        if (!IsValidConnectionType(Connection.ConnectionType))
        {
            Report.AddIssue(
                Severity::Error,
                Code::InvalidConnectionType,
                LOCTEXT(
                    "InvalidConnectionType",
                    "The connection type is invalid."
                ),
                FGuid(),
                ConnectionID
            );

            continue;
        }

        if (!NodeLookup.Contains(Connection.NodeA) ||
            !NodeLookup.Contains(Connection.NodeB))
        {
            Report.AddIssue(
                Severity::Error,
                Code::MissingConnectionNode,
                LOCTEXT(
                    "MissingConnectionNode",
                    "The connection references a missing node."
                ),
                FGuid(),
                ConnectionID
            );

            continue;
        }

        if (Connection.NodeA == Connection.NodeB)
        {
            Report.AddIssue(
                Severity::Error,
                Code::SelfConnection,
                LOCTEXT(
                    "SelfConnection",
                    "A node cannot be connected to itself."
                ),
                Connection.NodeA,
                ConnectionID
            );

            continue;
        }

        if (Connection.SocketA.IsNone() ||
            Connection.SocketB.IsNone())
        {
            Report.AddIssue(
                Severity::Error,
                Code::InvalidSocketName,
                LOCTEXT(
                    "InvalidSocketName",
                    "A connection has an empty socket name."
                ),
                FGuid(),
                ConnectionID
            );

            continue;
        }

        bool bConnectionValid = true;

        auto ValidateEndpoint =
            [&](const FGuid& NodeID, FName SocketName)
        {
            const UMachinePartDefinition* const* Found =
                DefinitionLookup.Find(NodeID);

            if (Found != nullptr)
            {
                FMachineAttachmentPoint AttachmentPoint;

                if (!(*Found)->FindAttachmentPoint(
                    SocketName,
                    AttachmentPoint))
                {
                    Report.AddIssue(
                        Severity::Error,
                        Code::MissingAttachmentPoint,
                        LOCTEXT(
                            "MissingAttachmentPoint",
                            "The requested attachment point does not exist."
                        ),
                        NodeID,
                        ConnectionID,
                        SocketName
                    );

                    bConnectionValid = false;
                }
                else if (
                    AttachmentPoint.ConnectionType !=
                    Connection.ConnectionType)
                {
                    Report.AddIssue(
                        Severity::Error,
                        Code::IncompatibleConnectionType,
                        LOCTEXT(
                            "IncompatibleConnectionType",
                            "The attachment point has an incompatible connection type."
                        ),
                        NodeID,
                        ConnectionID,
                        SocketName
                    );

                    bConnectionValid = false;
                }
            }

            const TSet<FName>* ExistingSockets =
                OccupiedSockets.Find(NodeID);

            if (ExistingSockets != nullptr &&
                ExistingSockets->Contains(SocketName))
            {
                Report.AddIssue(
                    Severity::Error,
                    Code::OccupiedAttachmentPoint,
                    LOCTEXT(
                        "OccupiedAttachmentPoint",
                        "The attachment point is already connected."
                    ),
                    NodeID,
                    ConnectionID,
                    SocketName
                );

                bConnectionValid = false;
            }
        };

        ValidateEndpoint(
            Connection.NodeA,
            Connection.SocketA
        );

        ValidateEndpoint(
            Connection.NodeB,
            Connection.SocketB
        );

        if (bConnectionValid)
        {
            OccupiedSockets.FindOrAdd(
                Connection.NodeA
            ).Add(Connection.SocketA);

            OccupiedSockets.FindOrAdd(
                Connection.NodeB
            ).Add(Connection.SocketB);
        }
    }

    return Report;
}

#undef LOCTEXT_NAMESPACE


#include "Graph/MachineGraphComponent.h"

bool UMachineGraphComponent::AddNodeWithID(
    const UMachinePartDefinition* Definition,
    const FTransform& RelativeTransform,
    const FGuid& RequestedNodeID,
    FString& OutError
)
{
    OutError.Reset();

    if (!IsInGameThread())
    {
        OutError =
            TEXT("Graph reconstruction requires the game thread.");

        return false;
    }

    if (!RequestedNodeID.IsValid())
    {
        OutError =
            TEXT("Requested node identifier is invalid.");

        return false;
    }

    if (FindNode(RequestedNodeID) != nullptr)
    {
        OutError =
            TEXT("Requested node identifier already exists.");

        return false;
    }

    if (!IsValid(Definition))
    {
        OutError =
            TEXT("Part definition is invalid.");

        return false;
    }

    if (!Definition->ValidateDefinition(OutError))
    {
        return false;
    }

    if (!Definition->ValidateIdentity(OutError))
    {
        return false;
    }

    if (RelativeTransform.ContainsNaN() ||
        !RelativeTransform.IsRotationNormalized())
    {
        OutError =
            TEXT("Relative transform is invalid.");

        return false;
    }

    const FVector Scale =
        RelativeTransform.GetScale3D();

    if (Scale.X <= 0.0 ||
        Scale.Y <= 0.0 ||
        Scale.Z <= 0.0)
    {
        OutError =
            TEXT("Relative transform scale must be positive.");

        return false;
    }

    const FPrimaryAssetId PrimaryID =
        Definition->GetPrimaryAssetId();

    if (!PrimaryID.IsValid())
    {
        OutError =
            TEXT("Part definition has an invalid Primary Asset ID.");

        return false;
    }

    FMachineNode NewNode;

    NewNode.NodeID = RequestedNodeID;

    NewNode.PartDefinitionID = PrimaryID;

    NewNode.DefinitionIdentity =
        Definition->GetDefinitionIdentity();

    NewNode.RelativeTransform =
        RelativeTransform;

    NewNode.Sockets.Reserve(
        Definition->AttachmentPoints.Num()
    );

    for (const FMachineAttachmentPoint& Point :
         Definition->AttachmentPoints)
    {
        FMachineSocketSnapshot Snapshot;

        Snapshot.SocketName =
            Point.SocketName;

        Snapshot.ConnectionType =
            Point.ConnectionType;

        Snapshot.LocalTransform =
            Point.LocalTransform;

        Snapshot.SnapRadius =
            Point.SnapRadius;

        NewNode.Sockets.Add(MoveTemp(Snapshot));
    }

    Nodes.Add(MoveTemp(NewNode));

    return true;
}

bool UMachineGraphComponent::AddEdgeWithID(
    FGuid NodeA,
    FName SocketA,
    FGuid NodeB,
    FName SocketB,
    EConnectionType ConnectionType,
    const FGuid& RequestedConnectionID,
    FString& OutError
)
{
    OutError.Reset();

    if (!IsInGameThread())
    {
        OutError =
            TEXT("Graph reconstruction requires the game thread.");

        return false;
    }

    if (!RequestedConnectionID.IsValid())
    {
        OutError =
            TEXT("Requested connection identifier is invalid.");

        return false;
    }

    if (FindEdge(RequestedConnectionID) != nullptr)
    {
        OutError =
            TEXT("Requested connection identifier already exists.");

        return false;
    }

    switch (ConnectionType)
    {
        case EConnectionType::Structural:
        case EConnectionType::Fixed:
        case EConnectionType::Revolute:
        case EConnectionType::Prismatic:
        case EConnectionType::BallSocket:
        case EConnectionType::Electrical:
        case EConnectionType::Data:
            break;

        default:
        {
            OutError =
                TEXT("Connection type is invalid.");

            return false;
        }
    }

    if (!NodeA.IsValid() ||
        !NodeB.IsValid() ||
        NodeA == NodeB)
    {
        OutError =
            TEXT("Connection endpoints are invalid.");

        return false;
    }

    const FMachineNode* A = FindNode(NodeA);
    const FMachineNode* B = FindNode(NodeB);

    if (A == nullptr || B == nullptr)
    {
        OutError =
            TEXT("One or both nodes do not exist.");

        return false;
    }

    if (SocketA.IsNone() || SocketB.IsNone())
    {
        OutError =
            TEXT("Socket names cannot be None.");

        return false;
    }

    const FMachineSocketSnapshot* AData =
        FindSocket(*A, SocketA);

    const FMachineSocketSnapshot* BData =
        FindSocket(*B, SocketB);

    if (AData == nullptr || BData == nullptr)
    {
        OutError =
            TEXT("One or both sockets do not exist.");

        return false;
    }

    if (AData->ConnectionType != ConnectionType ||
        BData->ConnectionType != ConnectionType)
    {
        OutError =
            TEXT("Socket connection types do not match.");

        return false;
    }

    if (IsSocketOccupied(NodeA, SocketA) ||
        IsSocketOccupied(NodeB, SocketB))
    {
        OutError =
            TEXT("One or both sockets are already occupied.");

        return false;
    }

    FMachineEdge NewEdge;

    NewEdge.ConnectionID =
        RequestedConnectionID;

    NewEdge.NodeA = NodeA;
    NewEdge.NodeB = NodeB;

    NewEdge.SocketA = SocketA;
    NewEdge.SocketB = SocketB;

    NewEdge.ConnectionType =
        ConnectionType;

    Edges.Add(MoveTemp(NewEdge));

    return true;
}

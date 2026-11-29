
#include "MachineGraphComponent.h"

UMachineGraphComponent::UMachineGraphComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

bool UMachineGraphComponent::AddNode(
    const UMachinePartDefinition* Definition,
    const FTransform& RelativeTransform,
    FGuid& OutNodeID,
    FString& OutError)
{
    OutNodeID = FGuid();
    OutError.Reset();

    if (!IsValid(Definition))
    {
        OutError = TEXT("Part definition is invalid.");
        return false;
    }

    if (!Definition->ValidateDefinition(OutError))
    {
        return false;
    }

    if (RelativeTransform.ContainsNaN())
    {
        OutError = TEXT("Relative transform contains invalid values.");
        return false;
    }

    const FPrimaryAssetId DefinitionID =
        Definition->GetPrimaryAssetId();

    if (!DefinitionID.IsValid())
    {
        OutError = TEXT("Part definition has an invalid Primary Asset ID.");
        return false;
    }

    FMachineNode NewNode;

    NewNode.NodeID = FGuid::NewGuid();
    NewNode.PartDefinitionID = DefinitionID;
    NewNode.DefinitionIdentity = Definition->GetDefinitionIdentity();
    NewNode.RelativeTransform = RelativeTransform;

    for (const FMachineAttachmentPoint& Point : Definition->AttachmentPoints)
    {
        FMachineSocketSnapshot Snapshot;

        Snapshot.SocketName = Point.SocketName;
        Snapshot.ConnectionType = Point.ConnectionType;
        Snapshot.LocalTransform = Point.LocalTransform;
        Snapshot.SnapRadius = Point.SnapRadius;

        NewNode.Sockets.Add(Snapshot);
    }

    OutNodeID = NewNode.NodeID;

    Nodes.Add(MoveTemp(NewNode));

    return true;
}

bool UMachineGraphComponent::RemoveNode(
    const FGuid& NodeID,
    FString& OutError)
{
    OutError.Reset();

    const int32 NodeIndex = Nodes.IndexOfByPredicate(
        [NodeID](const FMachineNode& Node)
        {
            return Node.NodeID == NodeID;
        }
    );

    if (NodeIndex == INDEX_NONE)
    {
        OutError = TEXT("Node was not found.");
        return false;
    }

    Edges.RemoveAll(
        [NodeID](const FMachineEdge& Edge)
        {
            return Edge.NodeA == NodeID || Edge.NodeB == NodeID;
        }
    );

    Nodes.RemoveAt(NodeIndex);

    return true;
}

bool UMachineGraphComponent::AddEdge(
    FGuid NodeA,
    FName SocketA,
    FGuid NodeB,
    FName SocketB,
    EConnectionType ConnectionType,
    FGuid& OutConnectionID,
    FString& OutError)
{
    OutConnectionID = FGuid();
    OutError.Reset();

    if (NodeA == NodeB)
    {
        OutError = TEXT("A node cannot connect to itself.");
        return false;
    }

    const FMachineNode* A = FindNode(NodeA);
    const FMachineNode* B = FindNode(NodeB);

    if (A == nullptr || B == nullptr)
    {
        OutError = TEXT("One or both nodes do not exist.");
        return false;
    }

    if (SocketA.IsNone() || SocketB.IsNone())
    {
        OutError = TEXT("Socket names cannot be None.");
        return false;
    }

    const FMachineSocketSnapshot* AData = FindSocket(*A, SocketA);
    const FMachineSocketSnapshot* BData = FindSocket(*B, SocketB);

    if (AData == nullptr || BData == nullptr)
    {
        OutError = TEXT("One or both sockets do not exist.");
        return false;
    }

    if (AData->ConnectionType != ConnectionType ||
        BData->ConnectionType != ConnectionType)
    {
        OutError = TEXT("Socket connection types do not match.");
        return false;
    }

    if (IsSocketOccupied(NodeA, SocketA) ||
        IsSocketOccupied(NodeB, SocketB))
    {
        OutError = TEXT("One or both sockets are already occupied.");
        return false;
    }

    FMachineEdge NewEdge;

    NewEdge.ConnectionID = FGuid::NewGuid();
    NewEdge.NodeA = NodeA;
    NewEdge.NodeB = NodeB;
    NewEdge.SocketA = SocketA;
    NewEdge.SocketB = SocketB;
    NewEdge.ConnectionType = ConnectionType;

    OutConnectionID = NewEdge.ConnectionID;

    Edges.Add(MoveTemp(NewEdge));

    return true;
}

bool UMachineGraphComponent::RemoveEdge(
    const FGuid& ConnectionID,
    FString& OutError)
{
    OutError.Reset();

    const int32 EdgeIndex = Edges.IndexOfByPredicate(
        [ConnectionID](const FMachineEdge& Edge)
        {
            return Edge.ConnectionID == ConnectionID;
        }
    );

    if (EdgeIndex == INDEX_NONE)
    {
        OutError = TEXT("Connection was not found.");
        return false;
    }

    Edges.RemoveAt(EdgeIndex);

    return true;
}

const FMachineNode* UMachineGraphComponent::FindNode(
    const FGuid& NodeID) const
{
    return Nodes.FindByPredicate(
        [NodeID](const FMachineNode& Node)
        {
            return Node.NodeID == NodeID;
        }
    );
}

const FMachineEdge* UMachineGraphComponent::FindEdge(
    const FGuid& ConnectionID) const
{
    return Edges.FindByPredicate(
        [ConnectionID](const FMachineEdge& Edge)
        {
            return Edge.ConnectionID == ConnectionID;
        }
    );
}

const TArray<FMachineNode>& UMachineGraphComponent::GetNodes() const
{
    return Nodes;
}

const TArray<FMachineEdge>& UMachineGraphComponent::GetEdges() const
{
    return Edges;
}

int32 UMachineGraphComponent::GetNodeCount() const
{
    return Nodes.Num();
}

int32 UMachineGraphComponent::GetEdgeCount() const
{
    return Edges.Num();
}

const FMachineSocketSnapshot* UMachineGraphComponent::FindSocket(
    const FMachineNode& Node,
    FName SocketName) const
{
    return Node.Sockets.FindByPredicate(
        [SocketName](const FMachineSocketSnapshot& Socket)
        {
            return Socket.SocketName == SocketName;
        }
    );
}

bool UMachineGraphComponent::IsSocketOccupied(
    const FGuid& NodeID,
    FName SocketName) const
{
    for (const FMachineEdge& Edge : Edges)
    {
        if ((Edge.NodeA == NodeID && Edge.SocketA == SocketName) ||
            (Edge.NodeB == NodeID && Edge.SocketB == SocketName))
        {
            return true;
        }
    }

    return false;
}

TArray<TArray<FGuid>>
UMachineGraphComponent::GetConnectedComponents() const
{
    TArray<TArray<FGuid>> Components;
    TSet<FGuid> Visited;

    for (const FMachineNode& StartNode : Nodes)
    {
        if (Visited.Contains(StartNode.NodeID))
        {
            continue;
        }

        TArray<FGuid> Component;
        TArray<FGuid> Queue;

        Queue.Add(StartNode.NodeID);
        Visited.Add(StartNode.NodeID);

        int32 Head = 0;

        while (Head < Queue.Num())
        {
            const FGuid CurrentNode = Queue[Head++];

            Component.Add(CurrentNode);

            for (const FMachineEdge& Edge : Edges)
            {
                FGuid Neighbor;

                if (Edge.NodeA == CurrentNode)
                {
                    Neighbor = Edge.NodeB;
                }
                else if (Edge.NodeB == CurrentNode)
                {
                    Neighbor = Edge.NodeA;
                }
                else
                {
                    continue;
                }

                if (!Visited.Contains(Neighbor))
                {
                    Visited.Add(Neighbor);
                    Queue.Add(Neighbor);
                }
            }
        }

        Components.Add(MoveTemp(Component));
    }

    return Components;
}

bool UMachineGraphComponent::ValidateGraph(
    TArray<FString>& OutErrors) const
{
    OutErrors.Reset();

    TSet<FGuid> NodeIDs;
    TSet<FGuid> ConnectionIDs;
    TSet<FString> OccupiedSockets;

    // Validate nodes.
    for (const FMachineNode& Node : Nodes)
    {
        if (!Node.NodeID.IsValid())
        {
            OutErrors.Add(TEXT("A node has an invalid GUID."));
            continue;
        }

        if (NodeIDs.Contains(Node.NodeID))
        {
            OutErrors.Add(TEXT("Duplicate node GUID."));
        }

        NodeIDs.Add(Node.NodeID);

        if (!Node.PartDefinitionID.IsValid())
        {
            OutErrors.Add(TEXT("A node has an invalid part definition ID."));
        }

        TSet<FName> SocketNames;

        for (const FMachineSocketSnapshot& Socket : Node.Sockets)
        {
            if (Socket.SocketName.IsNone())
            {
                OutErrors.Add(TEXT("A node contains an unnamed socket."));
                continue;
            }

            if (SocketNames.Contains(Socket.SocketName))
            {
                OutErrors.Add(TEXT("A node contains duplicate socket names."));
            }

            SocketNames.Add(Socket.SocketName);
        }
    }

    // Validate connections.
    for (const FMachineEdge& Edge : Edges)
    {
        if (!Edge.ConnectionID.IsValid())
        {
            OutErrors.Add(TEXT("A connection has an invalid GUID."));
            continue;
        }

        if (ConnectionIDs.Contains(Edge.ConnectionID))
        {
            OutErrors.Add(TEXT("Duplicate connection GUID."));
        }

        ConnectionIDs.Add(Edge.ConnectionID);

        if (Edge.NodeA == Edge.NodeB)
        {
            OutErrors.Add(TEXT("A connection cannot link a node to itself."));
            continue;
        }

        const FMachineNode* A = FindNode(Edge.NodeA);
        const FMachineNode* B = FindNode(Edge.NodeB);

        if (A == nullptr || B == nullptr)
        {
            OutErrors.Add(TEXT("A connection references a missing node."));
            continue;
        }

        const FMachineSocketSnapshot* SocketA =
            FindSocket(*A, Edge.SocketA);

        const FMachineSocketSnapshot* SocketB =
            FindSocket(*B, Edge.SocketB);

        if (SocketA == nullptr || SocketB == nullptr)
        {
            OutErrors.Add(TEXT("A connection references a missing socket."));
            continue;
        }

        if (SocketA->ConnectionType != Edge.ConnectionType ||
            SocketB->ConnectionType != Edge.ConnectionType)
        {
            OutErrors.Add(TEXT("A connection has incompatible socket types."));
        }

        const FString KeyA =
            Edge.NodeA.ToString() + TEXT("|") + Edge.SocketA.ToString();

        const FString KeyB =
            Edge.NodeB.ToString() + TEXT("|") + Edge.SocketB.ToString();

        if (OccupiedSockets.Contains(KeyA))
        {
            OutErrors.Add(TEXT("A socket is used by multiple connections."));
        }
        else
        {
            OccupiedSockets.Add(KeyA);
        }

        if (OccupiedSockets.Contains(KeyB))
        {
            OutErrors.Add(TEXT("A socket is used by multiple connections."));
        }
        else
        {
            OccupiedSockets.Add(KeyB);
        }
    }

    return OutErrors.Num() == 0;
}

void UMachineGraphComponent::ClearGraph()
{
    Edges.Empty();
    Nodes.Empty();
}

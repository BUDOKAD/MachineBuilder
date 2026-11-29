
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MachineDataTypes.h"
#include "MachinePartDefinition.h"
#include "MachineGraphComponent.generated.h"

UCLASS(ClassGroup=(MachineBuilder), meta=(BlueprintSpawnableComponent))
class MACHINEBUILDER_API UMachineGraphComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UMachineGraphComponent();

    bool AddNode(
        const UMachinePartDefinition* Definition,
        const FTransform& RelativeTransform,
        FGuid& OutNodeID,
        FString& OutError
    );

    /**
     * Adds a node using an existing identifier.
     * Intended for topology reconstruction.
     */
    bool AddNodeWithID(
        const UMachinePartDefinition* Definition,
        const FTransform& RelativeTransform,
        const FGuid& RequestedNodeID,
        FString& OutError
    );

    bool RemoveNode(
        const FGuid& NodeID,
        FString& OutError
    );

    bool AddEdge(
        FGuid NodeA,
        FName SocketA,
        FGuid NodeB,
        FName SocketB,
        EConnectionType ConnectionType,
        FGuid& OutConnectionID,
        FString& OutError
    );

    /**
     * Adds an edge using an existing identifier.
     * Intended for topology reconstruction.
     */
    bool AddEdgeWithID(
        FGuid NodeA,
        FName SocketA,
        FGuid NodeB,
        FName SocketB,
        EConnectionType ConnectionType,
        const FGuid& RequestedConnectionID,
        FString& OutError
    );

    bool RemoveEdge(
        const FGuid& ConnectionID,
        FString& OutError
    );

    const FMachineNode* FindNode(
        const FGuid& NodeID
    ) const;

    const FMachineEdge* FindEdge(
        const FGuid& ConnectionID
    ) const;

    const TArray<FMachineNode>& GetNodes() const;

    const TArray<FMachineEdge>& GetEdges() const;

    int32 GetNodeCount() const;

    int32 GetEdgeCount() const;

    TArray<TArray<FGuid>>
    GetConnectedComponents() const;

    bool ValidateGraph(
        TArray<FString>& OutErrors
    ) const;

    void ClearGraph();

private:

    UPROPERTY()
    TArray<FMachineNode> Nodes;

    UPROPERTY()
    TArray<FMachineEdge> Edges;

    const FMachineSocketSnapshot* FindSocket(
        const FMachineNode& Node,
        FName SocketName
    ) const;

    bool IsSocketOccupied(
        const FGuid& NodeID,
        FName SocketName
    ) const;
};

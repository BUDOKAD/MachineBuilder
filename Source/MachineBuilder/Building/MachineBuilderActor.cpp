
#include "Building/MachineBuilderActor.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"

#include "Data/MachinePartDefinition.h"
#include "Graph/MachineGraphComponent.h"

AMachineBuilderActor::AMachineBuilderActor()
{
    PrimaryActorTick.bCanEverTick = false;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(
        TEXT("SceneRoot")
    );

    SetRootComponent(SceneRoot);

    MachineGraph = CreateDefaultSubobject<UMachineGraphComponent>(
        TEXT("MachineGraph")
    );
}

bool AMachineBuilderActor::AddPart(
    UMachinePartDefinition* Definition,
    FTransform WorldTransform,
    FGuid& OutNodeID,
    FString& OutError)
{
    OutNodeID.Invalidate();
    OutError.Reset();

    if (!IsValid(Definition))
    {
        OutError = TEXT("Part definition is invalid.");
        return false;
    }

    if (!IsValid(Definition->Mesh))
    {
        OutError = TEXT("Part definition has no valid static mesh.");
        return false;
    }

    if (!IsValid(MachineGraph))
    {
        OutError = TEXT("Machine graph component is invalid.");
        return false;
    }

    // Convert world transform into builder-relative transform.
    const FTransform RelativeTransform =
        WorldTransform.GetRelativeTransform(GetActorTransform());

    // Create graph node first.
    FGuid NewNodeID;

    if (!MachineGraph->AddNode(
        Definition,
        RelativeTransform,
        NewNodeID,
        OutError))
    {
        return false;
    }

    // Create visual representation.
    UStaticMeshComponent* Visual =
        NewObject<UStaticMeshComponent>(this);

    if (!IsValid(Visual))
    {
        FString RollbackError;
        MachineGraph->RemoveNode(NewNodeID, RollbackError);

        OutError = TEXT("Failed to create visual component.");
        return false;
    }

    Visual->SetMobility(EComponentMobility::Movable);
    Visual->SetStaticMesh(Definition->Mesh);

    Visual->SetupAttachment(SceneRoot);
    Visual->SetRelativeTransform(RelativeTransform);

    // Register the component as an instance component.
    AddInstanceComponent(Visual);
    Visual->RegisterComponent();

    // Store visual component using the graph node ID.
    PartVisuals.Add(NewNodeID, Visual);

    OutNodeID = NewNodeID;

    return true;
}

bool AMachineBuilderActor::RemovePart(
    const FGuid& NodeID,
    FString& OutError)
{
    OutError.Reset();

    if (!IsValid(MachineGraph))
    {
        OutError = TEXT("Machine graph component is invalid.");
        return false;
    }

    // Remove graph node and all connected edges.
    if (!MachineGraph->RemoveNode(NodeID, OutError))
    {
        return false;
    }

    // Remove visual representation.
    TObjectPtr<UStaticMeshComponent>* FoundVisual =
        PartVisuals.Find(NodeID);

    if (FoundVisual != nullptr)
    {
        UStaticMeshComponent* Visual = FoundVisual->Get();

        PartVisuals.Remove(NodeID);

        if (IsValid(Visual))
        {
            Visual->DestroyComponent();
        }
    }

    return true;
}

UMachineGraphComponent*
AMachineBuilderActor::GetMachineGraph() const
{
    return MachineGraph;
}

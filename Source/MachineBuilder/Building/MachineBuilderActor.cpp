#include "Building/MachineBuilderActor.h"

#include "Building/MachinePartVisualComponent.h"

#include "Components/SceneComponent.h"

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

    // Create dedicated visual component.
    UMachinePartVisualComponent* Visual =
        NewObject<UMachinePartVisualComponent>(this);

    if (!IsValid(Visual))
    {
        FString RollbackError;
        MachineGraph->RemoveNode(NewNodeID, RollbackError);

        OutError = TEXT("Failed to create visual component.");
        return false;
    }

    // Initialize visual component using part definition.
    if (!Visual->InitializeFromDefinition(Definition, OutError))
    {
        FString RollbackError;
        MachineGraph->RemoveNode(NewNodeID, RollbackError);

        return false;
    }

    Visual->SetupAttachment(SceneRoot);
    Visual->SetRelativeTransform(RelativeTransform);

    AddInstanceComponent(Visual);
    Visual->RegisterComponent();

    // Associate visual component with graph node.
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

    if (!MachineGraph->RemoveNode(NodeID, OutError))
    {
        return false;
    }

    // Remove visual representation.
    TObjectPtr<UMachinePartVisualComponent>* FoundVisual =
        PartVisuals.Find(NodeID);

    if (FoundVisual != nullptr)
    {
        UMachinePartVisualComponent* Visual = FoundVisual->Get();

        PartVisuals.Remove(NodeID);

        if (IsValid(Visual))
        {
            Visual->DestroyComponent();
        }
    }

    return true;
}

bool AMachineBuilderActor::SetPartDamageStage(
    const FGuid& NodeID,
    EMachineDamageStage NewStage,
    FString& OutError)
{
    OutError.Reset();

    if (!NodeID.IsValid())
    {
        OutError = TEXT("Node ID is invalid.");
        return false;
    }

    if (!IsValid(MachineGraph) ||
        MachineGraph->FindNode(NodeID) == nullptr)
    {
        OutError = TEXT("Machine part does not exist in the graph.");
        return false;
    }

    TObjectPtr<UMachinePartVisualComponent>* FoundVisual =
        PartVisuals.Find(NodeID);

    if (FoundVisual == nullptr)
    {
        OutError = TEXT("Visual component was not found.");
        return false;
    }

    UMachinePartVisualComponent* Visual = FoundVisual->Get();

    if (!IsValid(Visual))
    {
        OutError = TEXT("Visual component is invalid.");
        return false;
    }

    return Visual->SetDamageStage(NewStage, OutError);
}


bool AMachineBuilderActor::RegisterPartHit(
    const FGuid& NodeID,
    const FVector& WorldPosition,
    const FVector& WorldNormal,
    EMachineDamageType DamageType,
    float HitStrength,
    float HitRadius,
    FGuid& OutHitID,
    FString& OutError)
{
    OutHitID.Invalidate();
    OutError.Reset();

    if (!NodeID.IsValid())
    {
        OutError = TEXT("Node ID is invalid.");
        return false;
    }

    if (!FMath::IsFinite(WorldPosition.X) ||
        !FMath::IsFinite(WorldPosition.Y) ||
        !FMath::IsFinite(WorldPosition.Z))
    {
        OutError = TEXT("World position is invalid.");
        return false;
    }

    if (!FMath::IsFinite(WorldNormal.X) ||
        !FMath::IsFinite(WorldNormal.Y) ||
        !FMath::IsFinite(WorldNormal.Z) ||
        WorldNormal.IsNearlyZero())
    {
        OutError = TEXT("World normal is invalid.");
        return false;
    }

    if (!IsValid(MachineGraph) ||
        MachineGraph->FindNode(NodeID) == nullptr)
    {
        OutError = TEXT("Machine part does not exist in the graph.");
        return false;
    }

    TObjectPtr<UMachinePartVisualComponent>* FoundVisual =
        PartVisuals.Find(NodeID);

    if (FoundVisual == nullptr)
    {
        OutError = TEXT("Visual component was not found.");
        return false;
    }

    UMachinePartVisualComponent* Visual = FoundVisual->Get();

    if (!IsValid(Visual))
    {
        OutError = TEXT("Visual component is invalid.");
        return false;
    }
        const FTransform PartTransform =
        Visual->GetComponentTransform();

    // Convert world position into part-local space.
    const FVector LocalPosition =
        PartTransform.InverseTransformPosition(WorldPosition);

    // Convert the world-space normal into local-space normal.
    const FVector LocalNormal =
        PartTransform.ToMatrixWithScale()
            .GetTransposed()
            .TransformVector(WorldNormal)
            .GetSafeNormal();

    FMachineHitRecord HitRecord;

    HitRecord.NodeID = NodeID;
    HitRecord.LocalPosition = LocalPosition;
    HitRecord.LocalNormal = LocalNormal;
    HitRecord.DamageType = DamageType;
    HitRecord.HitStrength = HitStrength;
    HitRecord.HitRadius = HitRadius;

    return Visual->AddHitRecord(
        MoveTemp(HitRecord),
        OutHitID,
        OutError
    );
}


bool AMachineBuilderActor::GetPartHitRecordCount(
    const FGuid& NodeID,
    int32& OutHitCount,
    FString& OutError
) const
{
    OutHitCount = 0;
    OutError.Reset();

    if (!NodeID.IsValid())
    {
        OutError = TEXT("Node ID is invalid.");
        return false;
    }

    if (!IsValid(MachineGraph) ||
        MachineGraph->FindNode(NodeID) == nullptr)
    {
        OutError = TEXT("Machine part does not exist in the graph.");
        return false;
    }

    const TObjectPtr<UMachinePartVisualComponent>* FoundVisual =
        PartVisuals.Find(NodeID);

    if (FoundVisual == nullptr)
    {
        OutError = TEXT("Visual component was not found.");
        return false;
    }

    const UMachinePartVisualComponent* Visual = FoundVisual->Get();

    if (!IsValid(Visual))
    {
        OutError = TEXT("Visual component is invalid.");
        return false;
    }

    OutHitCount = Visual->GetHitRecords().Num();
    return true;
}



UMachineGraphComponent*
AMachineBuilderActor::GetMachineGraph() const
{
    return MachineGraph;
}

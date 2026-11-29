#include "Building/MachineBuilderActor.h"

#include "Building/MachinePartVisualComponent.h"

#include "Components/SceneComponent.h"

#include "Data/MachinePartDefinition.h"
#include "Graph/MachineGraphComponent.h"
#include "Damage/MachineDamageComponent.h"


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

    MachineDamage = CreateDefaultSubobject<UMachineDamageComponent>(
        TEXT("MachineDamage")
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

    if (!IsValid(MachineDamage))
    {
        OutError = TEXT("Machine damage component is invalid.");
        return false;
    }

    if (!IsValid(SceneRoot))
    {
        OutError = TEXT("Scene root is invalid.");
        return false;
    }

    // Convert world transform into builder-relative transform.
    const FTransform RelativeTransform =
        WorldTransform.GetRelativeTransform(GetActorTransform());

    // Create graph node.
    FGuid NewNodeID;

    if (!MachineGraph->AddNode(
        Definition,
        RelativeTransform,
        NewNodeID,
        OutError))
    {
        return false;
    }

    // Register runtime damage state.
    if (!MachineDamage->RegisterPart(
        NewNodeID,
        Definition->DamageProfile,
        OutError))
    {
        FString RollbackError;

        MachineGraph->RemoveNode(
            NewNodeID,
            RollbackError
        );

        return false;
    }

    // Rollback helper for failures during visual creation.
    const auto RollbackPart = [&]()
    {
        FString RollbackError;

        MachineDamage->UnregisterPart(
            NewNodeID,
            RollbackError
        );

        MachineGraph->RemoveNode(
            NewNodeID,
            RollbackError
        );
    };

    // Create dedicated visual component.
    UMachinePartVisualComponent* Visual =
        NewObject<UMachinePartVisualComponent>(this);

    if (!IsValid(Visual))
    {
        RollbackPart();

        OutError = TEXT("Failed to create visual component.");
        return false;
    }

    // Initialize visual component.
    if (!Visual->InitializeFromDefinition(
        Definition,
        OutError))
    {
        Visual->DestroyComponent();

        RollbackPart();

        return false;
    }

    Visual->SetupAttachment(SceneRoot);
    Visual->SetRelativeTransform(RelativeTransform);

    AddInstanceComponent(Visual);
    Visual->RegisterComponent();

    if (!Visual->IsRegistered())
    {
        Visual->DestroyComponent();

        RollbackPart();

        OutError = TEXT("Failed to register visual component.");
        return false;
    }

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

    if (!NodeID.IsValid())
    {
        OutError = TEXT("Node ID is invalid.");
        return false;
    }

    if (!IsValid(MachineGraph))
    {
        OutError = TEXT("Machine graph component is invalid.");
        return false;
    }

    if (!IsValid(MachineDamage))
    {
        OutError = TEXT("Machine damage component is invalid.");
        return false;
    }

    // Verify graph node existence.
    if (MachineGraph->FindNode(NodeID) == nullptr)
    {
        OutError = TEXT("Machine part does not exist in the graph.");
        return false;
    }

    // Verify damage state existence.
    if (!MachineDamage->IsPartRegistered(NodeID))
    {
        OutError = TEXT("Machine part damage state is missing.");
        return false;
    }

    // Remove graph node and connected edges.
    if (!MachineGraph->RemoveNode(NodeID, OutError))
    {
        return false;
    }

    // Remove runtime damage state.
    if (!MachineDamage->UnregisterPart(NodeID, OutError))
    {
        return false;
    }

    // Remove visual representation.
    TObjectPtr<UMachinePartVisualComponent>* FoundVisual =
        PartVisuals.Find(NodeID);

    if (FoundVisual != nullptr)
    {
        UMachinePartVisualComponent* Visual =
            FoundVisual->Get();

        PartVisuals.Remove(NodeID);

        if (IsValid(Visual))
        {
            Visual->DestroyComponent();
        }
    }

    return true;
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



    const UMachineGraphComponent*
    AMachineBuilderActor::GetMachineGraph() const
    {
        return MachineGraph;
    }

    const UMachineDamageComponent*
    AMachineBuilderActor::GetMachineDamage() const
    {
        return MachineDamage;
    }

int32 AMachineBuilderActor::GetPartCount() const
{
    return IsValid(MachineGraph)
        ? MachineGraph->GetNodeCount()
        : 0;
}

int32 AMachineBuilderActor::GetConnectionCount() const
{
    return IsValid(MachineGraph)
        ? MachineGraph->GetEdgeCount()
        : 0;
}

bool AMachineBuilderActor::HasPart(
    const FGuid& NodeID
    ) const
        {
    return NodeID.IsValid() &&
        IsValid(MachineGraph) &&
        MachineGraph->FindNode(NodeID) != nullptr;
        }

int32 AMachineBuilderActor::GetRegisteredDamagePartCount() const
        {
    return IsValid(MachineDamage)
        ? MachineDamage->GetRegisteredPartCount()
        : 0;
        }

bool AMachineBuilderActor::ApplyPartDamage(
    const FMachineDamageRequest& Request,
    FMachineDamageResult& OutResult,
    FString& OutError
    )
{
    OutResult = FMachineDamageResult();
    OutError.Reset();

    if (!Request.NodeID.IsValid())
    {
        OutError = TEXT("Node ID is invalid.");
        return false;
    }

    if (!IsValid(MachineGraph))
    {
        OutError = TEXT("Machine graph component is invalid.");
        return false;
    }

    if (!IsValid(MachineDamage))
    {
        OutError = TEXT("Machine damage component is invalid.");
        return false;
    }

    if (MachineGraph->FindNode(Request.NodeID) == nullptr)
    {
        OutError = TEXT("Machine part does not exist in the graph.");
        return false;
    }

    // Find the visual representation before applying damage.
    const TObjectPtr<UMachinePartVisualComponent>* FoundVisual =
        PartVisuals.Find(Request.NodeID);

    if (FoundVisual == nullptr)
    {
        OutError = TEXT("Part visual component was not found.");
        return false;
    }

    UMachinePartVisualComponent* Visual = FoundVisual->Get();

    if (!IsValid(Visual))
    {
        OutError = TEXT("Part visual component is invalid.");
        return false;
    }

    // Apply gameplay damage.
    if (!MachineDamage->ApplyDamage(
        Request,
        OutResult,
        OutError))
    {
        return false;
    }

    // Synchronize the visual representation with runtime state.
    if (Visual->GetDamageStage() != OutResult.NewStage)
    {
        FString VisualError;

        if (!Visual->SetDamageStage(
            OutResult.NewStage,
            VisualError))
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT("Failed to update damage visuals for part %s: %s"),
                *Request.NodeID.ToString(),
                *VisualError
            );
        }
    }

    // Notify gameplay systems after processing damage.
    BroadcastDamageEvents(OutResult);

    return true;
}


bool AMachineBuilderActor::GetPartDamageState(
    const FGuid& NodeID,
    FMachinePartDamageState& OutState
) const
{
    OutState = FMachinePartDamageState();

    if (!NodeID.IsValid())
    {
        return false;
    }

    if (!IsValid(MachineGraph) ||
        !IsValid(MachineDamage))
    {
        return false;
    }

    if (MachineGraph->FindNode(NodeID) == nullptr)
    {
        return false;
    }

    return MachineDamage->GetPartDamageState(
        NodeID,
        OutState
    );
}
void AMachineBuilderActor::BroadcastDamageEvents(
    const FMachineDamageResult& DamageResult
)
{
    const FMachineDamageResult EventResult = DamageResult;

    if (EventResult.AppliedDamage > 0.0f)
    {
        OnPartDamaged.Broadcast(EventResult);
    }

    if (EventResult.bStageChanged)
    {
        OnPartDamageStageChanged.Broadcast(EventResult);
    }

    if (EventResult.bStageChanged &&
        EventResult.bPartDestroyed)
    {
        OnPartDestroyed.Broadcast(EventResult);
    }

    if (EventResult.bRicochet)
    {
        OnPartRicochet.Broadcast(EventResult);
    }
}

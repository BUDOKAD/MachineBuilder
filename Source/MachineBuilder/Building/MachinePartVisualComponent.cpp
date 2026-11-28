
#include "MachinePartVisualComponent.h"

#include "Data/MachinePartDefinition.h"

UMachinePartVisualComponent::UMachinePartVisualComponent()
{
    SetMobility(EComponentMobility::Movable);

    PrimaryComponentTick.bCanEverTick = false;
}

bool UMachinePartVisualComponent::InitializeFromDefinition(
    UMachinePartDefinition* Definition,
    FString& OutError)
{
    OutError.Reset();

    if (!IsValid(Definition))
    {
        OutError = TEXT("Part definition is invalid.");
        return false;
    }

    if (!IsValid(Definition->Mesh))
    {
        OutError = TEXT("Part definition has no factory-new mesh.");
        return false;
    }

    PartDefinition = Definition;
    CurrentDamageStage = EMachineDamageStage::Pristine;

    SetStaticMesh(Definition->Mesh);

    return true;
}

bool UMachinePartVisualComponent::SetDamageStage(
    EMachineDamageStage NewStage,
    FString& OutError)
{
    OutError.Reset();

    if (!IsValid(PartDefinition))
    {
        OutError = TEXT("Visual component has not been initialized.");
        return false;
    }

    UStaticMesh* ResolvedMesh = ResolveMeshForStage(NewStage);

    if (!IsValid(ResolvedMesh))
    {
        OutError = TEXT("No visual mesh available for requested stage.");
        return false;
    }

    // Replace the mesh without recreating the component.
    SetStaticMesh(ResolvedMesh);

    CurrentDamageStage = NewStage;

    return true;
}

EMachineDamageStage
UMachinePartVisualComponent::GetDamageStage() const
{
    return CurrentDamageStage;
}

UMachinePartDefinition*
UMachinePartVisualComponent::GetPartDefinition() const
{
    return PartDefinition;
}

UStaticMesh*
UMachinePartVisualComponent::ResolveMeshForStage(
    EMachineDamageStage Stage) const
{
    if (!IsValid(PartDefinition))
    {
        return nullptr;
    }

    switch (Stage)
    {
    case EMachineDamageStage::Pristine:
        return PartDefinition->Mesh;

    case EMachineDamageStage::Light:
        return IsValid(PartDefinition->LightDamageMesh)
            ? PartDefinition->LightDamageMesh.Get()
            : PartDefinition->Mesh.Get();

    case EMachineDamageStage::Heavy:
        if (IsValid(PartDefinition->HeavyDamageMesh))
        {
            return PartDefinition->HeavyDamageMesh;
        }

        if (IsValid(PartDefinition->LightDamageMesh))
        {
            return PartDefinition->LightDamageMesh;
        }

        return PartDefinition->Mesh;

    case EMachineDamageStage::Destroyed:
        if (IsValid(PartDefinition->DestroyedMesh))
        {
            return PartDefinition->DestroyedMesh;
        }

        if (IsValid(PartDefinition->HeavyDamageMesh))
        {
            return PartDefinition->HeavyDamageMesh;
        }

        if (IsValid(PartDefinition->LightDamageMesh))
        {
            return PartDefinition->LightDamageMesh;
        }

        return PartDefinition->Mesh;

    default:
        return PartDefinition->Mesh;
    }
}
bool UMachinePartVisualComponent::AddHitRecord(
    FMachineHitRecord HitRecord,
    FGuid& OutHitID,
    FString& OutError)

{
    OutHitID.Invalidate();
    OutError.Reset();

    if (!HitRecord.NodeID.IsValid())
    {
        OutError = TEXT("Hit record has an invalid Node ID.");
        return false;
    }

    auto IsFiniteVector = [](const FVector& Value)
    {
        return FMath::IsFinite(Value.X) &&
               FMath::IsFinite(Value.Y) &&
               FMath::IsFinite(Value.Z);
    };

    if (!IsFiniteVector(HitRecord.LocalPosition))
    {
        OutError = TEXT("Hit position contains invalid values.");
        return false;
    }

    if (!IsFiniteVector(HitRecord.LocalNormal) ||
        HitRecord.LocalNormal.IsNearlyZero())
    {
        OutError = TEXT("Hit normal is invalid.");
        return false;
    }

    if (!FMath::IsFinite(HitRecord.HitStrength) ||
        HitRecord.HitStrength <= 0.0f)
    {
        OutError = TEXT("Hit strength must be positive and finite.");
        return false;
    }

    if (!FMath::IsFinite(HitRecord.HitRadius) ||
        HitRecord.HitRadius < 0.0f)
    {
        OutError = TEXT("Hit radius cannot be negative or non-finite.");
        return false;
    }

    switch (HitRecord.DamageType)
    {
        case EMachineDamageType::Penetration:
        case EMachineDamageType::Fragmentation:
        case EMachineDamageType::Electrical:
            break;

        default:
            OutError = TEXT("Invalid damage type.");
            return false;
    }

    // Generate an ID if this is a new hit record.
    if (!HitRecord.HitID.IsValid())
    {
        do
        {
            HitRecord.HitID = FGuid::NewGuid();
        }
        while (HitRecords.ContainsByPredicate(
            [&HitRecord](const FMachineHitRecord& Existing)
            {
                return Existing.HitID == HitRecord.HitID;
            }
        ));
    }
    else
    {
        const bool bDuplicateID = HitRecords.ContainsByPredicate(
            [&HitRecord](const FMachineHitRecord& Existing)
            {
                return Existing.HitID == HitRecord.HitID;
            }
        );

        if (bDuplicateID)
        {
            OutError = TEXT("Hit ID already exists.");
            return false;
        }
    }

    // Always normalize the stored impact normal.
    HitRecord.LocalNormal.Normalize();

    HitRecords.Add(MoveTemp(HitRecord));

    OutHitID = HitRecords.Last().HitID;

    return true;
	}

	const TArray<FMachineHitRecord>&
	UMachinePartVisualComponent::GetHitRecords() const
	{
	return HitRecords;
	}

	void UMachinePartVisualComponent::ClearHitRecords()
	{
	HitRecords.Empty();
	}

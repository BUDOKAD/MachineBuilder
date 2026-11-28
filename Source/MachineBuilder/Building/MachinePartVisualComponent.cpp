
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

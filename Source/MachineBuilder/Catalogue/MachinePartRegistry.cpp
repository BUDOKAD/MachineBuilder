
#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"

bool FMachinePartRegistry::RegisterDefinition(
    UMachinePartDefinition* Definition,
    FString& OutError
)
{
    OutError.Reset();

    if (!IsValid(Definition))
    {
        OutError = TEXT("Part definition is invalid.");
        return false;
    }

    if (!Definition->ValidateIdentity(OutError))
    {
        return false;
    }

    if (!Definition->ValidateDefinition(OutError))
    {
        return false;
    }

    RemoveInvalidEntries();

    const FMachinePartDefinitionIdentity Identity =
        Definition->GetDefinitionIdentity();

    const TWeakObjectPtr<UMachinePartDefinition>* Existing =
        Definitions.Find(Identity);

    if (Existing != nullptr)
    {
        UMachinePartDefinition* ExistingDefinition =
            Existing->Get();

        // Registering the same object again is safe.
        if (ExistingDefinition == Definition)
        {
            return true;
        }

        // Never replace an existing definition on conflict.
        OutError = FString::Printf(
            TEXT("Duplicate part definition identity: %s, version %d."),
            *Identity.PartDefinitionID.ToString(),
            Identity.DefinitionVersion
        );

        return false;
    }

    Definitions.Add(
        Identity,
        TWeakObjectPtr<UMachinePartDefinition>(Definition)
    );

    return true;
}

bool FMachinePartRegistry::UnregisterDefinition(
    const FMachinePartDefinitionIdentity& Identity
)
{
    return Definitions.Remove(Identity) > 0;
}

UMachinePartDefinition* FMachinePartRegistry::FindDefinition(
    const FMachinePartDefinitionIdentity& Identity
) const
{
    if (!Identity.IsValid())
    {
        return nullptr;
    }

    const TWeakObjectPtr<UMachinePartDefinition>* Found =
        Definitions.Find(Identity);

    if (Found == nullptr)
    {
        return nullptr;
    }

    UMachinePartDefinition* Definition = Found->Get();

    if (!IsValid(Definition))
    {
        return nullptr;
    }

    // Reject stale entries if the asset identity has changed.
    if (Definition->GetDefinitionIdentity() != Identity)
    {
        return nullptr;
    }

    return Definition;
}

bool FMachinePartRegistry::ContainsDefinition(
    const FMachinePartDefinitionIdentity& Identity
) const
{
    return FindDefinition(Identity) != nullptr;
}

int32 FMachinePartRegistry::GetRegisteredDefinitionCount() const
{
    int32 Count = 0;

    for (const auto& Entry : Definitions)
    {
        if (FindDefinition(Entry.Key) != nullptr)
        {
            ++Count;
        }
    }

    return Count;
}

void FMachinePartRegistry::RemoveInvalidEntries()
{
    for (auto It = Definitions.CreateIterator(); It; ++It)
    {
        UMachinePartDefinition* Definition =
            It.Value().Get();

        if (!IsValid(Definition) ||
            Definition->GetDefinitionIdentity() != It.Key())
        {
            It.RemoveCurrent();
        }
    }
}

void FMachinePartRegistry::Clear()
{
    Definitions.Reset();
}

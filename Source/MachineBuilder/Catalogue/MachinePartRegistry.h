
#pragma once

#include "CoreMinimal.h"
#include "Identity/MachineIdentityTypes.h"
#include "UObject/WeakObjectPtrTemplates.h"

class UMachinePartDefinition;

/**
 * Registry of loaded machine part definitions.
 *
 * Definitions are identified by a persistent GUID and version.
 * The registry does not own or load assets.
 *
 * All operations must be performed on the game thread.
 */
class MACHINEBUILDER_API FMachinePartRegistry
{
public:

    bool RegisterDefinition(
        UMachinePartDefinition* Definition,
        FString& OutError
    );

    bool UnregisterDefinition(
        const FMachinePartDefinitionIdentity& Identity
    );

    UMachinePartDefinition* FindDefinition(
        const FMachinePartDefinitionIdentity& Identity
    ) const;

    bool ContainsDefinition(
        const FMachinePartDefinitionIdentity& Identity
    ) const;

    int32 GetRegisteredDefinitionCount() const;

    void RemoveInvalidEntries();

    void Clear();

private:

    TMap<
        FMachinePartDefinitionIdentity,
        TWeakObjectPtr<UMachinePartDefinition>
    > Definitions;
};

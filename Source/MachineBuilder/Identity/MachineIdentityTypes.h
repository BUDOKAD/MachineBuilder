
#pragma once

#include "CoreMinimal.h"
#include "MachineIdentityTypes.generated.h"

/**
 * Identifies a specific version of a machine part definition.
 *
 * Independent of asset names and asset paths.
 */
USTRUCT(BlueprintType)
struct MACHINEBUILDER_API FMachinePartDefinitionIdentity
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Identity")
    FGuid PartDefinitionID;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Identity")
    int32 DefinitionVersion = 1;

    bool IsValid() const
    {
        return PartDefinitionID.IsValid() &&
               DefinitionVersion > 0;
    }

    bool operator==(const FMachinePartDefinitionIdentity& Other) const
    {
        return PartDefinitionID == Other.PartDefinitionID &&
               DefinitionVersion == Other.DefinitionVersion;
    }

    bool operator!=(const FMachinePartDefinitionIdentity& Other) const
    {
        return !(*this == Other);
    }

    friend uint32 GetTypeHash(
        const FMachinePartDefinitionIdentity& Identity)
    {
        return HashCombine(
            GetTypeHash(Identity.PartDefinitionID),
            GetTypeHash(Identity.DefinitionVersion)
        );
    }
};

/**
 * Identifies a machine design and one of its revisions.
 *
 * MachineDesignID identifies the design family.
 * RevisionID identifies a specific design revision.
 */
USTRUCT(BlueprintType)
struct MACHINEBUILDER_API FMachineDesignIdentity
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Identity")
    FGuid MachineDesignID;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Identity")
    FGuid RevisionID;

    bool IsValid() const
    {
        return MachineDesignID.IsValid() &&
               RevisionID.IsValid();
    }

    bool operator==(const FMachineDesignIdentity& Other) const
    {
        return MachineDesignID == Other.MachineDesignID &&
               RevisionID == Other.RevisionID;
    }

    bool operator!=(const FMachineDesignIdentity& Other) const
    {
        return !(*this == Other);
    }

    friend uint32 GetTypeHash(
        const FMachineDesignIdentity& Identity)
    {
        return HashCombine(
            GetTypeHash(Identity.MachineDesignID),
            GetTypeHash(Identity.RevisionID)
        );
    }
};

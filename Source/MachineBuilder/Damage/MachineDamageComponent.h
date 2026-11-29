
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Data/MachineDataTypes.h"
#include "MachineDamageComponent.generated.h"

UCLASS(ClassGroup = (MachineBuilder), meta = (BlueprintSpawnableComponent))
class MACHINEBUILDER_API UMachineDamageComponent
    : public UActorComponent
{
    GENERATED_BODY()

public:
    UMachineDamageComponent();

    // Registers an individual machine part.

    bool RegisterPart(
        const FGuid& NodeID,
        const FMachineDamageProfile& DamageProfile,
        FString& OutError
    );

    // Removes the runtime damage state of a machine part.

    bool UnregisterPart(
        const FGuid& NodeID,
        FString& OutError
    );

    // Returns the current damage state of a machine part.
    UFUNCTION(BlueprintPure, Category = "Machine Builder|Damage")
    bool GetPartDamageState(
        const FGuid& NodeID,
        FMachinePartDamageState& OutState
    ) const;

    // Checks whether a machine part is registered.
    UFUNCTION(BlueprintPure, Category = "Machine Builder|Damage")
    bool IsPartRegistered(const FGuid& NodeID) const;

    // Returns the number of registered machine parts.
    UFUNCTION(BlueprintPure, Category = "Machine Builder|Damage")
    int32 GetRegisteredPartCount() const;

    // Applies damage to a registered machine part.

    bool ApplyDamage(
    const FMachineDamageRequest& Request,
    FMachineDamageResult& OutResult,
    FString& OutError
);

private:
    // Runtime durability states indexed by graph node identifiers.
    UPROPERTY(Transient)
    TMap<FGuid, FMachinePartDamageState> PartDamageStates;

    // Damage profile snapshots for registered parts.
    UPROPERTY(Transient)
    TMap<FGuid, FMachineDamageProfile> PartDamageProfiles;

    bool ValidateDamageProfile(
        const FMachineDamageProfile& DamageProfile,
        FString& OutError
    ) const;
// Resolves resistance for the requested damage type.
bool ResolveDamageResistance(
    const FMachineDamageProfile& Profile,
    EMachineDamageType DamageType,
    float& OutResistance
) const;

// Determines the damage stage from remaining durability.
EMachineDamageStage CalculateDamageStage(
    const FMachinePartDamageState& State,
    const FMachineDamageProfile& Profile
) const;
// Evaluates directional impact damage and ricochet.
bool EvaluateImpact(
    const FMachineDamageRequest& Request,
    const FMachineDamageProfile& Profile,
    FMachineDamageResult& OutResult,
    FString& OutError
) const;
};


#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "Data/MachineDataTypes.h"
#include "MachineBuilderActor.generated.h"

class UMachineGraphComponent;
class UMachinePartDefinition;
class USceneComponent;
class UMachinePartVisualComponent;
class UMachineDamageComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FMachinePartDamageEvent,
    const FMachineDamageResult&,
    DamageResult
);

UCLASS(BlueprintType, Blueprintable)
class MACHINEBUILDER_API AMachineBuilderActor : public AActor
{
    GENERATED_BODY()

public:

    AMachineBuilderActor();

    // Adds a machine part at the requested world transform.
    UFUNCTION(BlueprintCallable, Category = "Machine Builder")
    bool AddPart(
        UMachinePartDefinition* Definition,
        FTransform WorldTransform,
        FGuid& OutNodeID,
        FString& OutError
    );

    // Removes a machine part and its connected graph edges.
    UFUNCTION(BlueprintCallable, Category = "Machine Builder")
    bool RemovePart(
        const FGuid& NodeID,
        FString& OutError
    );

    // Registers an impact on a specific machine part.
    UFUNCTION(BlueprintCallable, Category = "Machine Builder|Damage")
    bool RegisterPartHit(
    const FGuid& NodeID,
    const FVector& WorldPosition,
    const FVector& WorldNormal,
    EMachineDamageType DamageType,
    float HitStrength,
    float HitRadius,
    FGuid& OutHitID,
    FString& OutError
    );

    // Returns the number of registered hits for a machine part.
    UFUNCTION(BlueprintCallable, Category = "Machine Builder|Damage")
    bool GetPartHitRecordCount(
    const FGuid& NodeID,
    int32& OutHitCount,
    FString& OutError
    ) const;

        // Returns read-only access to the machine graph.
    const UMachineGraphComponent* GetMachineGraph() const;

    // Returns read-only access to the machine damage system.
    const UMachineDamageComponent* GetMachineDamage() const;

    // Returns the number of parts in the machine graph.
    UFUNCTION(BlueprintPure, Category = "Machine Builder")
    int32 GetPartCount() const;

    // Returns the number of connections in the machine graph.
    UFUNCTION(BlueprintPure, Category = "Machine Builder")
    int32 GetConnectionCount() const;

    // Checks whether the machine contains a specific part.
    UFUNCTION(BlueprintPure, Category = "Machine Builder")
    bool HasPart(const FGuid& NodeID) const;

    // Returns the number of registered damage states.
    UFUNCTION(BlueprintPure, Category = "Machine Builder|Damage")
    int32 GetRegisteredDamagePartCount() const;

    // Applies gameplay damage to a specific machine part.
    UFUNCTION(BlueprintCallable, Category = "Machine Builder|Damage")
    bool ApplyPartDamage(
        const FMachineDamageRequest& Request,
        FMachineDamageResult& OutResult,
        FString& OutError
    );

    // Returns the runtime damage state of a specific part.
    UFUNCTION(BlueprintPure, Category = "Machine Builder|Damage")
    bool GetPartDamageState(
        const FGuid& NodeID,
        FMachinePartDamageState& OutState
    ) const;


// Broadcast when a part loses durability.
UPROPERTY(BlueprintAssignable, Category = "Machine Builder|Damage|Events")
FMachinePartDamageEvent OnPartDamaged;

// Broadcast when a part changes its damage stage.
UPROPERTY(BlueprintAssignable, Category = "Machine Builder|Damage|Events")
FMachinePartDamageEvent OnPartDamageStageChanged;

// Broadcast when a part transitions to the destroyed stage.
UPROPERTY(BlueprintAssignable, Category = "Machine Builder|Damage|Events")
FMachinePartDamageEvent OnPartDestroyed;

// Broadcast when an impact results in a ricochet.
UPROPERTY(BlueprintAssignable, Category = "Machine Builder|Damage|Events")
FMachinePartDamageEvent OnPartRicochet;


    private:

    // Root component of the machine.
    UPROPERTY(VisibleAnywhere, Category = "Machine Builder")
    TObjectPtr<USceneComponent> SceneRoot;

    // Internal machine topology.
    UPROPERTY(VisibleAnywhere, Category = "Machine Builder")
    TObjectPtr<UMachineGraphComponent> MachineGraph;

    // Internal runtime damage system.
    UPROPERTY(VisibleAnywhere, Category = "Machine Builder|Damage")
    TObjectPtr<UMachineDamageComponent> MachineDamage;

    // Visual components indexed by their graph node IDs.
    UPROPERTY(Transient)
    TMap<FGuid, TObjectPtr<UMachinePartVisualComponent>> PartVisuals;

    // Dispatches gameplay events after damage processing.
    void BroadcastDamageEvents(
        const FMachineDamageResult& DamageResult
    );
};

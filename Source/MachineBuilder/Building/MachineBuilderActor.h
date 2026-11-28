
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "Data/MachineDataTypes.h"
#include "MachineBuilderActor.generated.h"

class UMachineGraphComponent;
class UMachinePartDefinition;
class USceneComponent;
class UMachinePartVisualComponent;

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
    // Changes the visual damage stage of a specific machine part.
	UFUNCTION(BlueprintCallable, Category = "Machine Builder|Visuals")
	bool SetPartDamageStage(
    const FGuid& NodeID,
    EMachineDamageStage NewStage,
    FString& OutError
);

    // Returns the machine graph managed by this builder.
    UFUNCTION(BlueprintPure, Category = "Machine Builder")
    UMachineGraphComponent* GetMachineGraph() const;

protected:

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Machine Builder",
        meta = (AllowPrivateAccess = "true")
    )
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Machine Builder",
        meta = (AllowPrivateAccess = "true")
    )
    TObjectPtr<UMachineGraphComponent> MachineGraph;

private:

    // Visual components indexed by their graph node IDs.
    UPROPERTY(Transient)
    TMap<FGuid, TObjectPtr<UMachinePartVisualComponent>> PartVisuals;
};

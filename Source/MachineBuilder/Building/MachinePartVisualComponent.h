
#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Data/MachineDataTypes.h"
#include "MachinePartVisualComponent.generated.h"

class UMachinePartDefinition;

UCLASS(ClassGroup = (MachineBuilder), meta = (BlueprintSpawnableComponent))
class MACHINEBUILDER_API UMachinePartVisualComponent
    : public UStaticMeshComponent
{
    GENERATED_BODY()

public:

    UMachinePartVisualComponent();

    // Initializes this visual component from a part definition.
    UFUNCTION(BlueprintCallable, Category = "Machine Builder|Visuals")
    bool InitializeFromDefinition(
        UMachinePartDefinition* Definition,
        FString& OutError
    );

    // Changes the visual representation according to damage stage.
    UFUNCTION(BlueprintCallable, Category = "Machine Builder|Visuals")
    bool SetDamageStage(
        EMachineDamageStage NewStage,
        FString& OutError
    );

    UFUNCTION(BlueprintPure, Category = "Machine Builder|Visuals")
    EMachineDamageStage GetDamageStage() const;

    UFUNCTION(BlueprintPure, Category = "Machine Builder|Visuals")
    UMachinePartDefinition* GetPartDefinition() const;

    // Registers a new impact record for this machine part.
	bool AddHitRecord(
    FMachineHitRecord HitRecord,
    FGuid& OutHitID,
    FString& OutError
	);

// Returns all registered impact records.
const TArray<FMachineHitRecord>& GetHitRecords() const;

// Removes all impact records.
void ClearHitRecords();

private:

    UPROPERTY(Transient)
    TObjectPtr<UMachinePartDefinition> PartDefinition = nullptr;

    UPROPERTY(
        Transient,
        BlueprintReadOnly,
        Category = "Machine Builder|Visuals",
        meta = (AllowPrivateAccess = "true")
    )
    EMachineDamageStage CurrentDamageStage =
        EMachineDamageStage::Pristine;

    // Runtime impact records stored in part-local coordinates.
	UPROPERTY(Transient)
	TArray<FMachineHitRecord> HitRecords;

    UStaticMesh* ResolveMeshForStage(
        EMachineDamageStage Stage
    ) const;
};


#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/StaticMesh.h"
#include "MachineDataTypes.h"
#include "MachinePartDefinition.generated.h"

UCLASS(BlueprintType)
class MACHINEBUILDER_API UMachinePartDefinition : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Machine Part")
    FName PartID = NAME_None;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Machine Part")
    EMachinePartCategory Category = EMachinePartCategory::Structural;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Machine Part")
    TObjectPtr<UStaticMesh> Mesh = nullptr;
    
    // Visual variants for progressive damage.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage|Visuals")
	TObjectPtr<UStaticMesh> LightDamageMesh = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage|Visuals")
	TObjectPtr<UStaticMesh> HeavyDamageMesh = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage|Visuals")
	TObjectPtr<UStaticMesh> DestroyedMesh = nullptr;

	// Static damage properties shared by all instances of this part.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	FMachineDamageProfile DamageProfile;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Physics")
    float MassKg = 10.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Connections")
    TArray<FMachineAttachmentPoint> AttachmentPoints;

    bool ValidateDefinition(FString& OutError) const;

    bool FindAttachmentPoint(
        FName SocketName,
        FMachineAttachmentPoint& OutPoint
    ) const;
};


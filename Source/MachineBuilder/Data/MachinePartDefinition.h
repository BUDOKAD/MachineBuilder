
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/StaticMesh.h"
#include "MachineDataTypes.h"
#include "Identity/MachineIdentityTypes.h"
#include "MachinePartDefinition.generated.h"

UCLASS(BlueprintType)
class MACHINEBUILDER_API UMachinePartDefinition : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    // Legacy technical identifier.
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

    // Static damage properties shared by all instances.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
    FMachineDamageProfile DamageProfile;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Physics")
    float MassKg = 10.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Connections")
    TArray<FMachineAttachmentPoint> AttachmentPoints;

    UFUNCTION(BlueprintPure, Category = "Machine Part|Identity")
    FMachinePartDefinitionIdentity GetDefinitionIdentity() const;

    UFUNCTION(BlueprintPure, Category = "Machine Part|Identity")
    bool HasValidDefinitionIdentity() const;

    bool ValidateIdentity(FString& OutError) const;

    bool ValidateDefinition(FString& OutError) const;

    bool FindAttachmentPoint(
        FName SocketName,
        FMachineAttachmentPoint& OutPoint
    ) const;


#if WITH_EDITOR

    UFUNCTION(CallInEditor, Category = "Machine Part|Identity")
    void InitializeDefinitionIdentity();

    UFUNCTION(CallInEditor, Category = "Connections", meta=(ToolTip="Import MB_ mesh sockets; update positions and rotations, preserve other points and metadata. Use on new or copied definitions."))
    void ImportMachineSocketsFromMesh();

    /**
     * Creates a new independent catalogue identity.
     * Only use on new or duplicated definitions that
     * are not referenced by existing machine designs.
     */
    UFUNCTION(
        CallInEditor,
        Category = "Machine Part|Identity",
        meta = (ToolTip = "WARNING: Replaces the existing GUID. Use only for independent definitions.")
    )
    void CreateIndependentDefinitionIdentity();


    /**
     * Advances the version while preserving the persistent GUID.
     * Only use on a copy of an existing definition.
     */
    UFUNCTION(
        CallInEditor,
        Category = "Machine Part|Identity",
        meta = (
            ToolTip = "WARNING: Advance the version only on a copied definition. Preserve the original asset."
        )
    )
    void AdvanceDefinitionVersion();


#endif


private:

    // Persistent catalogue identity.
    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Machine Part|Identity",
        meta = (AllowPrivateAccess = "true")
    )
    FGuid PartDefinitionID;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Machine Part|Identity",
        meta = (AllowPrivateAccess = "true")
    )
    int32 DefinitionVersion = 1;
};

#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Catalogue/MachinePartRegistry.h"
#include "Workshop/Core/MachineWorkshopSession.h"
#include "Persistence/MachineDesignPersistenceTypes.h"
#include "MachineWorkshopActor.generated.h"

class UMachinePartDefinition;
class UStaticMeshComponent;
class UPrimitiveComponent;
class USceneComponent;
class UMaterialInterface;

UCLASS(Blueprintable)
class MACHINEBUILDER_API AMachineWorkshopActor : public AActor
{
    GENERATED_BODY()
public:
    AMachineWorkshopActor();
    UPROPERTY(EditAnywhere, Category="Workshop")
    TArray<TObjectPtr<UMachinePartDefinition>> PartDefinitions;
    UPROPERTY(EditAnywhere, Category="Workshop")
    bool bSeedDemoParts = true;
    UPROPERTY(EditAnywhere, Category="Workshop")
    TObjectPtr<UMaterialInterface> PreviewMaterial;
    UFUNCTION(BlueprintPure, Category="Workshop")
    int32 GetDesignPartCount() const;
    UFUNCTION(BlueprintCallable, Category="Workshop|Persistence")
    FMachineDesignPersistenceResult SaveWorkshopDesign(const FString& BaseName);
    UFUNCTION(BlueprintCallable, Category="Workshop|Persistence")
    FMachineDesignPersistenceResult LoadWorkshopDesign(const FString& BaseName, bool bBackup);
    UFUNCTION(BlueprintPure, Category="Workshop")
    int32 GetSelectedPartCount() const;
    UFUNCTION(BlueprintCallable, Category="Workshop")
    bool SelectHitComponent(UPrimitiveComponent* Component, bool bAdditive);
    UFUNCTION(BlueprintCallable, Category="Workshop")
    void ClearSelection();
    UFUNCTION(BlueprintCallable, Category="Workshop")
    void CyclePreview();
    UFUNCTION(BlueprintCallable, Category="Workshop")
    void SetPreviewEnabled(bool bEnabled);
    UFUNCTION(BlueprintPure, Category="Workshop|UI")
    TArray<FString> GetCatalogueLabels() const;
    UFUNCTION(BlueprintPure, Category="Workshop|UI")
    int32 GetCatalogueIndex() const { return PreviewIndex; }
    UFUNCTION(BlueprintCallable, Category="Workshop|UI")
    bool ChooseCataloguePart(int32 Index);
    UFUNCTION(BlueprintPure, Category="Workshop|UI")
    int32 GetConnectionCount() const;
    UFUNCTION(BlueprintPure, Category="Workshop|UI")
    float GetTotalMassKg() const;
    UFUNCTION(BlueprintPure, Category="Workshop|UI")
    bool CanUndoWorkshop() const { return Session && Session->CanUndo(); }
    UFUNCTION(BlueprintPure, Category="Workshop|UI")
    bool CanRedoWorkshop() const { return Session && Session->CanRedo(); }
    UFUNCTION(BlueprintPure, Category="Workshop|UI")
    bool IsGridSnapEnabled() const { return bGridSnap; }
    UFUNCTION(BlueprintPure, Category="Workshop|UI")
    bool IsSocketSnapEnabled() const { return bSocketSnap; }
    void UpdatePreviewRay(const FVector& Origin, const FVector& Direction);
    void RefreshRepresentation();
    bool PlacePreview();
    void RotatePreview();
    void RotatePreviewPitch();
    void RotatePreviewRoll();
    void RotateSnapTwist();
    void RaisePlacementPlane();
    void LowerPlacementPlane();
    void ToggleSurfacePlacement();
    void ToggleSocketDebug();
    virtual void Tick(float DeltaSeconds) override;
    void ToggleGrid();
    void ToggleSocketSnap();
    void DeleteSelected();
    void UndoEdit();
    void RedoEdit();
    bool IsEditing() const { return !EditOriginals.IsEmpty(); }
    bool BeginTransformEdit(bool bDuplicate);
    void UpdateEditRay(const FVector& Origin, const FVector& Direction);
    void SetEditAxis(int32 Axis);
    void NudgeEdit(double Sign);
    void RotateEdit(const FVector& Axis);
    void SnapEdit();
    void CancelTransformEdit();
    bool CommitTransformEdit();
    UPROPERTY(EditAnywhere, Category="Workshop", meta=(ClampMin="1.0"))
    float GridSize = 25.0f;
    UPROPERTY(EditAnywhere, Category="Workshop|Placement")
    float PlacementPlaneZ = 0.0f;
    UPROPERTY(EditAnywhere, Category="Workshop|Placement")
    bool bSurfacePlacement = true;
    UPROPERTY(EditAnywhere, Category="Workshop|Debug")
    bool bShowSocketDebug = false;
protected:
    virtual void BeginPlay() override;
private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> WorkshopRoot;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Preview;
    UPROPERTY(Transient)
    TMap<FGuid, TObjectPtr<UStaticMeshComponent>> PartMeshes;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMachinePartDefinition>> AvailableParts;
    FMachinePartRegistry Registry;
    TUniquePtr<FMachineWorkshopSession> Session;
    int32 PreviewIndex = 0;
    bool bPreviewEnabled = false;
    bool bGridSnap = false;
    bool bSocketSnap = true;
    bool bPlacementReady = false;
    FQuat PreviewRotation = FQuat::Identity;
    int32 SnapTwistStep = 0;
    void ChangePlacementPlane(double Direction);
    bool IsSocketOccupied(const FGuid& NodeID, FName SocketName) const;
    void DrawSocketDebug() const;
    FGuid SnapNode;
    FName SnapTargetSocket = NAME_None;
    FName SnapSourceSocket = NAME_None;
    EConnectionType SnapType = EConnectionType::Structural;
    TMap<FGuid,FTransform> EditOriginals;
    TMap<FGuid,FTransform> EditTargets;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> EditGhosts;
    TArray<FGuid> EditGhostIDs;
    FVector EditPivot = FVector::ZeroVector;
    FVector EditOffset = FVector::ZeroVector;
    FVector EditRayAnchor = FVector::ZeroVector;
    FVector EditAnchorOffset = FVector::ZeroVector;
    FQuat EditRotation = FQuat::Identity;
    int32 EditAxis = 0;
    bool bEditRayAnchored = false;
    bool bEditDuplicate = false;
    FGuid EditSnapTarget;
    FName EditSnapSourceSocket = NAME_None;
    FName EditSnapTargetSocket = NAME_None;
    EConnectionType EditSnapType = EConnectionType::Structural;
    void ClearEditSnap() { EditSnapTarget.Invalidate(); }
    void RefreshEditPreview();
    void RefreshSelection();
    void RefreshPreviewMesh();
};

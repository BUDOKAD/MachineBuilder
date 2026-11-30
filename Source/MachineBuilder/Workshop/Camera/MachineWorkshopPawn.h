#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "MachineWorkshopPawn.generated.h"

class USceneComponent;
class USpringArmComponent;
class UCameraComponent;
class AMachineWorkshopActor;
class UMachineWorkshopWidget;

UCLASS(Blueprintable)
class MACHINEBUILDER_API AMachineWorkshopPawn : public APawn
{
    GENERATED_BODY()
public:
    AMachineWorkshopPawn();
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    UPROPERTY(EditAnywhere, Category="Workshop")
    TObjectPtr<AMachineWorkshopActor> Workshop;
    UPROPERTY(EditAnywhere, Category="Workshop|UI")
    bool bShowWorkshopUI = true;
    UPROPERTY(EditAnywhere, Category="Workshop|UI")
    TSubclassOf<UMachineWorkshopWidget> WorkshopWidgetClass;
    UFUNCTION(BlueprintPure, Category="Workshop|UI")
    bool IsBuildMode() const { return bPreview; }
    UFUNCTION(BlueprintCallable, Category="Workshop|UI")
    void ChoosePartForBuild(int32 Index);
    UFUNCTION(BlueprintCallable, Category="Workshop|UI")
    void ToggleWorkshopBuild() { TogglePreview(); }
    UFUNCTION(BlueprintCallable, Category="Workshop|UI")
    void WorkshopMove() { BeginMove(); }
    UFUNCTION(BlueprintCallable, Category="Workshop|UI")
    void WorkshopDuplicate() { BeginDuplicate(); }
    UFUNCTION(BlueprintCallable, Category="Workshop|UI")
    void WorkshopDelete() { DeleteSelected(); }
    UFUNCTION(BlueprintCallable, Category="Workshop|UI")
    void WorkshopUndo() { UndoEdit(); }
    UFUNCTION(BlueprintCallable, Category="Workshop|UI")
    void WorkshopRedo() { RedoEdit(); }
    UFUNCTION(BlueprintCallable, Category="Workshop|UI")
    void WorkshopGrid() { ToggleGrid(); }
    UFUNCTION(BlueprintCallable, Category="Workshop|UI")
    void WorkshopSocketSnap() { ToggleSocketSnap(); }
    UFUNCTION(BlueprintCallable, Category="Workshop|UI")
    void WorkshopSocketDebug() { ToggleSocketDebug(); }
    UFUNCTION(BlueprintCallable, Category="Workshop|UI")
    void WorkshopCancel() { CancelPreview(); }
protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void BeginPlay() override;
private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> Pivot;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USpringArmComponent> Boom;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(Transient)
    TObjectPtr<UMachineWorkshopWidget> WorkshopWidget;
    bool bPreview = false;
    bool bWidgetAttempted = false;
    void ZoomIn();
    void ZoomOut();
    void TogglePreview();
    void NextPreview();
    void PickPart();
    void CancelPreview();
    void RotatePreview();
    void RotatePreviewPitch();
    void RotatePreviewRoll();
    void RotateSnapTwist();
    void RaisePlacementPlane();
    void LowerPlacementPlane();
    void ToggleSurfacePlacement();
    void ToggleSocketDebug();
    void ToggleGrid();
    void ToggleSocketSnap();
    void DeleteSelected();
    void UndoEdit();
    void RedoEdit();
    void BeginMove();
    void BeginDuplicate();
    void EditAxisX();
    void EditAxisY();
    void EditAxisZ();
    void CancelEditing();
};

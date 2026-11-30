#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Types/SlateEnums.h"
#include "MachineWorkshopWidget.generated.h"

class AMachineWorkshopPawn;
class UBorder;
class UVerticalBox;
class UTextBlock;
class UButton;
class UComboBoxString;
class UEditableTextBox;
class UCheckBox;

UCLASS(Blueprintable)
class MACHINEBUILDER_API UMachineWorkshopWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void InitializeWorkshop(AMachineWorkshopPawn* InPawn);
    bool BlocksWorldInput() const;
    UFUNCTION(BlueprintPure, Category="Workshop")
    AMachineWorkshopPawn* GetWorkshopPawn() const { return Pawn.Get(); }
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
private:
    UPROPERTY(Transient) TObjectPtr<AMachineWorkshopPawn> Pawn;
    UPROPERTY(Transient) TObjectPtr<UBorder> Panel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Stats;
    UPROPERTY(Transient) TObjectPtr<UComboBoxString> Catalogue;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> Search;
    UPROPERTY(Transient) TObjectPtr<UButton> MoveButton;
    UPROPERTY(Transient) TObjectPtr<UButton> DuplicateButton;
    UPROPERTY(Transient) TObjectPtr<UButton> DeleteButton;
    UPROPERTY(Transient) TObjectPtr<UButton> UndoButton;
    UPROPERTY(Transient) TObjectPtr<UButton> RedoButton;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> SaveName;
    UPROPERTY(Transient) TObjectPtr<UCheckBox> ConfirmReplace;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> StorageStatus;
    UPROPERTY(Transient) TObjectPtr<UButton> SaveButton;
    UPROPERTY(Transient) TObjectPtr<UButton> LoadButton;
    UPROPERTY(Transient) TObjectPtr<UButton> BackupButton;
    TArray<FString> Labels;
    TArray<int32> FilteredIndices;
    bool bRefreshing = false;
    float RefreshElapsed = 1.f;
    void RefreshCatalogue();
    void RefreshStatus();
    UButton* AddButton(UVerticalBox* Box, const TCHAR* Label);
    UFUNCTION() void SearchChanged(const FText& Text);
    UFUNCTION() void PartChanged(FString Item, ESelectInfo::Type SelectionType);
    UFUNCTION() void BuildClicked();
    UFUNCTION() void MoveClicked();
    UFUNCTION() void DuplicateClicked();
    UFUNCTION() void DeleteClicked();
    UFUNCTION() void UndoClicked();
    UFUNCTION() void RedoClicked();
    UFUNCTION() void GridClicked();
    UFUNCTION() void SnapClicked();
    UFUNCTION() void DebugClicked();
    UFUNCTION() void CancelClicked();
    UFUNCTION() void SaveClicked();
    UFUNCTION() void LoadClicked();
    UFUNCTION() void BackupClicked();
    UFUNCTION() void SaveNameChanged(const FText& Text);
    UFUNCTION() void ConfirmChanged(bool bChecked);
    void RunStorage(bool bLoad, bool bBackup);
};

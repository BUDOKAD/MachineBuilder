#include "Workshop/UI/MachineWorkshopWidget.h"
#include "Workshop/Camera/MachineWorkshopPawn.h"
#include "Workshop/Visuals/MachineWorkshopActor.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CheckBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Blueprint/WidgetBlueprintLibrary.h"

void UMachineWorkshopWidget::InitializeWorkshop(AMachineWorkshopPawn* InPawn) { Pawn=InPawn; }
bool UMachineWorkshopWidget::BlocksWorldInput() const
{
    return (Panel && Panel->IsHovered()) || (Search && Search->HasKeyboardFocus()) || (SaveName && SaveName->HasKeyboardFocus()) || (Catalogue && Catalogue->IsOpen());
}
UButton* UMachineWorkshopWidget::AddButton(UVerticalBox* Box, const TCHAR* Label)
{
    UButton* Button=WidgetTree->ConstructWidget<UButton>();
    UTextBlock* Text=WidgetTree->ConstructWidget<UTextBlock>();
    Text->SetText(FText::FromString(Label));
    Button->AddChild(Text);
    Box->AddChildToVerticalBox(Button)->SetPadding(FMargin(0,2));
    return Button;
}
TSharedRef<SWidget> UMachineWorkshopWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        UCanvasPanel* Root=WidgetTree->ConstructWidget<UCanvasPanel>();
        WidgetTree->RootWidget=Root;
        Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
        Panel=WidgetTree->ConstructWidget<UBorder>();
        Panel->SetBrushColor(FLinearColor(0.035f,0.045f,0.06f,0.95f));
        Panel->SetPadding(FMargin(10));
        UCanvasPanelSlot* PanelSlot=Root->AddChildToCanvas(Panel);
        PanelSlot->SetPosition(FVector2D(12,12)); PanelSlot->SetSize(FVector2D(300,600));
        PanelSlot->SetAutoSize(true);
        UVerticalBox* Box=WidgetTree->ConstructWidget<UVerticalBox>();
        USizeBox* PanelSize=WidgetTree->ConstructWidget<USizeBox>();
        PanelSize->SetWidthOverride(300.f);
        PanelSize->SetMaxDesiredHeight(640.f);
        UScrollBox* Scroll=WidgetTree->ConstructWidget<UScrollBox>();
        Panel->AddChild(PanelSize); PanelSize->AddChild(Scroll); Scroll->AddChild(Box);
        UTextBlock* Heading=WidgetTree->ConstructWidget<UTextBlock>();
        Heading->SetText(FText::FromString(TEXT("MACHINE BUILDER | WORKSHOP")));
        Box->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0,0,0,8));
        Search=WidgetTree->ConstructWidget<UEditableTextBox>();
        Search->SetHintText(FText::FromString(TEXT("Search parts")));
        Search->OnTextChanged.AddDynamic(this,&UMachineWorkshopWidget::SearchChanged);
        Box->AddChildToVerticalBox(Search);
        Catalogue=WidgetTree->ConstructWidget<UComboBoxString>();
        Catalogue->OnSelectionChanged.AddDynamic(this,&UMachineWorkshopWidget::PartChanged);
        Box->AddChildToVerticalBox(Catalogue)->SetPadding(FMargin(0,4));
        Stats=WidgetTree->ConstructWidget<UTextBlock>();
        Box->AddChildToVerticalBox(Stats)->SetPadding(FMargin(0,6));
        AddButton(Box,TEXT("Build / stop (P)"))->OnClicked.AddDynamic(this,&UMachineWorkshopWidget::BuildClicked);
        MoveButton=AddButton(Box,TEXT("Move (M)")); MoveButton->OnClicked.AddDynamic(this,&UMachineWorkshopWidget::MoveClicked);
        DuplicateButton=AddButton(Box,TEXT("Duplicate (Ctrl+D)")); DuplicateButton->OnClicked.AddDynamic(this,&UMachineWorkshopWidget::DuplicateClicked);
        DeleteButton=AddButton(Box,TEXT("Delete")); DeleteButton->OnClicked.AddDynamic(this,&UMachineWorkshopWidget::DeleteClicked);
        UndoButton=AddButton(Box,TEXT("Undo (Ctrl+Z)")); UndoButton->OnClicked.AddDynamic(this,&UMachineWorkshopWidget::UndoClicked);
        RedoButton=AddButton(Box,TEXT("Redo (Ctrl+Y)")); RedoButton->OnClicked.AddDynamic(this,&UMachineWorkshopWidget::RedoClicked);
        AddButton(Box,TEXT("Grid snapping (G)"))->OnClicked.AddDynamic(this,&UMachineWorkshopWidget::GridClicked);
        AddButton(Box,TEXT("Socket snapping (H)"))->OnClicked.AddDynamic(this,&UMachineWorkshopWidget::SnapClicked);
        AddButton(Box,TEXT("Show sockets (B)"))->OnClicked.AddDynamic(this,&UMachineWorkshopWidget::DebugClicked);
        AddButton(Box,TEXT("Cancel"))->OnClicked.AddDynamic(this,&UMachineWorkshopWidget::CancelClicked);
        UTextBlock* StorageHeading=WidgetTree->ConstructWidget<UTextBlock>();
        StorageHeading->SetText(FText::FromString(TEXT("SAVE / LOAD")));
        Box->AddChildToVerticalBox(StorageHeading)->SetPadding(FMargin(0,8,0,2));
        SaveName=WidgetTree->ConstructWidget<UEditableTextBox>();
        SaveName->SetHintText(FText::FromString(TEXT("Design name (no extension)")));
        SaveName->SetText(FText::FromString(TEXT("WorkshopTest")));
        SaveName->OnTextChanged.AddDynamic(this,&UMachineWorkshopWidget::SaveNameChanged);
        Box->AddChildToVerticalBox(SaveName);
        SaveButton=AddButton(Box,TEXT("Save / overwrite (creates backup)"));
        SaveButton->OnClicked.AddDynamic(this,&UMachineWorkshopWidget::SaveClicked);
        ConfirmReplace=WidgetTree->ConstructWidget<UCheckBox>();
        UTextBlock* ConfirmText=WidgetTree->ConstructWidget<UTextBlock>();
        ConfirmText->SetText(FText::FromString(TEXT("Replace current design and history")));
        ConfirmReplace->AddChild(ConfirmText);
        ConfirmReplace->OnCheckStateChanged.AddDynamic(this,&UMachineWorkshopWidget::ConfirmChanged);
        Box->AddChildToVerticalBox(ConfirmReplace)->SetPadding(FMargin(0,4));
        LoadButton=AddButton(Box,TEXT("Load design"));
        LoadButton->OnClicked.AddDynamic(this,&UMachineWorkshopWidget::LoadClicked);
        BackupButton=AddButton(Box,TEXT("Load previous backup"));
        BackupButton->OnClicked.AddDynamic(this,&UMachineWorkshopWidget::BackupClicked);
        StorageStatus=WidgetTree->ConstructWidget<UTextBlock>();
        StorageStatus->SetAutoWrapText(true);
        StorageStatus->SetText(FText::FromString(TEXT("Return to SELECT mode to save or load.")));
        Box->AddChildToVerticalBox(StorageStatus)->SetPadding(FMargin(0,4));
        RefreshCatalogue(); RefreshStatus();
    }
    return Super::RebuildWidget();
}
void UMachineWorkshopWidget::RefreshCatalogue()
{
    if (!Catalogue || !IsValid(Pawn) || !IsValid(Pawn->Workshop)) { return; }
    TGuardValue<bool> Guard(bRefreshing,true);
    Labels=Pawn->Workshop->GetCatalogueLabels();
    const FString Query=Search ? Search->GetText().ToString().TrimStartAndEnd() : FString();
    Catalogue->ClearOptions(); FilteredIndices.Reset();
    for (int32 I=0; I<Labels.Num(); ++I)
    {
        if (Query.IsEmpty() || Labels[I].Contains(Query,ESearchCase::IgnoreCase))
        { Catalogue->AddOption(Labels[I]); FilteredIndices.Add(I); }
    }
    const int32 Current=Pawn->Workshop->GetCatalogueIndex();
    if (FilteredIndices.Contains(Current)) { Catalogue->SetSelectedOption(Labels[Current]); }
}
void UMachineWorkshopWidget::RefreshStatus()
{
    if (!Stats || !IsValid(Pawn) || !IsValid(Pawn->Workshop)) { return; }
    auto* W=Pawn->Workshop.Get();
    const bool bEdit=W->IsEditing(); const bool bBuild=Pawn->IsBuildMode();
    Stats->SetText(FText::FromString(FString::Printf(TEXT("Mode: %s\nParts: %d | Selected: %d\nLinks: %d | Mass: %.1f kg\nGrid: %s | Snap: %s\nSockets: %s | Matches: %d/%d"),
        bEdit?TEXT("EDIT"):bBuild?TEXT("BUILD"):TEXT("SELECT"),W->GetDesignPartCount(),W->GetSelectedPartCount(),W->GetConnectionCount(),W->GetTotalMassKg(),W->IsGridSnapEnabled()?TEXT("ON"):TEXT("OFF"),W->IsSocketSnapEnabled()?TEXT("ON"):TEXT("OFF"),W->bShowSocketDebug?TEXT("ON"):TEXT("OFF"),FilteredIndices.Num(),Labels.Num())));
    const bool bSelection=!bEdit && !bBuild && W->GetSelectedPartCount()>0;
    MoveButton->SetIsEnabled(bSelection); DuplicateButton->SetIsEnabled(bSelection); DeleteButton->SetIsEnabled(bSelection);
    UndoButton->SetIsEnabled(!bEdit && W->CanUndoWorkshop()); RedoButton->SetIsEnabled(!bEdit && W->CanRedoWorkshop());
    Catalogue->SetIsEnabled(!bEdit);
    const bool bStorageReady=!bEdit && !bBuild && SaveName && !SaveName->GetText().ToString().IsEmpty();
    if (SaveButton) { SaveButton->SetIsEnabled(bStorageReady); }
    if (LoadButton) { LoadButton->SetIsEnabled(bStorageReady && ConfirmReplace && ConfirmReplace->IsChecked()); }
    if (BackupButton) { BackupButton->SetIsEnabled(bStorageReady && ConfirmReplace && ConfirmReplace->IsChecked()); }
}
void UMachineWorkshopWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry,DeltaSeconds);
    RefreshElapsed+=DeltaSeconds;
    if (RefreshElapsed<0.2f) { return; } RefreshElapsed=0;
    if (Catalogue && IsValid(Pawn) && IsValid(Pawn->Workshop))
    {
        if (Labels!=Pawn->Workshop->GetCatalogueLabels()) { RefreshCatalogue(); }
        const int32 Index=Pawn->Workshop->GetCatalogueIndex();
        if (!Catalogue->IsOpen() && FilteredIndices.Contains(Index) && Catalogue->GetSelectedOption()!=Labels[Index])
        { TGuardValue<bool> Guard(bRefreshing,true); Catalogue->SetSelectedOption(Labels[Index]); }
    }
    RefreshStatus();
}
void UMachineWorkshopWidget::SearchChanged(const FText& Text) { RefreshCatalogue(); RefreshStatus(); }
void UMachineWorkshopWidget::PartChanged(FString Item, ESelectInfo::Type SelectionType)
{
    if (bRefreshing || SelectionType==ESelectInfo::Direct || !IsValid(Pawn)) { return; }
    const int32 Index=Labels.IndexOfByKey(Item);
    if (FilteredIndices.Contains(Index)) { Pawn->ChoosePartForBuild(Index); }
    UWidgetBlueprintLibrary::SetFocusToGameViewport(); RefreshStatus();
}
void UMachineWorkshopWidget::BuildClicked() { if (IsValid(Pawn)) { Pawn->ToggleWorkshopBuild(); } UWidgetBlueprintLibrary::SetFocusToGameViewport(); RefreshStatus(); }
void UMachineWorkshopWidget::MoveClicked() { if (IsValid(Pawn)) { Pawn->WorkshopMove(); } UWidgetBlueprintLibrary::SetFocusToGameViewport(); RefreshStatus(); }
void UMachineWorkshopWidget::DuplicateClicked() { if (IsValid(Pawn)) { Pawn->WorkshopDuplicate(); } UWidgetBlueprintLibrary::SetFocusToGameViewport(); RefreshStatus(); }
void UMachineWorkshopWidget::DeleteClicked() { if (IsValid(Pawn)) { Pawn->WorkshopDelete(); } UWidgetBlueprintLibrary::SetFocusToGameViewport(); RefreshStatus(); }
void UMachineWorkshopWidget::UndoClicked() { if (IsValid(Pawn)) { Pawn->WorkshopUndo(); } UWidgetBlueprintLibrary::SetFocusToGameViewport(); RefreshStatus(); }
void UMachineWorkshopWidget::RedoClicked() { if (IsValid(Pawn)) { Pawn->WorkshopRedo(); } UWidgetBlueprintLibrary::SetFocusToGameViewport(); RefreshStatus(); }
void UMachineWorkshopWidget::GridClicked() { if (IsValid(Pawn)) { Pawn->WorkshopGrid(); } UWidgetBlueprintLibrary::SetFocusToGameViewport(); RefreshStatus(); }
void UMachineWorkshopWidget::SnapClicked() { if (IsValid(Pawn)) { Pawn->WorkshopSocketSnap(); } UWidgetBlueprintLibrary::SetFocusToGameViewport(); RefreshStatus(); }
void UMachineWorkshopWidget::DebugClicked() { if (IsValid(Pawn)) { Pawn->WorkshopSocketDebug(); } UWidgetBlueprintLibrary::SetFocusToGameViewport(); RefreshStatus(); }
void UMachineWorkshopWidget::CancelClicked() { if (IsValid(Pawn)) { Pawn->WorkshopCancel(); } UWidgetBlueprintLibrary::SetFocusToGameViewport(); RefreshStatus(); }

void UMachineWorkshopWidget::SaveNameChanged(const FText& Text)
{
    if (ConfirmReplace) { ConfirmReplace->SetIsChecked(false); }
    RefreshStatus();
}
void UMachineWorkshopWidget::ConfirmChanged(bool bChecked) { RefreshStatus(); }
void UMachineWorkshopWidget::SaveClicked() { RunStorage(false,false); }
void UMachineWorkshopWidget::LoadClicked() { RunStorage(true,false); }
void UMachineWorkshopWidget::BackupClicked() { RunStorage(true,true); }
void UMachineWorkshopWidget::RunStorage(bool bLoad, bool bBackup)
{
    if (!IsValid(Pawn) || !IsValid(Pawn->Workshop) || !SaveName || !StorageStatus) { return; }
    if (Pawn->IsBuildMode() || Pawn->Workshop->IsEditing()) { return; }
    if (bLoad && (!ConfirmReplace || !ConfirmReplace->IsChecked())) { return; }
    const FString Name=SaveName->GetText().ToString();
    const auto Result=bLoad ? Pawn->Workshop->LoadWorkshopDesign(Name,bBackup) : Pawn->Workshop->SaveWorkshopDesign(Name);
    if (ConfirmReplace) { ConfirmReplace->SetIsChecked(false); }
    const TCHAR* Operation=bBackup?TEXT("Load backup"):bLoad?TEXT("Load"):TEXT("Save");
    const TCHAR* Outcome=Result.IsSuccess()?(Result.HasWarnings()?TEXT("WARNING"):TEXT("PASS")):TEXT("FAIL");
    const FString Summary=FString::Printf(TEXT("%s: %s\n%s"),Operation,Outcome,*Result.Message.ToString());
    StorageStatus->SetText(FText::FromString(Summary));
    UE_LOG(LogTemp,Display,TEXT("Workshop persistence %s; file=%s; recovery=%s; backupUpdated=%d; backupPreserved=%d"),*Summary,*Result.FilePath,*Result.RecoveryFilePath,Result.bBackupUpdated,Result.bBackupPreserved);
    UWidgetBlueprintLibrary::SetFocusToGameViewport();
    RefreshStatus();
}

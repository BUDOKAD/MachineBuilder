#include "Workshop/Camera/MachineWorkshopPawn.h"
#include "Workshop/Visuals/MachineWorkshopActor.h"
#include "Workshop/UI/MachineWorkshopWidget.h"
#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"
#include "Framework/Commands/InputChord.h"
#include "Math/RotationMatrix.h"

AMachineWorkshopPawn::AMachineWorkshopPawn()
{
    PrimaryActorTick.bCanEverTick = true;
    AutoPossessPlayer = EAutoReceiveInput::Player0;
    Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
    SetRootComponent(Pivot);
    Boom = CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
    Boom->SetupAttachment(Pivot);
    Boom->TargetArmLength = 1000;
    Boom->SetRelativeRotation(FRotator(-35,-45,0));
    Boom->bDoCollisionTest = false;
    Boom->bUsePawnControlRotation = false;
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(Boom, USpringArmComponent::SocketName);
    Camera->bUsePawnControlRotation = false;
}
void AMachineWorkshopPawn::BeginPlay()
{
    Super::BeginPlay();
    if (!IsValid(Workshop))
    {
        for (TActorIterator<AMachineWorkshopActor> It(GetWorld()); It; ++It)
        {
            if (Workshop) { Workshop=nullptr; break; }
            Workshop=*It;
        }
    }
    if (IsValid(Workshop)) { SetActorLocation(Workshop->GetActorLocation()+FVector(75,0,50)); }
    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        PC->bShowMouseCursor = true;
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        PC->SetInputMode(Mode);
    }
}
void AMachineWorkshopPawn::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &AMachineWorkshopPawn::ZoomIn);
    Input->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &AMachineWorkshopPawn::ZoomOut);
    Input->BindKey(EKeys::P, IE_Pressed, this, &AMachineWorkshopPawn::TogglePreview);
    Input->BindKey(EKeys::Tab, IE_Pressed, this, &AMachineWorkshopPawn::NextPreview);
    Input->BindKey(EKeys::Escape, IE_Pressed, this, &AMachineWorkshopPawn::CancelPreview);
    Input->BindKey(EKeys::R, IE_Pressed, this, &AMachineWorkshopPawn::RotatePreview);
    Input->BindKey(EKeys::T, IE_Pressed, this, &AMachineWorkshopPawn::RotatePreviewPitch);
    Input->BindKey(EKeys::F, IE_Pressed, this, &AMachineWorkshopPawn::RotatePreviewRoll);
    Input->BindKey(EKeys::C, IE_Pressed, this, &AMachineWorkshopPawn::RotateSnapTwist);
    Input->BindKey(EKeys::PageUp, IE_Pressed, this, &AMachineWorkshopPawn::RaisePlacementPlane);
    Input->BindKey(EKeys::PageDown, IE_Pressed, this, &AMachineWorkshopPawn::LowerPlacementPlane);
    Input->BindKey(EKeys::V, IE_Pressed, this, &AMachineWorkshopPawn::ToggleSurfacePlacement);
    Input->BindKey(EKeys::B, IE_Pressed, this, &AMachineWorkshopPawn::ToggleSocketDebug);
    Input->BindKey(EKeys::G, IE_Pressed, this, &AMachineWorkshopPawn::ToggleGrid);
    Input->BindKey(EKeys::H, IE_Pressed, this, &AMachineWorkshopPawn::ToggleSocketSnap);
    Input->BindKey(EKeys::Delete, IE_Pressed, this, &AMachineWorkshopPawn::DeleteSelected);
    Input->BindKey(FInputChord(EKeys::Z, false, true, false, false), IE_Pressed, this, &AMachineWorkshopPawn::UndoEdit);
    Input->BindKey(FInputChord(EKeys::Y, false, true, false, false), IE_Pressed, this, &AMachineWorkshopPawn::RedoEdit);
    Input->BindKey(EKeys::M, IE_Pressed, this, &AMachineWorkshopPawn::BeginMove);
    Input->BindKey(FInputChord(EKeys::D, false, true, false, false), IE_Pressed, this, &AMachineWorkshopPawn::BeginDuplicate);
    Input->BindKey(EKeys::X, IE_Pressed, this, &AMachineWorkshopPawn::EditAxisX);
    Input->BindKey(EKeys::Y, IE_Pressed, this, &AMachineWorkshopPawn::EditAxisY);
    Input->BindKey(EKeys::Z, IE_Pressed, this, &AMachineWorkshopPawn::EditAxisZ);
    Input->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AMachineWorkshopPawn::CancelEditing);
    Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AMachineWorkshopPawn::PickPart);
}
void AMachineWorkshopPawn::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC || !PC->IsLocalController()) { return; }
    if (bShowWorkshopUI && !bWidgetAttempted && IsValid(Workshop))
    {
        bWidgetAttempted=true;
        UClass* Class=WorkshopWidgetClass ? WorkshopWidgetClass.Get() : UMachineWorkshopWidget::StaticClass();
        WorkshopWidget=CreateWidget<UMachineWorkshopWidget>(PC, Class);
        if (WorkshopWidget) { WorkshopWidget->InitializeWorkshop(this); WorkshopWidget->AddToViewport(); }
    }
    if (WorkshopWidget && WorkshopWidget->BlocksWorldInput()) { return; }
    float DX=0, DY=0;
    PC->GetInputMouseDelta(DX,DY);
    FRotator Rotation = Boom->GetRelativeRotation();
    if (PC->IsInputKeyDown(EKeys::RightMouseButton))
    {
        Rotation.Yaw = FRotator::NormalizeAxis(Rotation.Yaw+DX*0.25);
        Rotation.Pitch = FMath::Clamp(Rotation.Pitch-DY*0.25, -85.0, 80.0);
        Boom->SetRelativeRotation(Rotation);
    }
    const FRotationMatrix Planar(FRotator(0,Rotation.Yaw+GetActorRotation().Yaw,0));
    const FVector Forward = Planar.GetUnitAxis(EAxis::X);
    const FVector Right = Planar.GetUnitAxis(EAxis::Y);
    FVector Move = Forward*(int32(PC->IsInputKeyDown(EKeys::W))-int32(PC->IsInputKeyDown(EKeys::S)))
                 + Right*(int32(PC->IsInputKeyDown(EKeys::D))-int32(PC->IsInputKeyDown(EKeys::A)));
    Move += FVector::UpVector*(int32(PC->IsInputKeyDown(EKeys::E))-int32(PC->IsInputKeyDown(EKeys::Q)));
    AddActorWorldOffset(Move.GetClampedToMaxSize(1.0)*600.0*FMath::Min(DeltaSeconds,0.1f));
    if (PC->IsInputKeyDown(EKeys::MiddleMouseButton))
    { AddActorWorldOffset((-Right*DX+Forward*DY)*Boom->TargetArmLength*0.0015); }
    if (IsValid(Workshop) && Workshop->IsEditing())
    {
        FVector Origin, Direction;
        if (PC->DeprojectMousePositionToWorld(Origin,Direction)) { Workshop->UpdateEditRay(Origin,Direction); }
    }
    if (IsValid(Workshop) && bPreview)
    {
        FVector Origin, Direction;
        if (!PC->IsInputKeyDown(EKeys::RightMouseButton) && PC->DeprojectMousePositionToWorld(Origin,Direction))
        { Workshop->SetPreviewEnabled(true); Workshop->UpdatePreviewRay(Origin,Direction); }
        else { Workshop->SetPreviewEnabled(false); }
    }
}
void AMachineWorkshopPawn::ZoomIn() { if (WorkshopWidget && WorkshopWidget->BlocksWorldInput()) { return; } Boom->TargetArmLength = FMath::Clamp(Boom->TargetArmLength*0.85f,200.f,5000.f); }
void AMachineWorkshopPawn::ZoomOut() { if (WorkshopWidget && WorkshopWidget->BlocksWorldInput()) { return; } Boom->TargetArmLength = FMath::Clamp(Boom->TargetArmLength/0.85f,200.f,5000.f); }
void AMachineWorkshopPawn::TogglePreview()
{
    if (IsValid(Workshop) && Workshop->IsEditing()) { Workshop->CancelTransformEdit(); return; }
    bPreview = !bPreview;
    if (IsValid(Workshop)) { Workshop->SetPreviewEnabled(bPreview); }
}
void AMachineWorkshopPawn::NextPreview() { if (IsValid(Workshop)) { Workshop->CyclePreview(); } }
void AMachineWorkshopPawn::PickPart()
{
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (WorkshopWidget && WorkshopWidget->BlocksWorldInput()) { return; }
    if (!PC || !IsValid(Workshop) || PC->IsInputKeyDown(EKeys::RightMouseButton) || PC->IsInputKeyDown(EKeys::MiddleMouseButton)) { return; }
    if (Workshop->IsEditing()) { Workshop->CommitTransformEdit(); return; }
    if (bPreview)
    {
        FVector Origin, Direction;
        if (PC->DeprojectMousePositionToWorld(Origin, Direction))
        {
            Workshop->SetPreviewEnabled(true);
            Workshop->UpdatePreviewRay(Origin, Direction);
            Workshop->PlacePreview();
        }
        return;
    }
    FHitResult Hit;
    const bool bAdditive = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
    if (PC->GetHitResultUnderCursor(ECC_Visibility,false,Hit) && Workshop->SelectHitComponent(Hit.GetComponent(),bAdditive)) { return; }
    if (!bAdditive) { Workshop->ClearSelection(); }
}

void AMachineWorkshopPawn::CancelPreview()
{
    CancelEditing();
    bPreview = false;
    if (IsValid(Workshop)) { Workshop->SetPreviewEnabled(false); }
}
void AMachineWorkshopPawn::RotatePreview() { if (IsValid(Workshop) && Workshop->IsEditing()) { Workshop->RotateEdit(FVector::UpVector); return; } if (bPreview && IsValid(Workshop)) { Workshop->RotatePreview(); } }
void AMachineWorkshopPawn::ToggleGrid() { if (IsValid(Workshop)) { Workshop->ToggleGrid(); } }
void AMachineWorkshopPawn::ToggleSocketSnap() { if (IsValid(Workshop)) { Workshop->ToggleSocketSnap(); } }
void AMachineWorkshopPawn::DeleteSelected() { if (!bPreview && IsValid(Workshop) && !Workshop->IsEditing()) { Workshop->DeleteSelected(); } }
void AMachineWorkshopPawn::UndoEdit() { if (IsValid(Workshop)) { if (Workshop->IsEditing()) { Workshop->CancelTransformEdit(); return; } Workshop->UndoEdit(); } }
void AMachineWorkshopPawn::RedoEdit() { if (IsValid(Workshop)) { if (Workshop->IsEditing()) { Workshop->CancelTransformEdit(); return; } Workshop->RedoEdit(); } }

void AMachineWorkshopPawn::RotatePreviewPitch() { if (IsValid(Workshop) && Workshop->IsEditing()) { Workshop->RotateEdit(FVector::RightVector); return; } if (bPreview && IsValid(Workshop)) { Workshop->RotatePreviewPitch(); } }
void AMachineWorkshopPawn::RotatePreviewRoll() { if (IsValid(Workshop) && Workshop->IsEditing()) { Workshop->RotateEdit(FVector::ForwardVector); return; } if (bPreview && IsValid(Workshop)) { Workshop->RotatePreviewRoll(); } }
void AMachineWorkshopPawn::RotateSnapTwist() { if (IsValid(Workshop) && Workshop->IsEditing()) { Workshop->SnapEdit(); return; } if (bPreview && IsValid(Workshop)) { Workshop->RotateSnapTwist(); } }
void AMachineWorkshopPawn::RaisePlacementPlane() { if (IsValid(Workshop) && Workshop->IsEditing()) { Workshop->NudgeEdit(1); return; } if (IsValid(Workshop)) { Workshop->RaisePlacementPlane(); } }
void AMachineWorkshopPawn::LowerPlacementPlane() { if (IsValid(Workshop) && Workshop->IsEditing()) { Workshop->NudgeEdit(-1); return; } if (IsValid(Workshop)) { Workshop->LowerPlacementPlane(); } }
void AMachineWorkshopPawn::ToggleSurfacePlacement() { if (IsValid(Workshop)) { Workshop->ToggleSurfacePlacement(); } }
void AMachineWorkshopPawn::ToggleSocketDebug() { if (IsValid(Workshop)) { Workshop->ToggleSocketDebug(); } }

void AMachineWorkshopPawn::BeginMove() { if (!bPreview && IsValid(Workshop)) { Workshop->BeginTransformEdit(false); } }
void AMachineWorkshopPawn::BeginDuplicate() { if (!bPreview && IsValid(Workshop)) { Workshop->BeginTransformEdit(true); } }
void AMachineWorkshopPawn::CancelEditing() { if (IsValid(Workshop) && Workshop->IsEditing()) { Workshop->CancelTransformEdit(); } }
void AMachineWorkshopPawn::EditAxisX() { if (IsValid(Workshop)) { Workshop->SetEditAxis(1); } }
void AMachineWorkshopPawn::EditAxisY() { if (IsValid(Workshop)) { Workshop->SetEditAxis(2); } }
void AMachineWorkshopPawn::EditAxisZ() { if (IsValid(Workshop)) { Workshop->SetEditAxis(3); } }

void AMachineWorkshopPawn::ChoosePartForBuild(int32 Index)
{
    if (IsValid(Workshop) && Workshop->ChooseCataloguePart(Index))
    { bPreview=true; Workshop->SetPreviewEnabled(true); }
}
void AMachineWorkshopPawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (WorkshopWidget) { WorkshopWidget->RemoveFromParent(); WorkshopWidget=nullptr; }
    Super::EndPlay(EndPlayReason);
}

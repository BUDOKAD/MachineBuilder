#include "Workshop/Visuals/MachineWorkshopActor.h"
#include "Data/MachinePartDefinition.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Workshop/Placement/MachineWorkshopPlacementMath.h"
#include "DrawDebugHelpers.h"
#include "Workshop/Core/MachineWorkshopEditMath.h"
#include "Engine/World.h"
#include "Persistence/MachineDesignFileStorage.h"

AMachineWorkshopActor::AMachineWorkshopActor()
{
    PrimaryActorTick.bCanEverTick = true;
    WorkshopRoot = CreateDefaultSubobject<USceneComponent>(TEXT("WorkshopRoot"));
    SetRootComponent(WorkshopRoot);
    Preview = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Preview"));
    Preview->SetupAttachment(WorkshopRoot);
    Preview->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Preview->SetGenerateOverlapEvents(false);
    Preview->SetCastShadow(false);
    Preview->SetVisibility(false);
}

void AMachineWorkshopActor::BeginPlay()
{
    Super::BeginPlay();
    Session = MakeUnique<FMachineWorkshopSession>();
    for (UMachinePartDefinition* Definition : PartDefinitions)
    {
        if (!IsValid(Definition) || !IsValid(Definition->Mesh))
        {
            UE_LOG(LogTemp, Warning, TEXT("Workshop skipped invalid definition or mesh"));
            continue;
        }
        if (AvailableParts.Contains(Definition)) { continue; }
        FString Error;
        if (Registry.RegisterDefinition(Definition, Error)) { AvailableParts.Add(Definition); }
        else { UE_LOG(LogTemp, Warning, TEXT("Workshop definition rejected: %s"), *Error); }
    }
    if (bSeedDemoParts && !AvailableParts.IsEmpty())
    {
        UMachinePartDefinition* Definition = AvailableParts[0];
        const double Spacing = FMath::Max(150.0, Definition->Mesh->GetBounds().BoxExtent.X * 2.0 + 50.0);
        TArray<FMachineDesignCommand> Commands;
        Commands.Add(FMachineDesignCommand::MakeAddNode(Definition->GetDefinitionIdentity(), FTransform(FVector(0,0,50))));
        Commands.Add(FMachineDesignCommand::MakeAddNode(Definition->GetDefinitionIdentity(), FTransform(FVector(Spacing,0,50))));
        if (!Session->ExecuteTransaction(Commands, Registry).IsSuccess())
        { UE_LOG(LogTemp, Warning, TEXT("Workshop demo transaction rejected")); }
    }
    RefreshRepresentation();
    RefreshPreviewMesh();
}

void AMachineWorkshopActor::RefreshRepresentation()
{
    if (!Session) { return; }
    for (auto& Pair : PartMeshes)
    {
        if (IsValid(Pair.Value)) { Pair.Value->DestroyComponent(); }
    }
    PartMeshes.Reset();
    for (const FMachineDesignNode& Node : Session->GetDesign().GetNodes())
    {
        const UMachinePartDefinition* Definition = Registry.FindDefinition(Node.DefinitionIdentity);
        if (!IsValid(Definition) || !IsValid(Definition->Mesh)) { continue; }
        UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
        AddInstanceComponent(Mesh);
        Mesh->SetupAttachment(WorkshopRoot);
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetStaticMesh(Definition->Mesh);
        Mesh->SetRelativeTransform(Node.RelativeTransform);
        Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
        Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->RegisterComponent();
        PartMeshes.Add(Node.DesignNodeID, Mesh);
    }
    RefreshSelection();
}

int32 AMachineWorkshopActor::GetDesignPartCount() const
{
    return Session ? Session->GetDesign().GetNodeCount() : 0;
}
int32 AMachineWorkshopActor::GetSelectedPartCount() const
{
    return Session ? Session->GetSelection().Num() : 0;
}
bool AMachineWorkshopActor::SelectHitComponent(UPrimitiveComponent* Component, bool bAdditive)
{
    if (!Session || !IsValid(Component)) { return false; }
    for (const auto& Pair : PartMeshes)
    {
        if (Pair.Value.Get() == Component)
        {
            const bool bSelected = Session->SelectNode(Pair.Key, bAdditive);
            RefreshSelection();
            return bSelected;
        }
    }
    return false;
}
void AMachineWorkshopActor::ClearSelection()
{
    if (Session) { Session->ClearSelection(); RefreshSelection(); }
}
void AMachineWorkshopActor::RefreshSelection()
{
    if (!Session) { return; }
    for (const auto& Pair : PartMeshes)
    {
        if (IsValid(Pair.Value)) { Pair.Value->SetRenderCustomDepth(Session->GetSelection().Contains(Pair.Key)); }
    }
    UE_LOG(LogTemp, Display, TEXT("Workshop parts=%d selected=%d"), GetDesignPartCount(), GetSelectedPartCount());
}
void AMachineWorkshopActor::RefreshPreviewMesh()
{
    bPlacementReady = false;
    Preview->SetVisibility(false);
    Preview->SetStaticMesh(nullptr);
    if (!AvailableParts.IsValidIndex(PreviewIndex)) { return; }
    Preview->SetStaticMesh(AvailableParts[PreviewIndex]->Mesh);
    if (PreviewMaterial)
    {
        for (int32 I=0; I<Preview->GetNumMaterials(); ++I) { Preview->SetMaterial(I, PreviewMaterial); }
    }
}
void AMachineWorkshopActor::CyclePreview()
{
    if (AvailableParts.IsEmpty()) { return; }
    PreviewIndex = (PreviewIndex+1) % AvailableParts.Num();
    RefreshPreviewMesh();
}
void AMachineWorkshopActor::SetPreviewEnabled(bool bEnabled)
{
    bPreviewEnabled = bEnabled;
    if (!bEnabled) { bPlacementReady = false; Preview->SetVisibility(false); }
}
bool AMachineWorkshopActor::IsSocketOccupied(const FGuid& NodeID, FName SocketName) const
{
    if (!Session) { return false; }
    for (const auto& Edge : Session->GetDesign().GetConnections())
    {
        if ((Edge.NodeA == NodeID && Edge.SocketA == SocketName) ||
            (Edge.NodeB == NodeID && Edge.SocketB == SocketName)) { return true; }
    }
    return false;
}

void AMachineWorkshopActor::UpdatePreviewRay(const FVector& Origin, const FVector& Direction)
{
    bPlacementReady = false;
    SnapNode.Invalidate();
    Preview->SetVisibility(false);
    if (!bPreviewEnabled || !Preview->GetStaticMesh() || !GetWorld()) { return; }
    const FTransform RootTransform = WorkshopRoot->GetComponentTransform();
    const FVector LocalOrigin = RootTransform.InverseTransformPosition(Origin);
    const FVector LocalDirection = RootTransform.InverseTransformVector(Direction);
    if (LocalOrigin.ContainsNaN() || LocalDirection.ContainsNaN() || LocalDirection.IsNearlyZero()) { return; }

    FVector Point = FVector::ZeroVector;
    FVector Normal = FVector::UpVector;
    bool bHitPart = false;
    FGuid HitNode;
    if (bSurfacePlacement)
    {
        FHitResult Hit;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(MachineWorkshopPlacement), false);
        if (GetWorld()->LineTraceSingleByChannel(Hit, Origin, Origin + Direction.GetSafeNormal()*100000.0, ECC_Visibility, Params))
        {
            for (const auto& Pair : PartMeshes)
            {
                if (Pair.Value.Get() == Hit.GetComponent())
                {
                    Point = RootTransform.InverseTransformPosition(Hit.ImpactPoint);
                    Normal = RootTransform.InverseTransformVectorNoScale(Hit.ImpactNormal).GetSafeNormal();
                    HitNode = Pair.Key;
                    bHitPart = !Normal.IsNearlyZero() && !Point.ContainsNaN();
                    break;
                }
            }
        }
    }
    if (!bHitPart)
    {
        if (FMath::Abs(LocalDirection.Z)<KINDA_SMALL_NUMBER || !FMath::IsFinite(PlacementPlaneZ)) { return; }
        const double T = (PlacementPlaneZ - LocalOrigin.Z) / LocalDirection.Z;
        if (!FMath::IsFinite(T) || T<0 || T>100000) { return; }
        Point = LocalOrigin + T*LocalDirection;
        Normal = FVector::UpVector;
        if (bGridSnap && FMath::IsFinite(GridSize) && GridSize >= 1.0f)
        {
            Point.X = FMath::GridSnap(Point.X, double(GridSize));
            Point.Y = FMath::GridSnap(Point.Y, double(GridSize));
        }
    }
    const auto Bounds = Preview->GetStaticMesh()->GetBounds();
    const FQuat Rotation = PreviewRotation.GetNormalized();
    const FVector Position = Point + Normal * MachineWorkshopPlacementMath::SupportOffset(Bounds.Origin, Bounds.BoxExtent, Rotation, Normal);
    const FTransform FreeCandidate(Rotation, Position);
    FTransform Candidate = FreeCandidate;
    if (bSocketSnap && Session && AvailableParts.IsValidIndex(PreviewIndex))
    {
        const auto* Source = AvailableParts[PreviewIndex].Get();
        double BestScore = TNumericLimits<double>::Max();
        const auto& Design = Session->GetDesign();
        for (const auto& Node : Design.GetNodes())
        {
            const auto* Target = Registry.FindDefinition(Node.DefinitionIdentity);
            if (!IsValid(Target)) { continue; }
            for (const auto& B : Target->AttachmentPoints)
            {
                if (B.SocketName.IsNone() || IsSocketOccupied(Node.DesignNodeID, B.SocketName)) { continue; }
                const FVector TargetPosition = Node.RelativeTransform.TransformPosition(B.LocalTransform.GetLocation());
                const FQuat TargetRotation = (Node.RelativeTransform.GetRotation()*B.LocalTransform.GetRotation()).GetNormalized();
                // On an existing surface, do not connect to a different or rear-facing socket.
                if (bHitPart && (Node.DesignNodeID != HitNode || FVector::DotProduct(TargetRotation.GetForwardVector(), Normal) < 0.5)) { continue; }
                for (const auto& A : Source->AttachmentPoints)
                {
                    if (A.SocketName.IsNone() || A.ConnectionType != B.ConnectionType) { continue; }
                    const double Radius = FMath::Min(double(A.SnapRadius), double(B.SnapRadius));
                    const double Distance = FVector::Dist(FreeCandidate.TransformPosition(A.LocalTransform.GetLocation()), TargetPosition);
                    const double CursorDistance = bHitPart ? FVector::Dist(Point, TargetPosition) : Distance;
                    if (!FMath::IsFinite(Radius) || Radius<=0 || !FMath::IsFinite(Distance) || !FMath::IsFinite(CursorDistance) || CursorDistance>Radius) { continue; }
                    const FTransform Mated = MachineWorkshopPlacementMath::MateSockets(A.LocalTransform, TargetPosition, TargetRotation, SnapTwistStep);
                    if (!Mated.IsValid()) { continue; }
                    // Prefer a source socket already close to the target, then minimize rotation change.
                    const double Score = CursorDistance + Distance + Radius*0.25*Rotation.AngularDistance(Mated.GetRotation());
                    if (Score >= BestScore) { continue; }
                    BestScore = Score;
                    Candidate = Mated;
                    SnapNode = Node.DesignNodeID;
                    SnapTargetSocket = B.SocketName;
                    SnapSourceSocket = A.SocketName;
                    SnapType = A.ConnectionType;
                }
            }
        }
    }
    if (!Candidate.IsValid()) { return; }
    Preview->SetRelativeTransform(Candidate);
    Preview->SetVisibility(true);
    bPlacementReady = true;
}

bool AMachineWorkshopActor::PlacePreview()
{
    if (!Session || !bPreviewEnabled || !bPlacementReady || !AvailableParts.IsValidIndex(PreviewIndex)) { return false; }
    const auto Add = FMachineDesignCommand::MakeAddNode(AvailableParts[PreviewIndex]->GetDefinitionIdentity(), Preview->GetRelativeTransform());
    TArray<FMachineDesignCommand> Commands = { Add };
    if (SnapNode.IsValid())
    {
        Commands.Add(FMachineDesignCommand::MakeAddConnection(SnapNode, SnapTargetSocket, Add.Node.DesignNodeID, SnapSourceSocket, SnapType));
    }
    const bool bSuccess = Session->ExecuteTransaction(Commands, Registry).IsSuccess();
    if (!bSuccess) { UE_LOG(LogTemp, Warning, TEXT("Workshop placement transaction rejected")); }
    bPlacementReady = false;
    if (bSuccess) { RefreshRepresentation(); }
    UE_LOG(LogTemp, Display, TEXT("Workshop placement success=%d snapped=%d links=%d"), bSuccess, SnapNode.IsValid(), Session->GetDesign().GetConnectionCount());
    return bSuccess;
}
void AMachineWorkshopActor::RotatePreview()
{
    PreviewRotation = (FQuat(FVector::UpVector, UE_PI/2.0)*PreviewRotation).GetNormalized();
    bPlacementReady = false;
}
void AMachineWorkshopActor::RotatePreviewPitch()
{
    PreviewRotation = (FQuat(FVector::RightVector, UE_PI/2.0)*PreviewRotation).GetNormalized();
    bPlacementReady = false;
}
void AMachineWorkshopActor::RotatePreviewRoll()
{
    PreviewRotation = (FQuat(FVector::ForwardVector, UE_PI/2.0)*PreviewRotation).GetNormalized();
    bPlacementReady = false;
}
void AMachineWorkshopActor::RotateSnapTwist()
{
    SnapTwistStep = (SnapTwistStep+1)%4;
    bPlacementReady = false;
    UE_LOG(LogTemp, Display, TEXT("Workshop socket twist=%d"), SnapTwistStep*90);
}
void AMachineWorkshopActor::ChangePlacementPlane(double Direction)
{
    const double Step = FMath::IsFinite(GridSize) && GridSize>=1.0f ? GridSize : 25.0;
    PlacementPlaneZ = static_cast<float>(FMath::Clamp(double(PlacementPlaneZ)+Direction*Step,-10000.0,10000.0));
    bPlacementReady = false;
    UE_LOG(LogTemp, Display, TEXT("Workshop placement plane Z=%.1f"), PlacementPlaneZ);
}
void AMachineWorkshopActor::RaisePlacementPlane() { ChangePlacementPlane(1); }
void AMachineWorkshopActor::LowerPlacementPlane() { ChangePlacementPlane(-1); }
void AMachineWorkshopActor::ToggleSurfacePlacement()
{
    bSurfacePlacement = !bSurfacePlacement;
    bPlacementReady = false;
    UE_LOG(LogTemp, Display, TEXT("Workshop surface placement=%d"), bSurfacePlacement);
}
void AMachineWorkshopActor::ToggleSocketDebug()
{
    bShowSocketDebug = !bShowSocketDebug;
    UE_LOG(LogTemp, Display, TEXT("Workshop socket debug=%d"), bShowSocketDebug);
}
void AMachineWorkshopActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bShowSocketDebug) { DrawSocketDebug(); }
}
void AMachineWorkshopActor::DrawSocketDebug() const
{
#if ENABLE_DRAW_DEBUG
    if (!Session || !GetWorld()) { return; }
    const FTransform Root = WorkshopRoot->GetComponentTransform();
    auto DrawPoint = [this, &Root](const FMachineAttachmentPoint& Socket, const FTransform& Part, const FColor& Color)
    {
        const FVector P = Root.TransformPosition(Part.TransformPosition(Socket.LocalTransform.GetLocation()));
        const FQuat Q = (Root.GetRotation()*Part.GetRotation()*Socket.LocalTransform.GetRotation()).GetNormalized();
        DrawDebugSphere(GetWorld(), P, 4.0f, 8, Color, false, 0.0f, 0, 1.0f);
        DrawDebugDirectionalArrow(GetWorld(), P, P+Q.GetForwardVector()*25.0, 6.0f, Color, false, 0.0f, 0, 1.5f);
        DrawDebugLine(GetWorld(), P, P+Q.GetUpVector()*15.0, FColor::Blue, false, 0.0f, 0, 1.0f);
    };
    for (const auto& Node : Session->GetDesign().GetNodes())
    {
        const auto* Definition = Registry.FindDefinition(Node.DefinitionIdentity);
        if (!IsValid(Definition)) { continue; }
        for (const auto& Socket : Definition->AttachmentPoints)
        {
            const FColor Color = SnapNode==Node.DesignNodeID && SnapTargetSocket==Socket.SocketName && bPlacementReady
                ? FColor::Yellow : IsSocketOccupied(Node.DesignNodeID, Socket.SocketName) ? FColor::Red : FColor::Green;
            DrawPoint(Socket, EditTargets.Contains(Node.DesignNodeID) && !bEditDuplicate ? EditTargets.FindChecked(Node.DesignNodeID) : Node.RelativeTransform, Color);
        }
    }
    if (bPreviewEnabled && bPlacementReady && AvailableParts.IsValidIndex(PreviewIndex))
    {
        for (const auto& Socket : AvailableParts[PreviewIndex]->AttachmentPoints)
        { DrawPoint(Socket, Preview->GetRelativeTransform(), FColor::Cyan); }
    }
#endif
}
void AMachineWorkshopActor::ToggleGrid()
{
    bGridSnap = !bGridSnap;
    bPlacementReady = false;
    UE_LOG(LogTemp, Display, TEXT("Workshop grid=%d"), bGridSnap);
}
void AMachineWorkshopActor::ToggleSocketSnap()
{
    bSocketSnap = !bSocketSnap;
    bPlacementReady = false;
    UE_LOG(LogTemp, Display, TEXT("Workshop socket snap=%d"), bSocketSnap);
}
void AMachineWorkshopActor::DeleteSelected()
{
    if (!Session || Session->GetSelection().IsEmpty()) { return; }
    TArray<FMachineDesignCommand> Commands;
    for (const FGuid& ID : Session->GetSelection()) { Commands.Add(FMachineDesignCommand::MakeRemoveNode(ID)); }
    if (Session->ExecuteTransaction(Commands, Registry).IsSuccess()) { bPlacementReady = false; RefreshRepresentation(); }
    else { UE_LOG(LogTemp, Warning, TEXT("Workshop delete rejected")); }
}
void AMachineWorkshopActor::UndoEdit()
{
    if (Session && Session->Undo()) { bPlacementReady = false; RefreshRepresentation(); }
}
void AMachineWorkshopActor::RedoEdit()
{
    if (Session && Session->Redo()) { bPlacementReady = false; RefreshRepresentation(); }
}


bool AMachineWorkshopActor::BeginTransformEdit(bool bDuplicate)
{
    if (!Session || IsEditing() || Session->GetSelection().IsEmpty()) { return false; }
    SetPreviewEnabled(false);
    EditPivot = FVector::ZeroVector;
    for (const FGuid& ID : Session->GetSelection())
    {
        const auto* Node = Session->GetDesign().FindNode(ID);
        if (!Node || !PartMeshes.Contains(ID) || !IsValid(PartMeshes.FindChecked(ID))) { EditOriginals.Reset(); return false; }
        EditOriginals.Add(ID, Node->RelativeTransform); EditPivot += Node->RelativeTransform.GetLocation();
    }
    EditPivot /= EditOriginals.Num();
    EditOffset = FVector::ZeroVector; EditRotation = FQuat::Identity;
    EditAxis = 0; bEditRayAnchored = false; bEditDuplicate = bDuplicate; ClearEditSnap();
    if (bDuplicate)
    {
        EditOffset.X = 150.0;
        for (const auto& Pair : EditOriginals)
        {
            auto* Original = PartMeshes.FindChecked(Pair.Key).Get();
            auto* Ghost = NewObject<UStaticMeshComponent>(this);
            AddInstanceComponent(Ghost); Ghost->SetupAttachment(WorkshopRoot);
            Ghost->SetMobility(EComponentMobility::Movable); Ghost->SetStaticMesh(Original->GetStaticMesh());
            for (int32 I=0; I<Original->GetNumMaterials(); ++I) { Ghost->SetMaterial(I, Original->GetMaterial(I)); }
            Ghost->SetCollisionEnabled(ECollisionEnabled::NoCollision); Ghost->SetGenerateOverlapEvents(false);
            Ghost->RegisterComponent(); EditGhosts.Add(Ghost); EditGhostIDs.Add(Pair.Key);
        }
    }
    RefreshEditPreview();
    UE_LOG(LogTemp, Display, TEXT("Workshop edit started duplicate=%d parts=%d"), bDuplicate, EditOriginals.Num());
    return true;
}
void AMachineWorkshopActor::RefreshEditPreview()
{
    for (const auto& Pair : EditOriginals)
    {
        const FTransform T = MBWorkshopEditMath::ApplyRigidDelta(Pair.Value, EditPivot, EditOffset, EditRotation);
        EditTargets.Add(Pair.Key,T);
        if (!bEditDuplicate && IsValid(PartMeshes.FindRef(Pair.Key))) { PartMeshes.FindChecked(Pair.Key)->SetRelativeTransform(T); }
    }
    for (int32 I=0; I<EditGhosts.Num(); ++I)
    { if (IsValid(EditGhosts[I])) { EditGhosts[I]->SetRelativeTransform(EditTargets.FindChecked(EditGhostIDs[I])); } }
}
void AMachineWorkshopActor::UpdateEditRay(const FVector& Origin, const FVector& Direction)
{
    if (!IsEditing() || EditAxis==3 || EditSnapTarget.IsValid()) { return; }
    const FTransform Root = WorkshopRoot->GetComponentTransform();
    const FVector O = Root.InverseTransformPosition(Origin), D = Root.InverseTransformVector(Direction);
    if (O.ContainsNaN() || D.ContainsNaN() || FMath::Abs(D.Z)<KINDA_SMALL_NUMBER) { return; }
    const double T = (EditPivot.Z+EditOffset.Z-O.Z)/D.Z;
    if (!FMath::IsFinite(T) || T<0 || T>100000) { return; }
    const FVector P = O + D*T;
    if (!bEditRayAnchored) { EditRayAnchor=P; EditAnchorOffset=EditOffset; bEditRayAnchored=true; return; }
    FVector Delta=P-EditRayAnchor; Delta.Z=0;
    if (EditAxis==1) { Delta.Y=0; } else if (EditAxis==2) { Delta.X=0; }
    if (bGridSnap && FMath::IsFinite(GridSize) && GridSize>=1.0f)
    { Delta.X=FMath::GridSnap(Delta.X,double(GridSize)); Delta.Y=FMath::GridSnap(Delta.Y,double(GridSize)); }
    EditOffset=EditAnchorOffset+Delta; RefreshEditPreview();
}
void AMachineWorkshopActor::SetEditAxis(int32 Axis)
{
    if (!IsEditing()) { return; }
    ClearEditSnap(); EditAxis=EditAxis==Axis?0:Axis; bEditRayAnchored=false;
    UE_LOG(LogTemp, Display, TEXT("Workshop edit axis=%d (0=XY 1=X 2=Y 3=Z)"),EditAxis);
}
void AMachineWorkshopActor::NudgeEdit(double Sign)
{
    if (!IsEditing()) { return; }
    const double Step=FMath::IsFinite(GridSize)&&GridSize>=1.0f?GridSize:25.0;
    ClearEditSnap(); EditOffset.Z+=Sign*Step; bEditRayAnchored=false; RefreshEditPreview();
}
void AMachineWorkshopActor::RotateEdit(const FVector& Axis)
{
    if (!IsEditing()) { return; }
    ClearEditSnap(); bEditRayAnchored=false; EditRotation=(FQuat(Axis,UE_PI/2.0)*EditRotation).GetNormalized(); RefreshEditPreview();
}
void AMachineWorkshopActor::SnapEdit()
{
    if (!Session || EditOriginals.Num()!=1) { UE_LOG(LogTemp,Display,TEXT("Workshop edit snap requires one part")); return; }
    const FGuid ID=EditOriginals.CreateConstIterator().Key();
    const auto* Node=Session->GetDesign().FindNode(ID);
    if (!Node) { return; }
    const auto* Source=Registry.FindDefinition(Node->DefinitionIdentity);
    if (!IsValid(Source)) { return; }
    const FTransform Current=EditTargets.FindChecked(ID);
    if (!Current.GetScale3D().Equals(FVector::OneVector)) { return; }
    double Best=TNumericLimits<double>::Max(); FTransform BestTransform;
    FGuid TargetID; FName SourceName=NAME_None,TargetName=NAME_None; EConnectionType Type=EConnectionType::Structural;
    for (const auto& Other : Session->GetDesign().GetNodes())
    {
        if (Other.DesignNodeID==ID) { continue; }
        const auto* Target=Registry.FindDefinition(Other.DefinitionIdentity);
        if (!IsValid(Target)) { continue; }
        for (const auto& B : Target->AttachmentPoints)
        {
            if (B.SocketName.IsNone() || IsSocketOccupied(Other.DesignNodeID,B.SocketName)) { continue; }
            const FVector P=Other.RelativeTransform.TransformPosition(B.LocalTransform.GetLocation());
            const FQuat Q=(Other.RelativeTransform.GetRotation()*B.LocalTransform.GetRotation()).GetNormalized();
            for (const auto& A : Source->AttachmentPoints)
            {
                if (A.SocketName.IsNone() || A.ConnectionType!=B.ConnectionType) { continue; }
                const double Radius=FMath::Min(double(A.SnapRadius),double(B.SnapRadius));
                const double Distance=FVector::Dist(Current.TransformPosition(A.LocalTransform.GetLocation()),P);
                if (!FMath::IsFinite(Radius) || Radius<=0 || !FMath::IsFinite(Distance) || Distance>Radius) { continue; }
                for (int32 Twist=0;Twist<4;++Twist)
                {
                    const FTransform Mated=MachineWorkshopPlacementMath::MateSockets(A.LocalTransform,P,Q,Twist);
                    if (!Mated.IsValid()) { continue; }
                    const double Score=Distance+Radius*0.25*Current.GetRotation().AngularDistance(Mated.GetRotation());
                    if (Score>=Best) { continue; }
                    Best=Score; BestTransform=Mated; TargetID=Other.DesignNodeID; SourceName=A.SocketName; TargetName=B.SocketName; Type=A.ConnectionType;
                }
            }
        }
    }
    if (!TargetID.IsValid()) { UE_LOG(LogTemp,Display,TEXT("Workshop edit snap: no free compatible socket in range")); return; }
    EditOffset=BestTransform.GetLocation()-EditPivot;
    EditRotation=(BestTransform.GetRotation()*EditOriginals.FindChecked(ID).GetRotation().Inverse()).GetNormalized();
    EditSnapTarget=TargetID; EditSnapSourceSocket=SourceName; EditSnapTargetSocket=TargetName; EditSnapType=Type;
    RefreshEditPreview();
    UE_LOG(LogTemp,Display,TEXT("Workshop edit snap ready: %s -> %s"),*SourceName.ToString(),*TargetName.ToString());
}
void AMachineWorkshopActor::CancelTransformEdit()
{
    for (const auto& Pair : EditOriginals)
    { if (IsValid(PartMeshes.FindRef(Pair.Key))) { PartMeshes.FindChecked(Pair.Key)->SetRelativeTransform(Pair.Value); } }
    for (UStaticMeshComponent* Ghost : EditGhosts) { if (IsValid(Ghost)) { Ghost->DestroyComponent(); } }
    EditGhosts.Reset(); EditGhostIDs.Reset(); EditOriginals.Reset(); EditTargets.Reset(); bEditRayAnchored=false; ClearEditSnap();
}
bool AMachineWorkshopActor::CommitTransformEdit()
{
    if (!Session || !IsEditing()) { return false; }
    TArray<FMachineDesignCommand> Commands; TArray<FGuid> NewSelection;
    const bool bDuplicate=bEditDuplicate;
    if (!MBWorkshopEditMath::BuildCommands(Session->GetDesign(), EditTargets, bDuplicate, Commands, NewSelection))
    { CancelTransformEdit(); UE_LOG(LogTemp,Display,TEXT("Workshop edit unchanged or invalid")); return false; }
    if (EditSnapTarget.IsValid() && EditOriginals.Num()==1)
    {
        const FGuid SourceID=bDuplicate ? NewSelection[0] : EditOriginals.CreateConstIterator().Key();
        Commands.Add(FMachineDesignCommand::MakeAddConnection(EditSnapTarget,EditSnapTargetSocket,SourceID,EditSnapSourceSocket,EditSnapType));
    }
    const bool bSuccess=Session->ExecuteTransaction(Commands,Registry).IsSuccess();
    CancelTransformEdit();
    if (bSuccess)
    {
        if (bDuplicate) { Session->ClearSelection(); for (const FGuid& ID : NewSelection) { Session->SelectNode(ID,true); } }
        RefreshRepresentation();
    }
    UE_LOG(LogTemp,Display,TEXT("Workshop edit success=%d duplicate=%d links=%d"),bSuccess,bDuplicate,Session->GetDesign().GetConnectionCount());
    return bSuccess;
}

TArray<FString> AMachineWorkshopActor::GetCatalogueLabels() const
{
    TArray<FString> Labels;
    for (int32 I=0; I<AvailableParts.Num(); ++I)
    {
        const auto* D=AvailableParts[I].Get();
        Labels.Add(IsValid(D) ? FString::Printf(TEXT("%s | %.1f kg [%d]"), *D->PartID.ToString(), D->MassKg, I+1) : FString::Printf(TEXT("Unavailable [%d]"), I+1));
    }
    return Labels;
}
bool AMachineWorkshopActor::ChooseCataloguePart(int32 Index)
{
    if (IsEditing() || !AvailableParts.IsValidIndex(Index)) { return false; }
    PreviewIndex=Index;
    RefreshPreviewMesh();
    return true;
}
int32 AMachineWorkshopActor::GetConnectionCount() const
{
    return Session ? Session->GetDesign().GetConnectionCount() : 0;
}
float AMachineWorkshopActor::GetTotalMassKg() const
{
    double Total=0;
    if (Session)
    {
        for (const auto& Node : Session->GetDesign().GetNodes())
        {
            if (const auto* D=Registry.FindDefinition(Node.DefinitionIdentity)) { Total+=D->MassKg; }
        }
    }
    return static_cast<float>(Total);
}

FMachineDesignPersistenceResult AMachineWorkshopActor::SaveWorkshopDesign(const FString& BaseName)
{
    if (!IsInGameThread() || !Session || IsEditing() || bPreviewEnabled)
    {
        return FMachineDesignPersistenceResult::MakeFailure(EMachineDesignPersistenceStatus::InvalidDesign,
            FText::FromString(TEXT("Return to SELECT mode before saving.")));
    }
    return FMachineDesignFileStorage::Save(BaseName, Session->GetDesign(), Registry);
}

FMachineDesignPersistenceResult AMachineWorkshopActor::LoadWorkshopDesign(const FString& BaseName, bool bBackup)
{
    if (!IsInGameThread() || !Session || IsEditing() || bPreviewEnabled)
    {
        return FMachineDesignPersistenceResult::MakeFailure(EMachineDesignPersistenceStatus::InvalidDesign,
            FText::FromString(TEXT("Return to SELECT mode before loading.")));
    }
    FMachineDesign Candidate;
    auto Result = bBackup ? FMachineDesignFileStorage::LoadBackup(BaseName, Registry, Candidate)
                          : FMachineDesignFileStorage::Load(BaseName, Registry, Candidate);
    if (!Result.IsSuccess()) { return Result; }
    // The editor cannot show or edit unresolved parts reliably.
    for (const auto& Node : Candidate.GetNodes())
    {
        const auto* Definition = Registry.FindDefinition(Node.DefinitionIdentity);
        if (!IsValid(Definition) || !IsValid(Definition->Mesh))
        {
            Result.Status = EMachineDesignPersistenceStatus::ValidationFailed;
            Result.Message = FText::FromString(TEXT("Load refused: a required part definition or mesh is missing from the workshop catalogue."));
            return Result;
        }
    }
    FMachineDesignValidationReport Report;
    if (!Session->ReplaceDesign(Candidate, Registry, Report))
    {
        Result.Status = EMachineDesignPersistenceStatus::ValidationFailed;
        Result.Message = FText::FromString(TEXT("Workshop rejected the loaded design; current design retained."));
        Result.ValidationReport = MoveTemp(Report);
        return Result;
    }
    bPlacementReady = false;
    RefreshRepresentation();
    return Result;
}

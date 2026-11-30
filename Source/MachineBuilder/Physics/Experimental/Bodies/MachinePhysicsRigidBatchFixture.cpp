#include "Physics/Experimental/Bodies/MachinePhysicsRigidBatchFixture.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

AMachinePhysicsRigidBatchFixture::AMachinePhysicsRigidBatchFixture()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

UBoxComponent* AMachinePhysicsRigidBatchFixture::MakeBox(const FVector& Position, const FVector& Extent, const FQuat& Rotation, bool bDynamic)
{
    UBoxComponent* Box = NewObject<UBoxComponent>(this);
    AddInstanceComponent(Box);
    OwnedComponents.Add(Box);
    Box->SetMobility(bDynamic ? EComponentMobility::Movable : EComponentMobility::Static);
    Box->InitBoxExtent(Extent);
    Box->SetWorldLocationAndRotation(Position, Rotation);
    Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Box->SetCollisionObjectType(bDynamic ? ECC_PhysicsBody : ECC_WorldStatic);
    Box->SetCollisionResponseToAllChannels(ECR_Ignore);
    Box->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
    if (bDynamic) { Box->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block); }
    Box->RegisterComponent();
    if (bDynamic)
    {
        Box->SetEnableGravity(true);
        Box->SetSimulatePhysics(true);
        Box->SetMassOverrideInKg(NAME_None, 10.0f, true);
        Box->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Box->WakeAllRigidBodies();
    }
    return Box;
}

UPhysicsConstraintComponent* AMachinePhysicsRigidBatchFixture::MakeJoint(UBoxComponent* A, UBoxComponent* B, const FVector& Anchor, bool bHinge)
{
    UPhysicsConstraintComponent* Joint = NewObject<UPhysicsConstraintComponent>(this);
    AddInstanceComponent(Joint);
    OwnedComponents.Add(Joint);
    Joint->SetWorldLocation(Anchor);
    Joint->SetLinearXLimit(LCM_Locked, 0.0f);
    Joint->SetLinearYLimit(LCM_Locked, 0.0f);
    Joint->SetLinearZLimit(LCM_Locked, 0.0f);
    Joint->SetAngularSwing1Limit(ACM_Locked, 0.0f);
    Joint->SetAngularSwing2Limit(ACM_Locked, 0.0f);
    Joint->SetAngularTwistLimit(bHinge ? ACM_Free : ACM_Locked, 0.0f);
    Joint->SetDisableCollision(true);
    Joint->RegisterComponent();
    Joint->SetConstrainedComponents(A, NAME_None, B, NAME_None);
    return Joint;
}

void AMachinePhysicsRigidBatchFixture::SetupTrial(int32 Index, const TCHAR* ID, bool bWeld, bool bTilt, bool bImpulse, bool bHybrid)
{
    FTrial& T = Trials.AddDefaulted_GetRef();
    T.ID = ID; T.bWeld = bWeld; T.bImpulse = bImpulse; T.bHybrid = bHybrid;
    const FVector Origin = GetActorLocation() + FVector(0.0, Index * 1800.0, 0.0);
    T.Floor = MakeBox(Origin, FVector(700.0, 700.0, 10.0), FQuat::Identity, false);
    const FQuat Rotation = bTilt ? FQuat(FVector::RightVector, FMath::DegreesToRadians(15.0)) : FQuat::Identity;
    for (int32 I = 0; I < 10; ++I)
    {
        const FVector Offset(((I < 5 ? I : 9-I)-2)*100.0, (I/5-0.5)*100.0, 0.0);
        UBoxComponent* Part = MakeBox(Origin + FVector(0,0,210) + Rotation.RotateVector(Offset), FVector(25), Rotation, true);
        T.Parts.Add(Part);
        T.Roots.Add(bHybrid ? (I < 5 ? 0 : 5) : 0);
        T.bValid &= Part->IsSimulatingPhysics();
    }
    for (int32 I = 0; I < 10; ++I)
    {
        T.InitialRelative.Add(T.Parts[I]->GetComponentTransform().GetRelativeTransform(T.Parts[T.Roots[I]]->GetComponentTransform()));
    }
    if (bWeld)
    {
        for (int32 I = 0; I < 10; ++I)
        {
            if (I == T.Roots[I]) { continue; }
            UBoxComponent* Root = T.Parts[T.Roots[I]];
            UBoxComponent* Child = T.Parts[I];
            T.bValid &= Child->AttachToComponent(Root, FAttachmentTransformRules(EAttachmentRule::KeepWorld, true));
            T.bValid &= Child->IsWelded() && Child->GetBodyInstance(NAME_None,true) == Root->GetBodyInstance(NAME_None,true);
        }
        if (bHybrid)
        {
            UBoxComponent* A = T.Parts[0]; UBoxComponent* B = T.Parts[5];
            const FVector Anchor = (T.Parts[4]->GetComponentLocation() + B->GetComponentLocation())*0.5;
            T.AnchorA = A->GetComponentTransform().InverseTransformPosition(Anchor);
            T.AnchorB = B->GetComponentTransform().InverseTransformPosition(Anchor);
            T.Joints.Add(MakeJoint(A,B,Anchor,true));
            T.bValid &= A->GetBodyInstance(NAME_None,true) != B->GetBodyInstance(NAME_None,true);
        }
    }
    else
    {
        for (int32 I = 1; I < 10; ++I)
        {
            T.Joints.Add(MakeJoint(T.Parts[I-1], T.Parts[I], (T.Parts[I-1]->GetComponentLocation()+T.Parts[I]->GetComponentLocation())*0.5,false));
        }
    }
    TSet<const FBodyInstance*> Unique;
    for (UBoxComponent* Part : T.Parts)
    {
        const FBodyInstance* BI = Part->GetBodyInstance(NAME_None,true);
        if (!BI) { T.bValid = false; continue; }
        if (!Unique.Contains(BI)) { Unique.Add(BI); T.InitialMass += Part->GetMass(); }
    }
    T.bValid &= Unique.Num() == (bHybrid ? 2 : (bWeld ? 1 : 10));
    T.bValid &= FMath::Abs(T.InitialMass-100.0) <= 1.0;
    UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab BATCHA %s START valid=%d bodies=%d joints=%d mass=%.3f"), *T.ID,T.bValid,Unique.Num(),T.Joints.Num(),T.InitialMass);
}

void AMachinePhysicsRigidBatchFixture::BeginPlay()
{
    Super::BeginPlay();
    if (!GetActorScale3D().Equals(FVector::OneVector) || !GetActorQuat().Equals(FQuat::Identity))
    { UE_LOG(LogTemp, Error, TEXT("MBPhysicsLab BATCHA INVALID transform")); SetActorTickEnabled(false); return; }
    SetupTrial(0,TEXT("HYB-001"),true,false,false,true);
    SetupTrial(1,TEXT("TILT-CON"),false,true,false,false);
    SetupTrial(2,TEXT("TILT-WELD"),true,true,false,false);
    SetupTrial(3,TEXT("IMP-CON"),false,false,true,false);
    SetupTrial(4,TEXT("IMP-WELD"),true,false,true,false);
}

void AMachinePhysicsRigidBatchFixture::Measure(FTrial& T, double& Offset, double& Angle, double& AnchorError)
{
    Offset = Angle = AnchorError = 0.0;
    for (int32 I = 0; I < T.Parts.Num(); ++I)
    {
        const FTransform Rel = T.Parts[I]->GetComponentTransform().GetRelativeTransform(T.Parts[T.Roots[I]]->GetComponentTransform());
        Offset = FMath::Max(Offset,FVector::Dist(Rel.GetLocation(),T.InitialRelative[I].GetLocation()));
        Angle = FMath::Max(Angle,FMath::RadiansToDegrees(Rel.GetRotation().AngularDistance(T.InitialRelative[I].GetRotation())));
    }
    if (T.bHybrid)
    {
        AnchorError = FVector::Dist(T.Parts[0]->GetComponentTransform().TransformPosition(T.AnchorA),T.Parts[5]->GetComponentTransform().TransformPosition(T.AnchorB));
    }
    T.PeakOffset = FMath::Max(T.PeakOffset,Offset);
    T.PeakAngle = FMath::Max(T.PeakAngle,Angle);
    T.PeakAnchorError = FMath::Max(T.PeakAnchorError,AnchorError);
}

void AMachinePhysicsRigidBatchFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Elapsed += DeltaSeconds;
    if (!bImpulsed && Elapsed >= 2.0f)
    {
        for (FTrial& T : Trials)
        {
            if (T.bImpulse && T.bValid)
            {
                // Same physical impulse at the same logical part location in both models.
                T.Parts[T.bWeld ? 0 : 9]->AddImpulseAtLocation(FVector(0,3000,0),T.Parts[9]->GetComponentLocation());
            }
        }
        bImpulsed = true;
        UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab BATCHA IMPULSE t=%.3f J=3000 kg*cm/s"),Elapsed);
    }
    int32 Passed = 0;
    for (FTrial& T : Trials)
    {
        double Offset,Angle,Anchor;
        Measure(T,Offset,Angle,Anchor);
        double Speed=0.0,Angular=0.0;
        for (UBoxComponent* Part : T.Parts)
        {
            Speed=FMath::Max(Speed,Part->GetPhysicsLinearVelocity().Size());
            Angular=FMath::Max(Angular,Part->GetPhysicsAngularVelocityInDegrees().Size());
            DrawDebugBox(GetWorld(),Part->GetComponentLocation(),Part->GetScaledBoxExtent(),Part->GetComponentQuat(),FColor::Cyan,false,0.0f,0,1.0f);
        }
        if (T.bImpulse && bImpulsed) { T.PeakSpeedAfterImpulse=FMath::Max(T.PeakSpeedAfterImpulse,Speed); }
        if (!bSampled && Elapsed >= 6.0f)
        { for (UBoxComponent* Part : T.Parts) { T.RestPositions.Add(Part->GetComponentLocation()); } }
        if (Elapsed < 8.0f) { continue; }
        double Drift=0.0;
        bool bOnFloor=true;
        for (int32 I=0; I<T.Parts.Num(); ++I)
        {
            const FVector P=T.Parts[I]->GetComponentLocation();
            Drift=FMath::Max(Drift,T.RestPositions.IsValidIndex(I)?FVector::Dist(P,T.RestPositions[I]):1.e9);
            const FVector Local=P-T.Floor->GetComponentLocation();
            bOnFloor &= FMath::Abs(Local.X)<650 && FMath::Abs(Local.Y)<650 && Local.Z>=20 && Local.Z<=150;
        }
        const bool bPass=T.bValid && bOnFloor && Speed<=1 && Angular<=1 && Drift<=1 && Offset<=2 && Angle<=2 && T.PeakOffset<=5 && T.PeakAngle<=5 && Anchor<=2 && T.PeakAnchorError<=5 && (!T.bImpulse || T.PeakSpeedAfterImpulse>1);
        Passed+=bPass?1:0;
        UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab BATCHA %s RESULT: %s offset=%.3f angle=%.3f peakOffset=%.3f peakAngle=%.3f anchor=%.3f peakAnchor=%.3f speed=%.3f angular=%.3f drift=%.3f impulsePeakSpeed=%.3f onFloor=%d"),*T.ID,bPass?TEXT("PASS"):TEXT("FAIL"),Offset,Angle,T.PeakOffset,T.PeakAngle,Anchor,T.PeakAnchorError,Speed,Angular,Drift,T.PeakSpeedAfterImpulse,bOnFloor);
    }
    if (Elapsed >= 6.0f) { bSampled=true; }
    if (Elapsed >= 8.0f)
    {
        UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab BATCHA SUMMARY: passed=%d/%d t=%.3f"),Passed,Trials.Num(),Elapsed);
        SetActorTickEnabled(false);
    }
}

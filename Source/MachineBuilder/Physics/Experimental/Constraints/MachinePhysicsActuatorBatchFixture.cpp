#include "Physics/Experimental/Constraints/MachinePhysicsActuatorBatchFixture.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicsEngine/BodyInstance.h"

AMachinePhysicsActuatorBatchFixture::AMachinePhysicsActuatorBatchFixture()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

UBoxComponent* AMachinePhysicsActuatorBatchFixture::Box(const FVector& Location, const FVector& Extent, bool bDynamic)
{
    UBoxComponent* C = NewObject<UBoxComponent>(this);
    AddInstanceComponent(C);
    OwnedComponents.Add(C);
    C->SetMobility(EComponentMobility::Movable);
    C->InitBoxExtent(Extent);
    C->SetWorldLocation(Location);
    C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    C->SetCollisionObjectType(ECC_PhysicsBody);
    C->SetCollisionResponseToAllChannels(ECR_Ignore);
    C->SetEnableGravity(false);
    C->SetLinearDamping(0);
    C->SetAngularDamping(0);
    C->RegisterComponent();
    C->SetSimulatePhysics(bDynamic);
    if (bDynamic) { C->SetMassOverrideInKg(NAME_None, 10, true); }
    return C;
}

void AMachinePhysicsActuatorBatchFixture::Setup(int32 I, const TCHAR* ID)
{
    FTrial& T = Trials.AddDefaulted_GetRef();
    T.ID = ID;
    const bool bHinge = I < 2;
    const bool bDynamicBase = I == 6;
    T.Axis = bHinge ? FVector::ForwardVector : FVector::UpVector;
    const FVector Origin = GetActorLocation() + FVector(0, I*1500.0, 500);
    const FVector Pivot = Origin + FVector(0,0,75);
    T.Base = Box(Origin, FVector(75,75,15), bDynamicBase);
    if (bDynamicBase) { T.Base->SetMassOverrideInKg(NAME_None,100,true); }
    T.Rotor = Box(Pivot + (I==1 ? FVector(0,60,0) : FVector::ZeroVector), FVector(25), true);
    T.bValid = T.Rotor->IsSimulatingPhysics() && (!bDynamicBase || T.Base->IsSimulatingPhysics());
    if (!bHinge)
    {
        for (int32 Sign : {-1,1})
        {
            const double X = I==7 ? (Sign<0?60.0:120.0) : Sign*60.0;
            UBoxComponent* Child = Box(Pivot+FVector(X,0,0),FVector(25),true);
            T.bValid &= Child->AttachToComponent(T.Rotor,FAttachmentTransformRules(EAttachmentRule::KeepWorld,true));
            T.bValid &= Child->IsWelded() && Child->GetBodyInstance(NAME_None,true)==T.Rotor->GetBodyInstance(NAME_None,true);
        }
    }
    T.bValid &= FMath::Abs(T.Rotor->GetMass()-(bHinge?10.0:30.0))<=0.1;
    T.BaseAnchor = T.Base->GetComponentTransform().InverseTransformPosition(Pivot);
    T.RotorAnchor = T.Rotor->GetComponentTransform().InverseTransformPosition(Pivot);
    T.Joint = NewObject<UPhysicsConstraintComponent>(this);
    AddInstanceComponent(T.Joint);
    OwnedComponents.Add(T.Joint);
    T.Joint->SetWorldLocationAndRotation(Pivot,FQuat::FindBetweenNormals(FVector::ForwardVector,T.Axis));
    T.Joint->SetLinearXLimit(LCM_Locked,0);
    T.Joint->SetLinearYLimit(LCM_Locked,0);
    T.Joint->SetLinearZLimit(LCM_Locked,0);
    T.Joint->SetAngularSwing1Limit(ACM_Locked,0);
    T.Joint->SetAngularSwing2Limit(ACM_Locked,0);
    T.Joint->SetAngularTwistLimit(I==2?ACM_Locked:ACM_Free,0);
    T.Joint->SetDisableCollision(true);
    T.Joint->RegisterComponent();
    T.Joint->SetConstrainedComponents(T.Base,NAME_None,T.Rotor,NAME_None);
    if (I==0 || I==4 || I==5)
    {
        T.Joint->SetAngularDriveMode(EAngularDriveMode::TwistAndSwing);
        T.Joint->SetOrientationDriveTwistAndSwing(I!=4,false);
        T.Joint->SetAngularVelocityDriveTwistAndSwing(true,false);
        T.Joint->SetAngularDriveParams(I==4?0.0f:50000.0f,20000.0f,1500000.0f);
        T.Joint->SetAngularOrientationTarget(FRotator(0,0,45));
        T.Joint->SetAngularVelocityTarget(I==4?FVector(0.25,0,0):FVector::ZeroVector);
    }
    if (I==1) { T.Rotor->SetEnableGravity(true); T.Rotor->SetAngularDamping(2); }
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD2 %s START valid=%d mass=%.3f baseDynamic=%d com=%s"),*T.ID,T.bValid,T.Rotor->GetMass(),bDynamicBase,*T.Rotor->GetCenterOfMass().ToString());
}

void AMachinePhysicsActuatorBatchFixture::BeginPlay()
{
    Super::BeginPlay();
    const TCHAR* IDs[] = {TEXT("HINGE-003"),TEXT("HINGE-004"),TEXT("RING-003"),TEXT("RING-004"),TEXT("RING-005"),TEXT("RING-006"),TEXT("RING-008"),TEXT("RING-010"),TEXT("RING-012"),TEXT("RING-012-WAKE")};
    for (int32 I=0; I<10; ++I) { Setup(I,IDs[I]); }
}

void AMachinePhysicsActuatorBatchFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Elapsed += DeltaSeconds;
    int32 Passed=0;
    for (int32 I=0; I<Trials.Num(); ++I)
    {
        FTrial& T=Trials[I];
        const FQuat B=T.Base->GetComponentQuat(), R=T.Rotor->GetComponentQuat();
        const FVector Ref=I<2?FVector::RightVector:FVector::ForwardVector;
        const FVector Rel=B.UnrotateVector(R.RotateVector(Ref));
        const FVector Axis=B.RotateVector(T.Axis);
        T.Angle=FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(Rel,FVector::CrossProduct(T.Axis,Ref)),FVector::DotProduct(Rel,Ref)));
        T.Travel+=FMath::FindDeltaAngleDegrees(T.PreviousAngle,T.Angle);
        T.PreviousAngle=T.Angle;
        const FVector WR=T.Rotor->GetPhysicsAngularVelocityInDegrees();
        const FVector WB=I==6?T.Base->GetPhysicsAngularVelocityInDegrees():FVector::ZeroVector;
        T.Speed=FVector::DotProduct(WR-WB,Axis);
        T.PeakSpeed=FMath::Max(T.PeakSpeed,FMath::Abs(T.Speed));
        T.BaseSpeed=FVector::DotProduct(WB,Axis);
        T.BaseYaw=T.Base->GetComponentRotation().Yaw;
        T.RotorYaw=T.Rotor->GetComponentRotation().Yaw;
        T.PeakReaction=FMath::Max(T.PeakReaction,FMath::Abs(T.BaseSpeed));
        T.PeakAnchor=FMath::Max(T.PeakAnchor,FVector::Dist(T.Base->GetComponentTransform().TransformPosition(T.BaseAnchor),T.Rotor->GetComponentTransform().TransformPosition(T.RotorAnchor)));
        T.PeakAxis=FMath::Max(T.PeakAxis,FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Axis,R.RotateVector(T.Axis)),-1.0,1.0))));
        if (I==6)
        {
            // Both centers of mass lie on the vertical joint axis. The Z axis
            // is principal for these symmetric boxes; no external yaw torque.
            const double L=T.Base->GetInertiaTensor().Z*FMath::DegreesToRadians(T.BaseSpeed)+T.Rotor->GetInertiaTensor().Z*FMath::DegreesToRadians(FVector::DotProduct(WR,Axis));
            T.PeakMomentum=FMath::Max(T.PeakMomentum,FMath::Abs(L));
        }
        if (I==2 && !T.bUnlocked)
        {
            T.LockedPeak=FMath::Max(T.LockedPeak,FMath::Abs(T.Angle));
            if (Elapsed>=2.0) { T.Joint->SetAngularTwistLimit(ACM_Free,0); T.bUnlocked=true; }
        }
        if (Elapsed<1.0) { T.EarlySpeed=FMath::Abs(T.Speed); }
        double Torque=0;
        if (I==2) { Torque=100000; }
        if (I==3 || I==8 || I==9) { Torque=Elapsed<2.0?(I==3?300000.0:30000.0):0.0; }
        if (I==6 || I==7)
        {
            const double Error=FMath::FindDeltaAngleDegrees(T.Angle,60.0);
            Torque=FMath::Clamp(18000.0*Error-10000.0*T.Speed,-1500000.0,1500000.0);
        }
        if (Elapsed<9.0 && Torque!=0)
        {
            if (I==8 || I==9)
            {
                ++T.DrivenSamples;
                if (!T.Rotor->IsAnyRigidBodyAwake()) { ++T.AsleepBeforeTorque; }
                if (I==9) { T.Rotor->WakeRigidBody(NAME_None); }
            }
            T.PeakTorque=FMath::Max(T.PeakTorque,FMath::Abs(Torque));
            T.Rotor->AddTorqueInRadians(Axis*Torque,NAME_None,false);
            if (I==6) { T.Base->AddTorqueInRadians(-Axis*Torque,NAME_None,false); }
        }
        if (Elapsed>=7.5)
        {
            if (I==0 || I==5) { T.WindowError=FMath::Max(T.WindowError,FMath::Abs(FMath::Abs(T.Angle)-45.0)); }
            if (I==4) { T.WindowError=FMath::Max(T.WindowError,FMath::Abs(FMath::Abs(T.Speed)-90.0)); }
            ++T.Samples;
        }
        if (Elapsed<9.0) { continue; }
        bool bPass=T.bValid && T.PeakAnchor<=3.0 && T.PeakAxis<=3.0 && FMath::IsFinite(T.Travel) && FMath::IsFinite(T.Speed);
        switch(I)
        {
            case 0: case 5: bPass &= T.Samples>0 && T.WindowError<=5 && FMath::Abs(T.Speed)<=5; break;
            case 1: bPass &= FMath::Abs(FMath::FindDeltaAngleDegrees(T.Angle,-90.0))<=10 && FMath::Abs(T.Speed)<=5; break;
            case 2: bPass &= T.bUnlocked && T.LockedPeak<=3 && FMath::Abs(T.Travel)>=30; break;
            case 3: bPass &= T.PeakTorque==300000 && T.EarlySpeed>20 && T.Travel>30; break;
            case 4: bPass &= T.Samples>0 && T.WindowError<=10; break;
            case 6: bPass &= FMath::Abs(FMath::FindDeltaAngleDegrees(T.Angle,60.0))<=5 && T.PeakReaction>1 && T.BaseYaw*T.RotorYaw<0 && T.PeakMomentum<=5000; break;
            case 7: bPass &= FMath::Abs(FMath::FindDeltaAngleDegrees(T.Angle,60.0))<=5 && FMath::Abs(T.Speed)<=5; break;
            case 8: case 9: bPass &= T.PeakTorque==30000 && T.EarlySpeed>0.5 && T.EarlySpeed<Trials[3].EarlySpeed*0.25; break;
        }
        if (I==8 || I==9)
        {
            UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD2 DIAG %s drivenSamples=%d asleepBeforeTorque=%d awakeAtEnd=%d earlySpeed=%.3f peakSpeed=%.3f inertia=%s"),*T.ID,T.DrivenSamples,T.AsleepBeforeTorque,T.Rotor->IsAnyRigidBodyAwake(),T.EarlySpeed,T.PeakSpeed,*T.Rotor->GetInertiaTensor().ToString());
        }
        Passed+=bPass?1:0;
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD2 %s RESULT: %s angle=%.3f travel=%.3f speed=%.3f peakSpeed=%.3f earlySpeed=%.3f anchor=%.3f axisError=%.3f torquePeak=%.3f lockedPeak=%.3f unlocked=%d windowError=%.3f baseYaw=%.3f rotorYaw=%.3f reactionPeak=%.3f momentumResidual=%.3f samples=%d"),*T.ID,bPass?TEXT("PASS"):TEXT("FAIL"),T.Angle,T.Travel,T.Speed,T.PeakSpeed,T.EarlySpeed,T.PeakAnchor,T.PeakAxis,T.PeakTorque,T.LockedPeak,T.bUnlocked,T.WindowError,T.BaseYaw,T.RotorYaw,T.PeakReaction,T.PeakMomentum,T.Samples);
    }
    if (Elapsed>=9.0)
    {
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD2 SUMMARY: passed=%d/%d t=%.3f"),Passed,Trials.Num(),Elapsed);
        SetActorTickEnabled(false);
    }
}

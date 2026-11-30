#include "Physics/Experimental/Constraints/MachinePhysicsJointBatchFixture.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicsEngine/BodyInstance.h"

AMachinePhysicsJointBatchFixture::AMachinePhysicsJointBatchFixture()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

UBoxComponent* AMachinePhysicsJointBatchFixture::Box(const FVector& Location, const FVector& Extent, bool bDynamic)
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

void AMachinePhysicsJointBatchFixture::Setup(int32 Index, const TCHAR* ID)
{
    FTrial& T = Trials.AddDefaulted_GetRef();
    T.ID = ID;
    T.Origin = GetActorLocation() + FVector(0, Index * 1500.0, 300);
    const bool bHinge = Index < 2;
    const FVector Axis = bHinge ? FVector::ForwardVector : FVector::UpVector;
    T.Base = Box(T.Origin, FVector(75,75,15), false);
    const FVector Pivot = T.Origin + FVector(0,0,75);
    T.Rotor = Box(Pivot, FVector(25), true);
    T.bValid = T.Rotor->IsSimulatingPhysics();
    if (!bHinge)
    {
        for (int32 Sign : {-1,1})
        {
            UBoxComponent* Child = Box(Pivot + FVector(Sign*60,0,0), FVector(25), true);
            T.bValid &= Child->AttachToComponent(T.Rotor, FAttachmentTransformRules(EAttachmentRule::KeepWorld, true));
            T.bValid &= Child->IsWelded() && Child->GetBodyInstance(NAME_None,true) == T.Rotor->GetBodyInstance(NAME_None,true);
        }
        T.bValid &= FMath::Abs(T.Rotor->GetMass()-30.0) <= 0.1;
    }
    T.Joint = NewObject<UPhysicsConstraintComponent>(this);
    AddInstanceComponent(T.Joint);
    OwnedComponents.Add(T.Joint);
    T.Joint->SetWorldLocationAndRotation(Pivot, FQuat::FindBetweenNormals(FVector::ForwardVector,Axis));
    T.Joint->SetLinearXLimit(LCM_Locked,0);
    T.Joint->SetLinearYLimit(LCM_Locked,0);
    T.Joint->SetLinearZLimit(LCM_Locked,0);
    T.Joint->SetAngularSwing1Limit(ACM_Locked,0);
    T.Joint->SetAngularSwing2Limit(ACM_Locked,0);
    T.Joint->SetAngularTwistLimit(Index==1?ACM_Limited:ACM_Free, Index==1?30.0f:0.0f);
    T.Joint->SetDisableCollision(true);
    T.Joint->RegisterComponent();
    T.Joint->SetConstrainedComponents(T.Base,NAME_None,T.Rotor,NAME_None);
    if (Index<=3)
    {
        T.Rotor->SetAngularDamping(Index==3?2.0f:0.0f);
        T.Rotor->SetPhysicsAngularVelocityInDegrees(Axis*90.0);
    }
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD1 %s START valid=%d mass=%.3f axis=%s"),*T.ID,T.bValid,T.Rotor->GetMass(),*Axis.ToString());
}

void AMachinePhysicsJointBatchFixture::BeginPlay()
{
    Super::BeginPlay();
    Setup(0,TEXT("HINGE-001"));
    Setup(1,TEXT("HINGE-002"));
    Setup(2,TEXT("RING-001"));
    Setup(3,TEXT("RING-002"));
    Setup(4,TEXT("RING-007"));
    Setup(5,TEXT("RING-009"));
    Setup(6,TEXT("RING-011"));
}

void AMachinePhysicsJointBatchFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Elapsed += DeltaSeconds;
    int32 Passed = 0;
    for (int32 I=0; I<Trials.Num(); ++I)
    {
        FTrial& T = Trials[I];
        const bool bHinge = I<2;
        const FVector Axis = bHinge?FVector::ForwardVector:FVector::UpVector;
        const FVector Reference = bHinge?FVector::RightVector:FVector::ForwardVector;
        const FQuat BaseRotation = T.Base->GetComponentQuat();
        const FQuat RotorRotation = T.Rotor->GetComponentQuat();
        const FVector Rel = BaseRotation.UnrotateVector(RotorRotation.RotateVector(Reference));
        const FVector RelAxis = BaseRotation.UnrotateVector(RotorRotation.RotateVector(Axis));
        const double Angle = FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(Rel,FVector::CrossProduct(Axis,Reference)),FVector::DotProduct(Rel,Reference)));
        const double Step = FMath::FindDeltaAngleDegrees(T.PreviousAngle,Angle);
        T.Travel += Step;
        T.PreviousAngle = Angle;
        T.PeakAngle = FMath::Max(T.PeakAngle,FMath::Abs(Angle));
        T.MaxRelativeAngle = FMath::Max(T.MaxRelativeAngle,FMath::Abs(T.Travel));
        const FVector Anchor = T.Base->GetComponentLocation()+BaseRotation.RotateVector(FVector(0,0,75));
        T.PeakAnchor = FMath::Max(T.PeakAnchor,FVector::Dist(Anchor,T.Rotor->GetComponentLocation()));
        T.PeakAxisError = FMath::Max(T.PeakAxisError,FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Axis,RelAxis),-1.0,1.0))));
        const double Omega = FVector::DotProduct(T.Rotor->GetPhysicsAngularVelocityInDegrees(),Axis);
        T.FinalSpeed = FMath::Abs(Omega);
        if (Elapsed < 0.2) { T.InitialSpeed=FMath::Max(T.InitialSpeed,T.FinalSpeed); }
        double Error = 0;
        if (I>=4)
        {
            // A simulated control signal, independent of the base heading.
            const double Target = Elapsed<3?60.0:(Elapsed<6?-45.0:100.0);
            const double WorldYaw = T.Rotor->GetComponentRotation().Yaw;
            Error = FMath::FindDeltaAngleDegrees(WorldYaw,Target);
            const bool bPowered = I!=6 || Elapsed<5.0;
            if (bPowered)
            {
                // Experimental bounded world-axis torque controller; no direct pose writes to rotor.
                const double Torque = FMath::Clamp(18000.0*Error-10000.0*Omega,-1500000.0,1500000.0);
                T.PeakTorque = FMath::Max(T.PeakTorque,FMath::Abs(Torque));
                T.Rotor->AddTorqueInRadians(Axis*Torque,NAME_None,false);
            }
            else if (!T.bPowerCut)
            {
                T.bPowerCut=true;
                // Give the passive bearing a known external disturbance after power cut.
                T.Rotor->AddAngularImpulseInRadians(Axis*100000.0,NAME_None,false);
                UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD1 RING-011 POWER CUT t=%.3f"),Elapsed);
            }
            if ((I!=6 && ((Elapsed>=2.5 && Elapsed<3)||(Elapsed>=5.5 && Elapsed<6)||Elapsed>=8.5)) || (I==6 && Elapsed>=4.5 && Elapsed<5))
            {
                T.PeakTrackingError=FMath::Max(T.PeakTrackingError,FMath::Abs(Error));
                ++T.Samples;
            }
        }
        if (I==5 && Elapsed<9.0)
        {
            // Kinematic stand-in for locomotion; not a physical walking controller.
            T.Base->SetWorldLocationAndRotation(T.Origin+FVector(20*Elapsed,0,0),FRotator(0,15*Elapsed,0),false,nullptr,ETeleportType::None);
        }
        if (Elapsed<9.0) { continue; }
        bool bPass = T.bValid && T.PeakAnchor<=3.0 && T.PeakAxisError<=3.0;
        if (I==0 || I==2) { bPass &= T.MaxRelativeAngle>=360.0; }
        if (I==1) { bPass &= T.PeakAngle>=20.0 && T.PeakAngle<=35.0; }
        if (I==3) { bPass &= T.InitialSpeed>=30.0 && T.MaxRelativeAngle>=10.0 && T.FinalSpeed<=5.0; }
        if (I==4 || I==5) { bPass &= T.Samples>0 && T.PeakTrackingError<=8.0 && FMath::Abs(Error)<=5.0; }
        if (I==5) { bPass &= FVector::Dist(T.Base->GetComponentLocation(),T.Origin)>=150.0 && FMath::Abs(T.Base->GetComponentRotation().Yaw)>=100.0; }
        if (I==6) { bPass &= T.bPowerCut && T.Samples>0 && T.PeakTrackingError<=8.0; }
        Passed += bPass?1:0;
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD1 %s RESULT: %s travel=%.3f maxTravel=%.3f peakAngle=%.3f anchor=%.3f axisError=%.3f speed=%.3f trackingError=%.3f finalError=%.3f torquePeak=%.3f samples=%d powerCut=%d baseYaw=%.3f baseTravel=%.3f"),*T.ID,bPass?TEXT("PASS"):TEXT("FAIL"),T.Travel,T.MaxRelativeAngle,T.PeakAngle,T.PeakAnchor,T.PeakAxisError,T.FinalSpeed,T.PeakTrackingError,Error,T.PeakTorque,T.Samples,T.bPowerCut,T.Base->GetComponentRotation().Yaw,FVector::Dist(T.Base->GetComponentLocation(),T.Origin));
    }
    if (Elapsed>=9.0)
    {
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD1 SUMMARY: passed=%d/%d t=%.3f"),Passed,Trials.Num(),Elapsed);
        SetActorTickEnabled(false);
    }
}

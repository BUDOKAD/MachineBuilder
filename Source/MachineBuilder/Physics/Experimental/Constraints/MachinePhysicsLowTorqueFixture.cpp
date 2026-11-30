#include "Physics/Experimental/Constraints/MachinePhysicsLowTorqueFixture.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/BodyInstance.h"

AMachinePhysicsLowTorqueFixture::AMachinePhysicsLowTorqueFixture()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
UBoxComponent* AMachinePhysicsLowTorqueFixture::Box(const FVector& Location, const FVector& Extent, bool bDynamic, bool bCustom)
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
    if (bCustom) { C->SetPhysMaterialOverride(AwakeMaterial); }
    C->RegisterComponent();
    C->SetSimulatePhysics(bDynamic);
    if (bDynamic) { C->SetMassOverrideInKg(NAME_None,10,true); }
    return C;
}
void AMachinePhysicsLowTorqueFixture::BeginPlay()
{
    Super::BeginPlay();
    AwakeMaterial = NewObject<UPhysicalMaterial>(this);
    AwakeMaterial->SleepLinearVelocityThreshold = 0;
    AwakeMaterial->SleepAngularVelocityThreshold = 0;
    AwakeMaterial->SleepCounterThreshold = 100000;
    for (int32 I=0; I<8; ++I)
    {
        FTrial& T = Trials.AddDefaulted_GetRef();
        T.Torque = I==3?60000:I==4?100000:I==5?300000:30000;
        const FVector Origin = GetActorLocation()+FVector(0,I*1500.0,500);
        T.Pivot = Origin+FVector(0,0,75);
        UBoxComponent* Base = Box(Origin,FVector(75,75,15),false,false);
        T.Rotor = Box(T.Pivot,FVector(25),true,I==2);
        T.bValid = T.Rotor->IsSimulatingPhysics();
        for (int32 Sign : {-1,1})
        {
            UBoxComponent* Child = Box(T.Pivot+FVector(Sign*60.0,0,0),FVector(25),true,I==2);
            T.bValid &= Child->AttachToComponent(T.Rotor,FAttachmentTransformRules(EAttachmentRule::KeepWorld,true));
            T.bValid &= Child->IsWelded() && Child->GetBodyInstance(NAME_None,true)==T.Rotor->GetBodyInstance(NAME_None,true);
        }
        if (I!=6)
        {
            T.Joint = NewObject<UPhysicsConstraintComponent>(this);
            AddInstanceComponent(T.Joint);
            OwnedComponents.Add(T.Joint);
            T.Joint->SetWorldLocationAndRotation(T.Pivot,FQuat::FindBetweenNormals(FVector::ForwardVector,FVector::UpVector));
            T.Joint->SetLinearXLimit(LCM_Locked,0);
            T.Joint->SetLinearYLimit(LCM_Locked,0);
            T.Joint->SetLinearZLimit(LCM_Locked,0);
            T.Joint->SetAngularSwing1Limit(ACM_Locked,0);
            T.Joint->SetAngularSwing2Limit(ACM_Locked,0);
            T.Joint->SetAngularTwistLimit(ACM_Free,0);
            T.Joint->SetDisableCollision(true);
            T.Joint->RegisterComponent();
            T.Joint->SetConstrainedComponents(Base,NAME_None,T.Rotor,NAME_None);
            if (I==7)
            {
                T.Joint->SetAngularDriveMode(EAngularDriveMode::TwistAndSwing);
                T.Joint->SetOrientationDriveTwistAndSwing(false,false);
                T.Joint->SetAngularVelocityDriveTwistAndSwing(true,false);
                T.Joint->SetAngularDriveParams(0,20000,30000);
                T.Joint->SetAngularVelocityTarget(FVector(0.25,0,0));
            }
        }
        T.Inertia = T.Rotor->GetInertiaTensor().Z;
        T.bValid &= FMath::Abs(T.Rotor->GetMass()-30.0)<=0.1 && FMath::Abs(T.Inertia-84500.0)<=845.0;
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab D22 SLEEP-%03d START valid=%d mass=%.3f inertia=%.3f torqueOrLimit=%.0f constrained=%d"),I+1,T.bValid,T.Rotor->GetMass(),T.Inertia,T.Torque,I!=6);
    }
}
void AMachinePhysicsLowTorqueFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const bool bDrive = Elapsed < 4.0;
    const bool bReport = Elapsed >= NextReport;
    int32 SetupOK=0, ResponseOK=0;
    for (int32 I=0; I<Trials.Num(); ++I)
    {
        FTrial& T=Trials[I];
        const double Speed=T.Rotor->GetPhysicsAngularVelocityInDegrees().Z;
        const double Angle=T.Rotor->GetComponentRotation().Yaw;
        T.Travel+=FMath::FindDeltaAngleDegrees(T.LastAngle,Angle);
        T.LastAngle=Angle;
        const bool bAwake=T.Rotor->IsAnyRigidBodyAwake();
        T.Peak=FMath::Max(T.Peak,FMath::Abs(Speed));
        if (T.Joint)
        {
            T.AnchorError=FMath::Max(T.AnchorError,FVector::Dist(T.Pivot,T.Rotor->GetComponentLocation()));
            T.AxisError=FMath::Max(T.AxisError,FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(T.Rotor->GetUpVector().Z,-1.0,1.0))));
        }
        if (bDrive)
        {
            if (T.Samples==0) { T.StartSpeed=Speed; }
            ++T.Samples;
            if (!bAwake) { ++T.Sleeping; }
            T.EndDriveSpeed=Speed;
            if (I==1) { T.Rotor->WakeRigidBody(NAME_None); }
            if (I!=7) { T.Rotor->AddTorqueInRadians(FVector::UpVector*T.Torque,NAME_None,false); }
            T.DrivenTime+=DeltaSeconds;
        }
        else if (!bCut)
        {
            T.EndDriveSpeed=Speed;
            if (I==7) { T.Joint->SetAngularVelocityDriveTwistAndSwing(false,false); }
            UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab D22 SLEEP-%03d CUT t=%.3f speed=%.3f awake=%d"),I+1,Elapsed,Speed,bAwake);
        }
        T.Expected=T.Inertia>0 ? FMath::RadiansToDegrees(T.Torque/T.Inertia)*T.DrivenTime : 0;
        if (bReport)
        {
            UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab D22 SLEEP-%03d SAMPLE t=%.3f drive=%d speed=%.3f travel=%.3f awake=%d idealTorqueDeltaSpeed=%.3f dt=%.5f"),I+1,Elapsed,bDrive,Speed,T.Travel,bAwake,T.Expected,DeltaSeconds);
        }
        if (Elapsed>=6.0)
        {
            const bool bSetup=T.bValid && T.Samples>0 && FMath::IsFinite(Speed) && FMath::IsFinite(T.Travel) && T.AnchorError<=3 && T.AxisError<=3;
            const double Delta= T.EndDriveSpeed-T.StartSpeed;
            // Diagnostic threshold, not an acceptance criterion for the production actuator.
            const bool bResponse=bSetup && (I==7?FMath::Abs(T.EndDriveSpeed)>=72:Delta>=0.8*T.Expected && Delta<=1.2*T.Expected);
            SetupOK+=bSetup?1:0; ResponseOK+=bResponse?1:0;
            UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab D22 SLEEP-%03d RESULT setup=%s response=%s drivenTime=%.3f samples=%d sleeping=%d endDriveSpeed=%.3f deltaSpeed=%.3f idealTorqueDeltaSpeed=%.3f peakSpeed=%.3f coastSpeed=%.3f anchor=%.3f axisError=%.3f"),I+1,bSetup?TEXT("PASS"):TEXT("FAIL"),bResponse?TEXT("PASS"):TEXT("FAIL"),T.DrivenTime,T.Samples,T.Sleeping,T.EndDriveSpeed,Delta,T.Expected,T.Peak,Speed,T.AnchorError,T.AxisError);
        }
    }
    if (!bDrive) { bCut=true; }
    if (bReport) { NextReport+=1; }
    if (Elapsed>=6.0)
    {
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab D22 SUMMARY setup=%d/8 response=%d/8 t=%.3f"),SetupOK,ResponseOK,Elapsed);
        SetActorTickEnabled(false);
    }
    Elapsed+=DeltaSeconds;
}

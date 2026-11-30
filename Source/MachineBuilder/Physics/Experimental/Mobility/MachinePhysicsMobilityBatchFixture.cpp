#include "Physics/Experimental/Mobility/MachinePhysicsMobilityBatchFixture.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SceneComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Math/RotationMatrix.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

namespace
{
    const TCHAR* MobilityNames[] = {TEXT("WHEEL-001"),TEXT("WHEEL-002"),TEXT("WHEEL-003"),TEXT("WHEEL-004"),TEXT("SUSP-001"),TEXT("SUSP-002")};
    constexpr int32 MobilityCount = UE_ARRAY_COUNT(MobilityNames);
    constexpr double Radius = 30.0;
    constexpr double SpringK = 4000.0; // kg/s^2 (UE force per cm)
    constexpr double SpringD = 500.0; // kg/s
    constexpr double SpringMass = 20.0;
    constexpr double DriveEnd = 3.5;
    constexpr double Finish = 6.5;
    constexpr double TorqueLimit = 250000.0; // 25 Nm
}
AMachinePhysicsMobilityBatchFixture::AMachinePhysicsMobilityBatchFixture()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
UPhysicalMaterial* AMachinePhysicsMobilityBatchFixture::MakeMaterial(float Friction)
{
    UPhysicalMaterial* M=NewObject<UPhysicalMaterial>(this);
    M->Friction=Friction; M->StaticFriction=Friction; M->Restitution=0;
    M->SleepLinearVelocityThreshold=0; M->SleepAngularVelocityThreshold=0;
    M->SleepCounterThreshold=100000;
    return M;
}
void AMachinePhysicsMobilityBatchFixture::InitBody(UPrimitiveComponent* C,const FVector& Position,float Mass,UPhysicalMaterial* Material,bool bCollision)
{
    AddInstanceComponent(C); OwnedComponents.Add(C);
    C->SetMobility(EComponentMobility::Movable);
    C->SetWorldLocation(Position);
    C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    C->SetCollisionObjectType(Mass>0?ECC_PhysicsBody:ECC_WorldStatic);
    C->SetCollisionResponseToAllChannels(bCollision?ECR_Block:ECR_Ignore);
    C->SetPhysMaterialOverride(Material);
    C->SetLinearDamping(0); C->SetAngularDamping(0);
    C->SetEnableGravity(Mass>0);
    C->RegisterComponent();
    if(Mass>0) { C->SetSimulatePhysics(true); C->SetMassOverrideInKg(NAME_None,Mass,true); }
}
UBoxComponent* AMachinePhysicsMobilityBatchFixture::MakeBox(const FVector& Position,const FVector& Extent,float Mass,UPhysicalMaterial* Material,bool bCollision)
{
    UBoxComponent* C=NewObject<UBoxComponent>(this); C->InitBoxExtent(Extent);
    InitBody(C,Position,Mass,Material,bCollision); return C;
}
USphereComponent* AMachinePhysicsMobilityBatchFixture::MakeWheel(const FVector& Position,UPhysicalMaterial* Material)
{
    USphereComponent* C=NewObject<USphereComponent>(this); C->InitSphereRadius(Radius);
    InitBody(C,Position,5.0f,Material,true); return C;
}
UPhysicsConstraintComponent* AMachinePhysicsMobilityBatchFixture::MakeJoint(UPrimitiveComponent* A,UPrimitiveComponent* B,const FVector& Position,const FVector& Axis,bool bSlider)
{
    UPhysicsConstraintComponent* J=NewObject<UPhysicsConstraintComponent>(this);
    AddInstanceComponent(J); OwnedComponents.Add(J);
    J->SetWorldLocationAndRotation(Position,FRotationMatrix::MakeFromX(Axis).Rotator());
    J->SetLinearYLimit(LCM_Locked,0); J->SetLinearZLimit(LCM_Locked,0);
    J->SetLinearXLimit(bSlider?LCM_Free:LCM_Locked,0);
    J->SetAngularSwing1Limit(ACM_Locked,0); J->SetAngularSwing2Limit(ACM_Locked,0);
    J->SetAngularTwistLimit(bSlider?ACM_Locked:ACM_Free,0);
    J->SetDisableCollision(true); J->RegisterComponent(); J->SetConstrainedComponents(A,NAME_None,B,NAME_None);
    return J;
}
void AMachinePhysicsMobilityBatchFixture::Setup(int32 I)
{
    FTrial& T=Trials.AddDefaulted_GetRef();
    const FVector Origin=GetActorLocation()+FVector(0,2000.0*I,0);
    UPhysicalMaterial* M=I==2?LowFriction.Get():HighFriction.Get();
    if(I<4)
    {
        T.Floor=MakeBox(Origin+FVector(0,0,-10),FVector(3000,600,10),0,M,true);
        T.Body=MakeBox(Origin+FVector(0,0,60),FVector(85,38,15),60,M,true);
        T.Start=T.Body->GetComponentLocation();
        for(int32 X=0;X<2;++X) for(int32 Y=0;Y<2;++Y)
        {
            const FVector Local(X?65:-65,Y?55:-55,-30);
            USphereComponent* W=MakeWheel(T.Start+Local,M);
            T.Wheels.Add(W); T.Axles.Add(Local);
            T.Joints.Add(MakeJoint(T.Body,W,W->GetComponentLocation(),FVector::RightVector,false));
        }
        T.bSetup=T.Body->IsSimulatingPhysics()&&FMath::Abs(T.Body->GetMass()-60)<0.1&&T.Wheels.Num()==4;
        for(int32 J=0;J<T.Wheels.Num();++J)
            T.bSetup &= T.Wheels[J]->IsSimulatingPhysics()&&FMath::Abs(T.Wheels[J]->GetMass()-5)<0.1&&T.Joints[J]->ConstraintInstance.IsValidConstraintInstance();
    }
    else
    {
        T.Support=MakeBox(Origin+FVector(0,0,350),FVector(20),0,M,false);
        T.Body=MakeBox(Origin+FVector(0,0,250),FVector(25),SpringMass,M,false);
        T.Start=T.Body->GetComponentLocation();
        T.Slider=MakeJoint(T.Support,T.Body,T.Start,FVector::UpVector,true);
        T.bSetup=T.Body->IsSimulatingPhysics()&&FMath::Abs(T.Body->GetMass()-SpringMass)<0.1&&T.Slider->ConstraintInstance.IsValidConstraintInstance();
    }
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHF1A %s START setup=%d mass=%.3f wheels=%d friction=%.3f"),MobilityNames[I],T.bSetup,T.Body->GetMass(),T.Wheels.Num(),M->Friction);
}
void AMachinePhysicsMobilityBatchFixture::BeginPlay()
{
    Super::BeginPlay();
    if(!GetActorRotation().IsNearlyZero()||!GetActorScale3D().Equals(FVector::OneVector))
    { UE_LOG(LogTemp,Error,TEXT("MBPhysicsLab BATCHF1A requires zero rotation and unit scale")); SetActorTickEnabled(false); return; }
    HighFriction=MakeMaterial(1.0f); LowFriction=MakeMaterial(0.01f);
    for(int32 I=0;I<MobilityCount;++I) Setup(I);
}
void AMachinePhysicsMobilityBatchFixture::UpdateWheel(FTrial& T,int32 I)
{
    if(!T.bSetup) return;
    const FVector Pos=T.Body->GetComponentLocation();
    const FVector V=T.Body->GetPhysicsLinearVelocity();
    const FVector Axis=T.Body->GetRightVector();
    const FVector Forward=T.Body->GetForwardVector();
    const double Distance=Pos.X-T.Start.X;
    const double Speed=V.X;
    const double Tilt=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(T.Body->GetUpVector(),FVector::UpVector),-1.0,1.0)));
    T.PeakTilt=FMath::Max(T.PeakTilt,Tilt); T.MinHeight=FMath::Min(T.MinHeight,Pos.Z-T.Start.Z+60.0);
    T.PeakSide=FMath::Max(T.PeakSide,FMath::Abs(Pos.Y-T.Start.Y));
    double Slip=0;
    const bool bDrive=I!=0&&Elapsed>=0.5&&Elapsed<DriveEnd;
    const bool bBrake=I==3&&Elapsed>=DriveEnd;
    for(int32 J=0;J<T.Wheels.Num();++J)
    {
        USphereComponent* W=T.Wheels[J];
        const double Spin=FVector::DotProduct(W->GetPhysicsAngularVelocityInRadians(),Axis);
        const double RelativeSpin=Spin-FVector::DotProduct(T.Body->GetPhysicsAngularVelocityInRadians(),Axis);
        const double WheelSpeed=FVector::DotProduct(W->GetPhysicsLinearVelocity(),Forward);
        Slip=FMath::Max(Slip,FMath::Abs(Spin*Radius-WheelSpeed));
        T.PeakWheelRate=FMath::Max(T.PeakWheelRate,FMath::Abs(Spin));
        T.PeakAnchor=FMath::Max(T.PeakAnchor,FVector::Dist(W->GetComponentLocation(),T.Body->GetComponentTransform().TransformPosition(T.Axles[J])));
        const double Torque=bDrive?FMath::Clamp((6.0-RelativeSpin)*100000.0,-TorqueLimit,TorqueLimit):bBrake?FMath::Clamp(-RelativeSpin*100000.0,-TorqueLimit,TorqueLimit):0.0;
        if(bDrive||bBrake)
        {
            W->AddTorqueInRadians(Axis*Torque,NAME_None,false);
            T.Body->AddTorqueInRadians(-Axis*Torque,NAME_None,false);
            T.PeakTorque=FMath::Max(T.PeakTorque,FMath::Abs(Torque));
        }
        DrawDebugSphere(GetWorld(),W->GetComponentLocation(),Radius,12,FColor::Cyan,false,0,0,1);
        DrawDebugLine(GetWorld(),W->GetComponentLocation(),W->GetComponentLocation()+W->GetForwardVector()*Radius,FColor::Yellow,false,0,0,2);
    }
    if(bDrive) T.PeakSlip=FMath::Max(T.PeakSlip,Slip);
    if(!T.bDriveSampled&&Elapsed>=DriveEnd)
    { T.bDriveSampled=true; T.DriveDistance=Distance; T.DriveSpeed=Speed; T.DriveSlip=Slip; }
}
void AMachinePhysicsMobilityBatchFixture::UpdateSpring(FTrial& T,int32 I)
{
    if(!T.bSetup) return;
    const FVector Pos=T.Body->GetComponentLocation();
    const FVector V=T.Body->GetPhysicsLinearVelocity();
    const double Sag=T.Start.Z-Pos.Z;
    const double Force=FMath::Clamp(SpringK*Sag-SpringD*V.Z,-100000.0,100000.0);
    T.Body->AddForce(FVector(0,0,Force),NAME_None,false);
    T.PeakForce=FMath::Max(T.PeakForce,FMath::Abs(Force));
    T.PeakSide=FMath::Max(T.PeakSide,FVector(Pos.X-T.Start.X,Pos.Y-T.Start.Y,0).Size());
    if(I==5&&!T.bImpulse&&Elapsed>=2.0)
    {
        T.BeforeImpulseSag=Sag; T.bImpulse=true;
        T.Body->AddImpulse(FVector(0,0,-2000),NAME_None,false);
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHF1A SUSP-002 IMPULSE t=%.3f sag=%.3f"),Elapsed,Sag);
    }
    if(T.bImpulse) T.PeakAfterDeviation=FMath::Max(T.PeakAfterDeviation,FMath::Abs(Sag-T.BeforeImpulseSag));
}
void AMachinePhysicsMobilityBatchFixture::Report()
{
    int32 SetupCount=0,Passed=0;
    for(int32 I=0;I<Trials.Num();++I)
    {
        FTrial& T=Trials[I];
        const FVector Pos=T.Body->GetComponentLocation(); const FVector V=T.Body->GetPhysicsLinearVelocity();
        bool bPass=T.bSetup;
        if(I<4)
        {
            const double Distance=Pos.X-T.Start.X;
            bPass &= T.bDriveSampled&&T.PeakAnchor<=2&&T.PeakTilt<=20&&T.MinHeight>=40&&T.PeakSide<=30&&FMath::IsFinite(Distance)&&FMath::IsFinite(V.X);
            if(I==0) bPass &= FMath::Abs(Distance)<=5&&V.Size()<=2&&T.PeakTorque==0;
            if(I==1) bPass &= T.DriveDistance>=100&&T.DriveSpeed>=60&&T.DriveSlip<=100;
            if(I==2) bPass &= Trials[1].DriveDistance>=100&&T.DriveDistance<Trials[1].DriveDistance*0.6&&T.PeakWheelRate>=3&&T.PeakSlip>=50;
            if(I==3) bPass &= T.DriveDistance>=100&&T.DriveSpeed>=60&&V.Size()<=5&&Distance>=T.DriveDistance-5;
            UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHF1A %s RESULT: %s setup=%d distance=%.3f speed=%.3f driveDistance=%.3f driveSpeed=%.3f driveSlip=%.3f peakSlip=%.3f peakWheelRate=%.3f anchor=%.3f tilt=%.3f side=%.3f minHeight=%.3f peakTorqueNm=%.3f"),MobilityNames[I],bPass?TEXT("PASS"):TEXT("FAIL"),T.bSetup,Distance,V.X,T.DriveDistance,T.DriveSpeed,T.DriveSlip,T.PeakSlip,T.PeakWheelRate,T.PeakAnchor,T.PeakTilt,T.PeakSide,T.MinHeight,T.PeakTorque/10000.0);
        }
        else
        {
            const double Sag=T.Start.Z-Pos.Z;
            const double Expected=-SpringMass*GetWorld()->GetGravityZ()/SpringK;
            bPass &= FMath::IsFinite(Sag)&&FMath::Abs(Sag-Expected)<=0.5&&V.Size()<=2&&T.PeakSide<=1;
            if(I==5) bPass &= T.bImpulse&&FMath::Abs(T.BeforeImpulseSag-Expected)<=0.5&&T.PeakAfterDeviation>=1;
            UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHF1A %s RESULT: %s setup=%d sag=%.3f expectedSag=%.3f speed=%.3f side=%.3f impulse=%d beforeSag=%.3f peakDeviation=%.3f peakForceN=%.3f"),MobilityNames[I],bPass?TEXT("PASS"):TEXT("FAIL"),T.bSetup,Sag,Expected,V.Size(),T.PeakSide,T.bImpulse,T.BeforeImpulseSag,T.PeakAfterDeviation,T.PeakForce/100.0);
        }
        SetupCount+=T.bSetup?1:0; Passed+=bPass?1:0;
    }
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHF1A SUMMARY: setup=%d/%d passed=%d/%d t=%.3f"),SetupCount,MobilityCount,Passed,MobilityCount,Elapsed);
}
void AMachinePhysicsMobilityBatchFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds); Elapsed+=DeltaSeconds;
    if(Elapsed>=Finish) { Report(); SetActorTickEnabled(false); return; }
    for(int32 I=0;I<Trials.Num();++I)
    {
        FTrial& T=Trials[I];
        if(I<4) UpdateWheel(T,I); else UpdateSpring(T,I);
        if(IsValid(T.Body)) DrawDebugBox(GetWorld(),T.Body->GetComponentLocation(),T.Body->GetUnscaledBoxExtent(),T.Body->GetComponentQuat(),FColor::Green,false,0,0,1);
        if(IsValid(T.Floor)) DrawDebugBox(GetWorld(),T.Floor->GetComponentLocation(),T.Floor->GetUnscaledBoxExtent(),FColor::White,false,0,0,1);
        if(Elapsed>=NextSample&&T.bSetup)
            UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHF1A %s SAMPLE t=%.3f delta=%s velocity=%s"),MobilityNames[I],Elapsed,*(T.Body->GetComponentLocation()-T.Start).ToString(),*T.Body->GetPhysicsLinearVelocity().ToString());
    }
    if(Elapsed>=NextSample) NextSample+=1;
}

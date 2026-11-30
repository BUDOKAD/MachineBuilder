#include "Physics/Experimental/Mobility/MachinePhysicsAdvancedSuspensionFixture.h"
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
    const TCHAR* Names[]={TEXT("SUSP-003"),TEXT("SUSP-004"),TEXT("SUSP-005"),TEXT("SUSP-006"),TEXT("SUSP-007"),TEXT("SUSP-008"),TEXT("SUSP-009"),TEXT("SUSP-011")};
    constexpr int32 Count=UE_ARRAY_COUNT(Names);
    bool IsVehicle(int32 I) { return I==0||I==2||I==3||I==4; }
}
AMachinePhysicsAdvancedSuspensionFixture::AMachinePhysicsAdvancedSuspensionFixture()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
UPhysicalMaterial* AMachinePhysicsAdvancedSuspensionFixture::MakeMaterial(float Friction)
{
    UPhysicalMaterial* M=NewObject<UPhysicalMaterial>(this);
    M->Friction=Friction; M->StaticFriction=Friction; M->Restitution=0;
    M->SleepLinearVelocityThreshold=0; M->SleepAngularVelocityThreshold=0;
    M->SleepCounterThreshold=100000;
    return M;
}
void AMachinePhysicsAdvancedSuspensionFixture::InitBody(UPrimitiveComponent* C,const FVector& Position,float Mass,UPhysicalMaterial* InMaterial,bool bCollision)
{
    AddInstanceComponent(C); OwnedComponents.Add(C);
    C->SetMobility(EComponentMobility::Movable);
    C->SetWorldLocation(Position);
    C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    C->SetCollisionObjectType(Mass>0?ECC_PhysicsBody:ECC_WorldStatic);
    C->SetCollisionResponseToAllChannels(bCollision?ECR_Block:ECR_Ignore);
    C->SetPhysMaterialOverride(InMaterial);
    C->SetLinearDamping(0); C->SetAngularDamping(0);
    C->SetEnableGravity(Mass>0);
    C->RegisterComponent();
    if(Mass>0) { C->SetSimulatePhysics(true); C->SetMassOverrideInKg(NAME_None,Mass,true); }
}
UBoxComponent* AMachinePhysicsAdvancedSuspensionFixture::MakeBox(const FVector& Position,const FVector& Extent,float Mass,UPhysicalMaterial* InMaterial,bool bCollision)
{
    UBoxComponent* C=NewObject<UBoxComponent>(this); C->InitBoxExtent(Extent);
    InitBody(C,Position,Mass,InMaterial,bCollision); return C;
}
UPhysicsConstraintComponent* AMachinePhysicsAdvancedSuspensionFixture::MakeJoint(UPrimitiveComponent* A,UPrimitiveComponent* B,const FVector& Position,const FVector& Axis,bool bSlider)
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
void AMachinePhysicsAdvancedSuspensionFixture::Setup(int32 I)
{
    FTrial& T=Trials.AddDefaulted_GetRef();
    const FVector O=GetActorLocation()+FVector(0,2500.0*I,0);
    if(IsVehicle(I))
    {
        T.Mass=I==2?600:100;
        T.Floor=MakeBox(O+FVector(0,0,-10),FVector(3500,1000,10),0,Material,true);
        T.Body=MakeBox(O+FVector(0,0,180),FVector(150,45,20),T.Mass,Material,true);
        T.Start=T.Body->GetComponentLocation();
        for(int32 J=0;J<4;++J)
        {
            const bool Front=J>=2;
            const double R=Front?120:35;
            const double Y=(J%2?1:-1)*(Front?180:85)+(I==3&&Front?35:0);
            const FVector Local(Front?210:-170,Y,R-180);
            USphereComponent* W=NewObject<USphereComponent>(this); W->InitSphereRadius(R);
            InitBody(W,T.Start+Local,Front?(I==2?100:25):10,Material,true);
            T.Wheels.Add(W); T.Radii.Add(R); T.Axles.Add(Local);
            T.Joints.Add(MakeJoint(T.Body,W,W->GetComponentLocation(),FVector::RightVector,false));
        }
        if(I==4) MakeBox(O+FVector(520,0,12.5),FVector(35,400,12.5),0,Material,true);
        T.bSetup=T.Body->IsSimulatingPhysics()&&T.Wheels.Num()==4;
        for(int32 J=0;J<4;++J) T.bSetup &= T.Wheels[J]->IsSimulatingPhysics()&&T.Joints[J]->ConstraintInstance.IsValidConstraintInstance();
    }
    else
    {
        T.Mass=I==1?100:40; T.K=I==1?1000:4000; T.D=I==1?650:600; T.Travel=I==1?150:60;
        T.Support=MakeBox(O+FVector(0,0,450),FVector(20),0,Material,false);
        T.Body=MakeBox(O+FVector(0,0,300),FVector(25),T.Mass,Material,false);
        T.Start=T.Body->GetComponentLocation();
        if(I==5)
        {
            T.Arm=MakeBox(O+FVector(0,0,375),FVector(20,20,45),20,Material,false);
            T.Joints.Add(MakeJoint(T.Support,T.Arm,T.Support->GetComponentLocation(),FVector::RightVector,false));
            T.Slider=MakeJoint(T.Arm,T.Body,T.Start,FVector::UpVector,true);
        }
        else T.Slider=MakeJoint(T.Support,T.Body,T.Start,FVector::UpVector,true);
        T.Slider->SetLinearXLimit(LCM_Limited,T.Travel);
        T.bSetup=T.Body->IsSimulatingPhysics()&&T.Slider->ConstraintInstance.IsValidConstraintInstance();
        if(I==5) T.bSetup &= T.Joints[0]->ConstraintInstance.IsValidConstraintInstance();
    }
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A2 %s START setup=%d mass=%.3f wheels=%d travel=%.3f"),Names[I],T.bSetup,T.Mass,T.Wheels.Num(),T.Travel);
}
void AMachinePhysicsAdvancedSuspensionFixture::BeginPlay()
{
    Super::BeginPlay();
    if(!GetActorRotation().IsNearlyZero()||!GetActorScale3D().Equals(FVector::OneVector)) { SetActorTickEnabled(false); return; }
    Material=MakeMaterial(1);
    for(int32 I=0;I<Count;++I) Setup(I);
}
void AMachinePhysicsAdvancedSuspensionFixture::Update(FTrial& T,int32 I,float Dt)
{
    if(!T.bSetup) return;
    const FVector P=T.Body->GetComponentLocation(), V=T.Body->GetPhysicsLinearVelocity();
    const FVector Up=T.Body->GetUpVector();
    const double Tilt=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Up.Z,-1.0,1.0)));
    T.PeakTilt=FMath::Max(T.PeakTilt,Tilt);
    if(IsVehicle(I))
    {
        const FVector Axis=T.Body->GetRightVector();
        for(int32 J=0;J<T.Wheels.Num();++J)
        {
            auto* W=T.Wheels[J]; const double R=T.Radii[J];
            const double Spin=FVector::DotProduct(W->GetPhysicsAngularVelocityInRadians()-T.Body->GetPhysicsAngularVelocityInRadians(),Axis);
            const double Limit=I==2?5000000.0:1000000.0;
            const double Torque=Elapsed>0.5?FMath::Clamp((150.0/R-Spin)*250000.0,-Limit,Limit):0.0;
            W->AddTorqueInRadians(Axis*Torque,NAME_None,false); T.Body->AddTorqueInRadians(-Axis*Torque,NAME_None,false);
            T.PeakTorque=FMath::Max(T.PeakTorque,FMath::Abs(Torque)/10000.0);
            T.PeakAnchor=FMath::Max(T.PeakAnchor,FVector::Dist(W->GetComponentLocation(),T.Body->GetComponentTransform().TransformPosition(T.Axles[J])));
            DrawDebugSphere(GetWorld(),W->GetComponentLocation(),R,16,FColor::Cyan,false,0,0,2);
        }
    }
    else
    {
        const double Sag=T.Start.Z-P.Z;
        if(Elapsed>=2&&!T.bEvent)
        {
            T.bEvent=true; T.Before=Sag;
            if(I==5) T.Body->AddImpulse(FVector(0,0,-4000),NAME_None,false);
            if(I==6) T.Target= -15;
            if(I==7) T.K*=0.5;
        }
        const double Force=FMath::Clamp(T.K*(Sag-T.Target)-T.D*V.Z,-300000.0,300000.0);
        T.Body->AddForce(FVector(0,0,Force),NAME_None,false);
        if(I==5) T.Arm->AddForce(FVector(0,0,-Force),NAME_None,false);
        if(I==6)
        {
            const double Power=20+FMath::Abs(Force*V.Z)/10000.0;
            T.PeakPower=FMath::Max(T.PeakPower,Power); T.Energy+=Power*Dt;
        }
        T.PeakForce=FMath::Max(T.PeakForce,FMath::Abs(Force)/100.0);
        T.PeakSag=FMath::Max(T.PeakSag,FMath::Abs(Sag));
        if(T.bEvent) T.AfterPeak=FMath::Max(T.AfterPeak,FMath::Abs(Sag-T.Before));
    }
    T.PeakSide=FMath::Max(T.PeakSide,FMath::Abs(P.Y-T.Start.Y));
    DrawDebugBox(GetWorld(),P,T.Body->GetUnscaledBoxExtent(),T.Body->GetComponentQuat(),FColor::Green,false,0,0,2);
}
void AMachinePhysicsAdvancedSuspensionFixture::Report()
{
    int32 SetupCount=0, Passed=0;
    for(int32 I=0;I<Trials.Num();++I)
    {
        FTrial& T=Trials[I]; const FVector P=T.Body->GetComponentLocation(), V=T.Body->GetPhysicsLinearVelocity();
        const double Sag=T.Start.Z-P.Z, Expected=T.Target-T.Mass*GetWorld()->GetGravityZ()/T.K;
        bool Pass=T.bSetup;
        if(IsVehicle(I)) Pass &= P.X-T.Start.X>(I==4?650:300)&&T.PeakAnchor<5&&T.PeakTilt<35&&T.PeakSide<150;
        else Pass &= FMath::Abs(Sag-Expected)<2&&V.Size()<3&&T.PeakSag<=T.Travel+2;
        if(I==5) Pass &= T.bEvent&&T.AfterPeak>0.5;
        if(I==6) Pass &= T.bEvent&&T.Energy>0;
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A2 %s RESULT: %s setup=%d distance=%.3f speed=%.3f sag=%.3f expectedSag=%.3f peakSag=%.3f peakForceN=%.3f tilt=%.3f anchor=%.3f side=%.3f torqueNm=%.3f event=%d eventDeviation=%.3f energyJ=%.3f peakPowerW=%.3f"),Names[I],Pass?TEXT("PASS"):TEXT("FAIL"),T.bSetup,P.X-T.Start.X,V.Size(),Sag,Expected,T.PeakSag,T.PeakForce,T.PeakTilt,T.PeakAnchor,T.PeakSide,T.PeakTorque,T.bEvent,T.AfterPeak,T.Energy,T.PeakPower);
        SetupCount+=T.bSetup?1:0; Passed+=Pass?1:0;
    }
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A2 SUMMARY: setup=%d/%d passed=%d/%d t=%.3f"),SetupCount,Count,Passed,Count,Elapsed);
}
void AMachinePhysicsAdvancedSuspensionFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds); Elapsed+=DeltaSeconds;
    if(Elapsed>=8) { Report(); SetActorTickEnabled(false); return; }
    for(int32 I=0;I<Trials.Num();++I) Update(Trials[I],I,DeltaSeconds);
    if(Elapsed>=NextSample)
    {
        for(int32 I=0;I<Trials.Num();++I) UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A2 %s SAMPLE t=%.3f delta=%s"),Names[I],Elapsed,*(Trials[I].Body->GetComponentLocation()-Trials[I].Start).ToString());
        NextSample+=1;
    }
}

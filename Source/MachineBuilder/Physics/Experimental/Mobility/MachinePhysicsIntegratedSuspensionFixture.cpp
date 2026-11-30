#include "Physics/Experimental/Mobility/MachinePhysicsIntegratedSuspensionFixture.h"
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
    const TCHAR* Names[]={TEXT("SUSP-010"),TEXT("SUSP-012"),TEXT("SUSP-013"),TEXT("SUSP-014"),TEXT("SUSP-015"),TEXT("SUSP-016")};
    constexpr int32 Count=UE_ARRAY_COUNT(Names);
    constexpr double PowerBudget=1600.0;
    bool IsDriving(int32 I) { return I>=2; }
    bool HasASM(int32 I) { return I==1 || I==3; }
}
AMachinePhysicsIntegratedSuspensionFixture::AMachinePhysicsIntegratedSuspensionFixture()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
UPhysicalMaterial* AMachinePhysicsIntegratedSuspensionFixture::MakeMaterial(float Friction)
{
    UPhysicalMaterial* M=NewObject<UPhysicalMaterial>(this);
    M->Friction=Friction; M->StaticFriction=Friction; M->Restitution=0;
    M->SleepLinearVelocityThreshold=0; M->SleepAngularVelocityThreshold=0;
    M->SleepCounterThreshold=100000;
    return M;
}
void AMachinePhysicsIntegratedSuspensionFixture::InitBody(UPrimitiveComponent* C,const FVector& Position,float Mass,UPhysicalMaterial* InMaterial,bool bCollision)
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
UBoxComponent* AMachinePhysicsIntegratedSuspensionFixture::MakeBox(const FVector& Position,const FVector& Extent,float Mass,UPhysicalMaterial* InMaterial,bool bCollision)
{
    UBoxComponent* C=NewObject<UBoxComponent>(this); C->InitBoxExtent(Extent);
    InitBody(C,Position,Mass,InMaterial,bCollision); return C;
}
UPhysicsConstraintComponent* AMachinePhysicsIntegratedSuspensionFixture::MakeJoint(UPrimitiveComponent* A,UPrimitiveComponent* B,const FVector& Position,const FVector& Axis,bool bSlider)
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
void AMachinePhysicsIntegratedSuspensionFixture::Setup(int32 I)
{
    FTrial& T=Trials.AddDefaulted_GetRef();
    const FVector O=GetActorLocation()+FVector(0,3200.0*I,0);
    MakeBox(O+FVector(0,0,-10),FVector(4000,1200,10),0,Material,true);
    const bool bMixed=I==2 || I==3;
    T.Body=MakeBox(O+FVector(0,0,200),FVector(145,48,20),bMixed?200:100,Material,true);
    T.Start=T.Body->GetComponentLocation();
    T.bSetup=T.Body->IsSimulatingPhysics();
    for(int32 J=0;J<4;++J)
    {
        FCorner& C=T.Corners[J];
        const bool bFront=J>=2;
        C.Radius=bMixed&&bFront?120:35;
        const double Y=(J%2?1.0:-1.0)*(bMixed&&bFront?180:90);
        C.Local=FVector(bFront?210:-170,Y,C.Radius-180);
        const FVector P=T.Start+C.Local;
        C.Hub=MakeBox(P,FVector(10),5,Material,false);
        C.Wheel=NewObject<USphereComponent>(this);
        C.Wheel->InitSphereRadius(C.Radius);
        InitBody(C.Wheel,P,bMixed&&bFront?25:10,Material,true);
        C.Slider=MakeJoint(T.Body,C.Hub,P,FVector::UpVector,true);
        C.Slider->SetLinearXLimit(LCM_Limited,60);
        C.Axle=MakeJoint(C.Hub,C.Wheel,P,FVector::RightVector,false);
        // Preload: nominal quarter of sprung chassis weight, in UE force units.
        C.Rest=T.Body->GetMass()*980.0/4.0/8000.0;
        T.bSetup &= C.Hub->IsSimulatingPhysics() && C.Wheel->IsSimulatingPhysics()
            && C.Slider->ConstraintInstance.IsValidConstraintInstance() && C.Axle->ConstraintInstance.IsValidConstraintInstance();
    }
    // Raised patch under one side in stationary leveling trials, and low road bumps in moving trials.
    if(I<=1) MakeBox(O+FVector(0,90,10),FVector(300,45,10),0,Material,true);
    if(I==3)
    {
        MakeBox(O+FVector(480,-110,7.5),FVector(45,180,7.5),0,Material,true);
        MakeBox(O+FVector(850,110,10),FVector(60,180,10),0,Material,true);
    }
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A3 %s START setup=%d mass=%.3f frontRadius=%.3f rearRadius=%.3f asm=%d"),Names[I],T.bSetup,T.Body->GetMass(),T.Corners[2].Radius,T.Corners[0].Radius,HasASM(I));
}
void AMachinePhysicsIntegratedSuspensionFixture::BeginPlay()
{
    Super::BeginPlay();
    if(!GetActorRotation().IsNearlyZero()||!GetActorScale3D().Equals(FVector::OneVector)) { SetActorTickEnabled(false); return; }
    Material=MakeMaterial(1);
    for(int32 I=0;I<Count;++I) Setup(I);
}
void AMachinePhysicsIntegratedSuspensionFixture::Update(FTrial& T,int32 I,float Dt)
{
    if(!T.bSetup) return;
    const FVector Up=T.Body->GetUpVector();
    const FVector P=T.Body->GetComponentLocation();
    const FVector W=T.Body->GetPhysicsAngularVelocityInRadians();
    const double Tilt=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Up.Z,-1.0,1.0)));
    T.PeakTilt=FMath::Max(T.PeakTilt,Tilt);
    T.PeakHeightDelta=FMath::Max(T.PeakHeightDelta,FMath::Abs(P.Z-T.Start.Z));
    if(Elapsed>=3&&!T.bEvent)
    {
        T.bEvent=true; T.BeforeTilt=Tilt; T.EventEnergy=T.Energy;
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A3 %s EVENT t=%.3f tilt=%.3f energyJ=%.3f"),Names[I],Elapsed,Tilt,T.Energy);
    }
    const bool bPowered=Elapsed>=1 && !(I==5&&T.bEvent);
    const double Supply=bPowered?PowerBudget:0;
    // One coordinator: suspension counters tilt through vertical forces; ASM supplies a smaller residual torque.
    const FVector ErrorAxis=FVector::CrossProduct(Up,FVector::UpVector);
    const FVector HorizontalW(W.X,W.Y,0);
    const FVector Correction=ErrorAxis*1800000.0-HorizontalW*300000.0;
    double Active[4]={}; double Passive[4]={};
    FVector Points[4]; FVector RelV[4];
    double RequestedPower=bPowered?20.0:0.0;
    FVector ASM=FVector::ZeroVector;
    if(bPowered&&HasASM(I)) ASM=(Correction*0.25).GetClampedToMaxSize(2500000.0);
    if(bPowered&&HasASM(I)) RequestedPower+=10+0.4*ASM.Size()/10000.0+FMath::Abs(FVector::DotProduct(ASM,W))/8000.0;
    for(int32 J=0;J<4;++J)
    {
        FCorner& C=T.Corners[J];
        Points[J]=T.Body->GetComponentTransform().TransformPosition(C.Local);
        const FVector D=C.Hub->GetComponentLocation()-Points[J];
        const double Travel=FVector::DotProduct(D,Up);
        RelV[J]=C.Hub->GetPhysicsLinearVelocity()-T.Body->GetPhysicsLinearVelocityAtPoint(Points[J]);
        const double Speed=FVector::DotProduct(RelV[J],Up);
        const double Health=(I==4&&T.bEvent&&J==0)?0.35:1.0;
        Passive[J]=FMath::Clamp((8000.0*(Travel+C.Rest)+800.0*Speed)*Health,-350000.0,350000.0);
        if(bPowered)
        {
            const FVector Lever=Points[J]-T.Body->GetCenterOfMass();
            const FVector TorqueAxis=FVector::CrossProduct(Lever,Up);
            Active[J]=FMath::Clamp(FVector::DotProduct(Correction,TorqueAxis)/(4.0*FMath::Max(1.0,TorqueAxis.SizeSquared())),-100000.0,100000.0);
            RequestedPower+=0.02*FMath::Abs(Active[J])/100.0+FMath::Abs(Active[J]*Speed)/8000.0;
        }
        T.PeakTravel=FMath::Max(T.PeakTravel,FMath::Abs(Travel));
        T.PeakAnchor=FMath::Max(T.PeakAnchor,FVector::Dist(C.Hub->GetComponentLocation(),C.Wheel->GetComponentLocation()));
    }
    const double Scale=bPowered?FMath::Min(1.0,Supply/FMath::Max(1.0,RequestedPower)):0.0;
    const double Power=RequestedPower*Scale;
    T.PeakBudgetOver=FMath::Max(T.PeakBudgetOver,Power-Supply);
    T.Energy+=Power*Dt; T.PeakPower=FMath::Max(T.PeakPower,Power);
    ASM*=Scale;
    T.Body->AddTorqueInRadians(ASM,NAME_None,false);
    T.PeakASM=FMath::Max(T.PeakASM,ASM.Size()/10000.0);
    if(T.bEvent) T.AfterASM=FMath::Max(T.AfterASM,ASM.Size()/10000.0);
    for(int32 J=0;J<4;++J)
    {
        FCorner& C=T.Corners[J];
        const double Applied=Active[J]*Scale;
        const FVector Force=Up*(Passive[J]+Applied);
        T.Body->AddForceAtLocation(Force,Points[J]);
        C.Hub->AddForce(-Force,NAME_None,false);
        T.PeakActive=FMath::Max(T.PeakActive,FMath::Abs(Applied)/100.0);
        if(T.bEvent) T.AfterActive=FMath::Max(T.AfterActive,FMath::Abs(Applied)/100.0);
        if(IsDriving(I)&&Elapsed>1.5)
        {
            const FVector Axis=T.Body->GetRightVector();
            const double Spin=FVector::DotProduct(C.Wheel->GetPhysicsAngularVelocityInRadians()-C.Hub->GetPhysicsAngularVelocityInRadians(),Axis);
            const double Torque=FMath::Clamp((100.0/C.Radius-Spin)*250000.0,-1500000.0,1500000.0);
            C.Wheel->AddTorqueInRadians(Axis*Torque,NAME_None,false);
            C.Hub->AddTorqueInRadians(-Axis*Torque,NAME_None,false);
        }
        DrawDebugSphere(GetWorld(),C.Wheel->GetComponentLocation(),C.Radius,16,FColor::Cyan,false,0,0,2);
    }
    if(Elapsed>=7) { T.FinalWindowTilt=FMath::Max(T.FinalWindowTilt,Tilt); ++T.Samples; }
    DrawDebugBox(GetWorld(),P,T.Body->GetUnscaledBoxExtent(),T.Body->GetComponentQuat(),FColor::Green,false,0,0,2);
}
void AMachinePhysicsIntegratedSuspensionFixture::Report()
{
    int32 SetupCount=0,Passed=0;
    for(int32 I=0;I<Trials.Num();++I)
    {
        FTrial& T=Trials[I];
        const FVector P=T.Body->GetComponentLocation();
        const double Distance=P.X-T.Start.X;
        const double Tilt=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(T.Body->GetUpVector().Z,-1.0,1.0)));
        bool Pass=T.bSetup&&T.Samples>0&&T.PeakTravel<=62&&T.PeakAnchor<5&&T.PeakTilt<35&&T.PeakBudgetOver<0.01;
        if(I<=1) Pass &= T.FinalWindowTilt<=5&&T.PeakActive>0&&T.Energy>0;
        if(I==1) Pass &= T.PeakASM>0;
        if(IsDriving(I)) Pass &= Distance>350&&FMath::Abs(P.Y-T.Start.Y)<150&&T.FinalWindowTilt<15;
        if(I==3) Pass &= Distance>650&&T.PeakHeightDelta>2&&T.PeakASM>0;
        if(I==4) Pass &= T.bEvent&&T.AfterActive>0;
        if(I==5) Pass &= T.bEvent&&T.AfterActive<0.001&&T.AfterASM<0.001&&FMath::Abs(T.Energy-T.EventEnergy)<0.01;
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A3 %s RESULT: %s setup=%d distance=%.3f speed=%.3f tilt=%.3f peakTilt=%.3f finalWindowTilt=%.3f beforeEventTilt=%.3f peakTravel=%.3f anchor=%.3f heightDelta=%.3f peakActiveN=%.3f peakASMNm=%.3f afterActiveN=%.3f afterASMNm=%.3f energyJ=%.3f eventEnergyJ=%.3f peakPowerW=%.3f budgetOverW=%.6f"),Names[I],Pass?TEXT("PASS"):TEXT("FAIL"),T.bSetup,Distance,T.Body->GetPhysicsLinearVelocity().Size(),Tilt,T.PeakTilt,T.FinalWindowTilt,T.BeforeTilt,T.PeakTravel,T.PeakAnchor,T.PeakHeightDelta,T.PeakActive,T.PeakASM,T.AfterActive,T.AfterASM,T.Energy,T.EventEnergy,T.PeakPower,T.PeakBudgetOver);
        SetupCount+=T.bSetup?1:0; Passed+=Pass?1:0;
    }
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A3 SUMMARY: setup=%d/%d passed=%d/%d t=%.3f"),SetupCount,Count,Passed,Count,Elapsed);
}
void AMachinePhysicsIntegratedSuspensionFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds); Elapsed+=DeltaSeconds;
    if(Elapsed>=10) { Report(); SetActorTickEnabled(false); return; }
    for(int32 I=0;I<Trials.Num();++I) Update(Trials[I],I,DeltaSeconds);
    if(Elapsed>=NextSample)
    {
        for(int32 I=0;I<Trials.Num();++I)
        {
            FTrial& T=Trials[I];
            UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A3 %s SAMPLE t=%.3f delta=%s tilt=%.3f energyJ=%.3f"),Names[I],Elapsed,*(T.Body->GetComponentLocation()-T.Start).ToString(),FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(T.Body->GetUpVector().Z,-1.0,1.0))),T.Energy);
        }
        NextSample+=1;
    }
}

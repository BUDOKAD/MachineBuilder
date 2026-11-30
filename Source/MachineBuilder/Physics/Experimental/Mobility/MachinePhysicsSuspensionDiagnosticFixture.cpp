#include "Physics/Experimental/Mobility/MachinePhysicsSuspensionDiagnosticFixture.h"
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
    const TCHAR* Names[]={TEXT("DIAG-001"),TEXT("DIAG-002"),TEXT("DIAG-003"),TEXT("DIAG-004"),TEXT("DIAG-005"),TEXT("DIAG-006"),TEXT("DIAG-007"),TEXT("DIAG-008")};
    constexpr int32 Count=UE_ARRAY_COUNT(Names);
    constexpr double PowerBudget=1600.0;
    bool IsDriving(int32 I) { return I!=0 && I!=7; }
    bool HasASM(int32 I) { return I==6; }
}
AMachinePhysicsSuspensionDiagnosticFixture::AMachinePhysicsSuspensionDiagnosticFixture()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
UPhysicalMaterial* AMachinePhysicsSuspensionDiagnosticFixture::MakeMaterial(float Friction)
{
    UPhysicalMaterial* M=NewObject<UPhysicalMaterial>(this);
    M->Friction=Friction; M->StaticFriction=Friction; M->Restitution=0;
    M->SleepLinearVelocityThreshold=0; M->SleepAngularVelocityThreshold=0;
    M->SleepCounterThreshold=100000;
    return M;
}
void AMachinePhysicsSuspensionDiagnosticFixture::InitBody(UPrimitiveComponent* C,const FVector& Position,float Mass,UPhysicalMaterial* InMaterial,bool bCollision)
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
UBoxComponent* AMachinePhysicsSuspensionDiagnosticFixture::MakeBox(const FVector& Position,const FVector& Extent,float Mass,UPhysicalMaterial* InMaterial,bool bCollision)
{
    UBoxComponent* C=NewObject<UBoxComponent>(this); C->InitBoxExtent(Extent);
    InitBody(C,Position,Mass,InMaterial,bCollision); return C;
}
UPhysicsConstraintComponent* AMachinePhysicsSuspensionDiagnosticFixture::MakeJoint(UPrimitiveComponent* A,UPrimitiveComponent* B,const FVector& Position,const FVector& Axis,bool bSlider)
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
void AMachinePhysicsSuspensionDiagnosticFixture::Setup(int32 I)
{
    FTrial& T=Trials.AddDefaulted_GetRef();
    const FVector O=GetActorLocation()+FVector(0,5000.0*I,0);
    MakeBox(O+FVector(0,0,-10),FVector(4000,1200,10),0,Material,true);
    const bool bMixed=I==5;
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


    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A31 %s START setup=%d mass=%.3f frontRadius=%.3f rearRadius=%.3f asm=%d"),Names[I],T.bSetup,T.Body->GetMass(),T.Corners[2].Radius,T.Corners[0].Radius,HasASM(I));
}
void AMachinePhysicsSuspensionDiagnosticFixture::BeginPlay()
{
    Super::BeginPlay();
    if(!GetActorRotation().IsNearlyZero()||!GetActorScale3D().Equals(FVector::OneVector)) { SetActorTickEnabled(false); return; }
    Material=MakeMaterial(1);
    for(int32 I=0;I<Count;++I) Setup(I);
}
void AMachinePhysicsSuspensionDiagnosticFixture::Update(FTrial& T,int32 I,float Dt)
{
    if(!T.bSetup || T.bStopped) return;
    T.PeakDt=FMath::Max(T.PeakDt,static_cast<double>(Dt));
    const FVector Up=T.Body->GetUpVector();
    const FVector P=T.Body->GetComponentLocation();
    const FVector W=T.Body->GetPhysicsAngularVelocityInRadians();
    const double Tilt=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Up.Z,-1.0,1.0)));
    T.PeakTilt=FMath::Max(T.PeakTilt,Tilt);
    T.PeakHeightDelta=FMath::Max(T.PeakHeightDelta,FMath::Abs(P.Z-T.Start.Z));
    if(Elapsed>=3&&!T.bEvent)
    {
        T.bEvent=true; T.BeforeTilt=Tilt; T.EventEnergy=T.Energy;
        if(I==7) T.Body->AddImpulse(FVector(0,0,-3000),NAME_None,false);
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A31 %s EVENT t=%.3f tilt=%.3f energyJ=%.3f"),Names[I],Elapsed,Tilt,T.Energy);
    }
    T.PeakSpeed=FMath::Max(T.PeakSpeed,T.Body->GetPhysicsLinearVelocity().Size());
    if(T.PeakSpeed>500 || Tilt>45 || T.PeakTravel>65 || T.PeakHubSpeed>700 || P.ContainsNaN() || W.ContainsNaN())
    {
        T.bStopped=true; T.StopTime=Elapsed;
        UE_LOG(LogTemp,Warning,TEXT("MBPhysicsLab F1A31 %s STOP t=%.3f speed=%.3f tilt=%.3f travel=%.3f hubSpeed=%.3f"),Names[I],Elapsed,T.PeakSpeed,Tilt,T.PeakTravel,T.PeakHubSpeed);
        for(FCorner& C:T.Corners) { C.Axle->BreakConstraint(); C.Slider->BreakConstraint(); }
        T.Body->SetSimulatePhysics(false); T.Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        for(FCorner& C:T.Corners) { C.Hub->SetSimulatePhysics(false); C.Wheel->SetSimulatePhysics(false); C.Hub->SetCollisionEnabled(ECollisionEnabled::NoCollision); C.Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
        return;
    }
    const bool bPowered=Elapsed>=1 && (I==4 || I==5 || I==6);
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
        T.PeakSliderSide=FMath::Max(T.PeakSliderSide,(D-Up*Travel).Size());
        RelV[J]=C.Hub->GetPhysicsLinearVelocity()-T.Body->GetPhysicsLinearVelocityAtPoint(Points[J]);
        const double Speed=FVector::DotProduct(RelV[J],Up);
        const double Health=1.0;
        T.PeakHubSpeed=FMath::Max(T.PeakHubSpeed,C.Hub->GetPhysicsLinearVelocity().Size());
        T.PeakRelativeSpeed=FMath::Max(T.PeakRelativeSpeed,FMath::Abs(Speed));
        T.PeakSpringN=FMath::Max(T.PeakSpringN,FMath::Abs(8000.0*(Travel+C.Rest))/100.0);
        T.PeakDamperN=FMath::Max(T.PeakDamperN,FMath::Abs(800.0*Speed)/100.0);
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
            const double Ramp=(I==3 || I>=4)?FMath::Clamp((Elapsed-1.5)/2.0,0.0,1.0):1.0;
            const double Limit=(I==2 || I>=3)?250000.0:1500000.0;
            const double Gain=(I==2 || I>=3)?50000.0:250000.0;
            const double Torque=FMath::Clamp((100.0*Ramp/C.Radius-Spin)*Gain,-Limit,Limit);
            T.PeakDriveNm=FMath::Max(T.PeakDriveNm,FMath::Abs(Torque)/10000.0);
            C.Wheel->AddTorqueInRadians(Axis*Torque,NAME_None,false);
            C.Hub->AddTorqueInRadians(-Axis*Torque,NAME_None,false);
        }
        DrawDebugSphere(GetWorld(),C.Wheel->GetComponentLocation(),C.Radius,16,FColor::Cyan,false,0,0,2);
    }
    if(Elapsed>=7) { T.FinalWindowTilt=FMath::Max(T.FinalWindowTilt,Tilt); ++T.Samples; }
    DrawDebugBox(GetWorld(),P,T.Body->GetUnscaledBoxExtent(),T.Body->GetComponentQuat(),FColor::Green,false,0,0,2);
}
void AMachinePhysicsSuspensionDiagnosticFixture::Report()
{
    int32 SetupCount=0,Passed=0;
    for(int32 I=0;I<Trials.Num();++I)
    {
        FTrial& T=Trials[I];
        const FVector P=T.Body->GetComponentLocation();
        const double Distance=P.X-T.Start.X;
        const double Tilt=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(T.Body->GetUpVector().Z,-1.0,1.0)));
        bool Pass=T.bSetup&&!T.bStopped&&T.Samples>0&&T.PeakTravel<=62&&T.PeakAnchor<5&&T.PeakSliderSide<5&&T.PeakTilt<35&&T.PeakBudgetOver<0.01;
        if(IsDriving(I)) Pass &= Distance>200 && FMath::Abs(P.Y-T.Start.Y)<150 && T.FinalWindowTilt<15;
        else Pass &= T.FinalWindowTilt<5;
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A31 %s RESULT: %s setup=%d stopped=%d stopT=%.3f distance=%.3f peakSpeed=%.3f peakHubSpeed=%.3f peakRelSpeed=%.3f peakSpringN=%.3f peakDamperN=%.3f peakDriveNm=%.3f peakTilt=%.3f peakTravel=%.3f anchor=%.3f sliderSide=%.3f peakDt=%.5f activeN=%.3f asmNm=%.3f energyJ=%.3f budgetOverW=%.6f"),Names[I],Pass?TEXT("PASS"):TEXT("FAIL"),T.bSetup,T.bStopped,T.StopTime,Distance,T.PeakSpeed,T.PeakHubSpeed,T.PeakRelativeSpeed,T.PeakSpringN,T.PeakDamperN,T.PeakDriveNm,T.PeakTilt,T.PeakTravel,T.PeakAnchor,T.PeakSliderSide,T.PeakDt,T.PeakActive,T.PeakASM,T.Energy,T.PeakBudgetOver);
        SetupCount+=T.bSetup?1:0; Passed+=Pass?1:0;
    }
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A31 SUMMARY: setup=%d/%d passed=%d/%d t=%.3f"),SetupCount,Count,Passed,Count,Elapsed);
}
void AMachinePhysicsSuspensionDiagnosticFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds); Elapsed+=DeltaSeconds;
    if(Elapsed>=10) { Report(); SetActorTickEnabled(false); return; }
    for(int32 I=0;I<Trials.Num();++I) Update(Trials[I],I,DeltaSeconds);
    if(Elapsed>=NextSample)
    {
        for(int32 I=0;I<Trials.Num();++I)
        {
            FTrial& T=Trials[I];
            UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A31 %s SAMPLE t=%.3f delta=%s tilt=%.3f energyJ=%.3f peakSpeed=%.3f peakRelSpeed=%.3f peakDriveNm=%.3f"),Names[I],Elapsed,*(T.Body->GetComponentLocation()-T.Start).ToString(),FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(T.Body->GetUpVector().Z,-1.0,1.0))),T.Energy,T.PeakSpeed,T.PeakRelativeSpeed,T.PeakDriveNm);
        }
        NextSample+=0.25;
    }
}

#include "Physics/Experimental/Stabilization/MachinePhysicsStabilizationBatchFixture.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "DrawDebugHelpers.h"

namespace
{
    const TCHAR* Names[] = {TEXT("STAB-001"),TEXT("STAB-002"),TEXT("STAB-003"),TEXT("STAB-004"),TEXT("STAB-005"),TEXT("STAB-006"),TEXT("STAB-007"),TEXT("STAB-008"),TEXT("STAB-009"),TEXT("STAB-010")};
    constexpr int32 Count = UE_ARRAY_COUNT(Names);
    constexpr double EndTime = 8.0;
    constexpr double Kp = 20000000.0; // UE torque per radian
    constexpr double Kd = 3000000.0;  // UE torque per rad/s
    constexpr double MaxTorqueNm = 600.0;
    constexpr double SupplyW = 1200.0;
    constexpr double IdleW = 20.0;
    constexpr double HoldWPerNm = 0.4; // abstract electrical holding cost
    constexpr double Efficiency = 0.8;
    constexpr double UEToNm = 0.0001;
    double Tilt(const FVector& A, const FVector& B)
    {
        return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(A,B),-1.0,1.0)));
    }
    FVector ErrorVector(const FVector& Up, const FVector& Target)
    {
        const FVector Cross=FVector::CrossProduct(Up,Target);
        const double Dot=FMath::Clamp(FVector::DotProduct(Up,Target),-1.0,1.0);
        const double Angle=FMath::Atan2(Cross.Size(),Dot);
        if (Cross.SizeSquared()>1.e-12) return Cross.GetSafeNormal()*Angle;
        if (Dot<0.0)
        {
            const FVector Ref=FMath::Abs(Up.X)<0.9?FVector::ForwardVector:FVector::RightVector;
            return FVector::CrossProduct(Up,Ref).GetSafeNormal()*Angle;
        }
        return FVector::ZeroVector;
    }
}
AMachinePhysicsStabilizationBatchFixture::AMachinePhysicsStabilizationBatchFixture()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
UBoxComponent* AMachinePhysicsStabilizationBatchFixture::Box(const FVector& P,const FVector& Extent,const FQuat& Q,bool bDynamic,bool bGravity,float Mass)
{
    UBoxComponent* C=NewObject<UBoxComponent>(this);
    AddInstanceComponent(C); OwnedComponents.Add(C);
    C->SetMobility(EComponentMobility::Movable);
    C->InitBoxExtent(Extent); C->SetWorldLocationAndRotation(P,Q);
    C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    C->SetCollisionObjectType(ECC_PhysicsBody); C->SetCollisionResponseToAllChannels(ECR_Ignore);
    C->SetEnableGravity(bGravity); C->SetLinearDamping(0); C->SetAngularDamping(0);
    if(bDynamic) C->SetPhysMaterialOverride(AwakeMaterial);
    C->RegisterComponent(); C->SetSimulatePhysics(bDynamic);
    if(bDynamic) C->SetMassOverrideInKg(NAME_None,Mass,true);
    return C;
}
UPhysicsConstraintComponent* AMachinePhysicsStabilizationBatchFixture::Joint(UBoxComponent* A,UBoxComponent* B,const FVector& P,const FQuat& Q,bool bRing)
{
    auto* J=NewObject<UPhysicsConstraintComponent>(this);
    AddInstanceComponent(J); OwnedComponents.Add(J);
    J->SetWorldLocationAndRotation(P,Q);
    J->SetLinearXLimit(LCM_Locked,0); J->SetLinearYLimit(LCM_Locked,0); J->SetLinearZLimit(LCM_Locked,0);
    J->SetAngularSwing1Limit(bRing?ACM_Locked:ACM_Free,0);
    J->SetAngularSwing2Limit(bRing?ACM_Locked:ACM_Free,0);
    J->SetAngularTwistLimit(ACM_Free,0);
    J->SetDisableCollision(true); J->RegisterComponent(); J->SetConstrainedComponents(A,NAME_None,B,NAME_None);
    return J;
}
void AMachinePhysicsStabilizationBatchFixture::Setup(int32 I)
{
    FTrial& T=Trials.AddDefaulted_GetRef();
    T.Pivot=GetActorLocation()+FVector((I%5)*800.0,(I/5)*1000.0,500);
    const bool bAsymmetric=I==1||I==4||I==8;
    const bool bGravity=I!=6&&I!=7&&I!=9;
    const double StartTilt=I==2?0.0:20.0;
    const FQuat Q(FVector::RightVector,FMath::DegreesToRadians(StartTilt));
    const FVector Offset(bAsymmetric?35.0:0.0,0,50);
    UBoxComponent* Base=Box(T.Pivot-FVector(0,0,20),FVector(35,35,10),FQuat::Identity,false,false,0);
    T.Body=Box(T.Pivot+Q.RotateVector(Offset),FVector(25,25,50),Q,true,bGravity,40);
    T.LocalAnchor=T.Body->GetComponentTransform().InverseTransformPosition(T.Pivot);
    T.Support=Joint(Base,T.Body,T.Pivot,FQuat::Identity,false);
    T.bValid=T.Body->IsSimulatingPhysics()&&!Base->IsSimulatingPhysics()&&FMath::Abs(T.Body->GetMass()-40.0)<0.1;
    if(I==6) T.Body->SetPhysicsAngularVelocityInDegrees(FVector(0,0,30));
    if(I==7)
    {
        const FVector P=T.Pivot+Q.RotateVector(FVector(0,0,115));
        T.Rotor=Box(P,FVector(65,25,15),Q,true,false,30);
        T.RingBodyAnchor=T.Body->GetComponentTransform().InverseTransformPosition(P);
        T.RingRotorAnchor=T.Rotor->GetComponentTransform().InverseTransformPosition(P);
        T.Ring=Joint(T.Body,T.Rotor,P,Q*FQuat::FindBetweenNormals(FVector::ForwardVector,FVector::UpVector),true);
        T.bValid &= T.Rotor->IsSimulatingPhysics()&&FMath::Abs(T.Rotor->GetMass()-30.0)<0.1;
    }
    T.InitialError=Tilt(T.Body->GetUpVector(),T.TargetUp);
    T.PreviousYaw=T.Body->GetComponentRotation().Yaw;
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD4 %s START valid=%d mass=%.3f offset=%s gravity=%d initialError=%.3f modules=%d supplyW=%.3f"),Names[I],T.bValid,T.Body->GetMass(),*Offset.ToString(),bGravity,T.InitialError,I==5?2:1,I==3?30.0:SupplyW);
}
void AMachinePhysicsStabilizationBatchFixture::BeginPlay()
{
    Super::BeginPlay();
    AwakeMaterial=NewObject<UPhysicalMaterial>(this);
    AwakeMaterial->SleepLinearVelocityThreshold=0;
    AwakeMaterial->SleepAngularVelocityThreshold=0;
    AwakeMaterial->SleepCounterThreshold=100000;
    for(int32 I=0;I<Count;++I) Setup(I);
}
void AMachinePhysicsStabilizationBatchFixture::Measure(FTrial& T)
{
    const FVector Up=T.Body->GetUpVector();
    T.Error=Tilt(Up,T.TargetUp);
    T.PeakAnchor=FMath::Max(T.PeakAnchor,FVector::Dist(T.Pivot,T.Body->GetComponentTransform().TransformPosition(T.LocalAnchor)));
    const double Yaw=T.Body->GetComponentRotation().Yaw;
    T.YawTravel+=FMath::FindDeltaAngleDegrees(T.PreviousYaw,Yaw); T.PreviousYaw=Yaw;
    if(T.Rotor)
    {
        const FVector Rel=T.Body->GetComponentQuat().UnrotateVector(T.Rotor->GetForwardVector());
        T.RelativeRingAngle=FMath::RadiansToDegrees(FMath::Atan2(Rel.Y,Rel.X));
        T.PeakRingAnchor=FMath::Max(T.PeakRingAnchor,FVector::Dist(T.Body->GetComponentTransform().TransformPosition(T.RingBodyAnchor),T.Rotor->GetComponentTransform().TransformPosition(T.RingRotorAnchor)));
    }
    if(T.bEvent) T.PeakAfterEventError=FMath::Max(T.PeakAfterEventError,T.Error);
    T.bFinite &= !Up.ContainsNaN()&&!T.Body->GetPhysicsAngularVelocityInRadians().ContainsNaN()&&FMath::IsFinite(T.Error)&&FMath::IsFinite(T.PeakAnchor)&&FMath::IsFinite(T.YawTravel)&&FMath::IsFinite(T.RelativeRingAngle)&&FMath::IsFinite(T.PeakRingAnchor);
}
void AMachinePhysicsStabilizationBatchFixture::ApplyControl(int32 I,FTrial& T,double Dt)
{
    // The event is applied only once; previous measured error and energy remain intact.
    const double EventTime=(I==2||I==9)?3.0:4.0;
    if((I==2||I==4||I==8||I==9)&&!T.bEvent&&Elapsed>=EventTime)
    {
        T.bEvent=true; T.BeforeEventError=T.Error; T.EventEnergyJ=T.EnergyJ;
        if(I==2) T.Body->AddAngularImpulseInRadians(FVector(0,500000,0),NAME_None,false);
        if(I==9) T.TargetUp=FQuat(FVector::RightVector,FMath::DegreesToRadians(20.0)).RotateVector(FVector::UpVector);
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD4 %s EVENT t=%.3f beforeError=%.3f energyJ=%.3f"),Names[I],Elapsed,T.BeforeEventError,T.EventEnergyJ);
    }
    const double Health=(I==8&&T.bEvent)?0.1:1.0;
    const double Supply=(I==4&&T.bEvent)?0.0:(I==3?30.0:SupplyW);
    const FVector Omega=T.Body->GetPhysicsAngularVelocityInRadians();
    // Keep rotation around target-up free: no yaw command or yaw damping.
    const FVector TiltOmega=Omega-T.TargetUp*FVector::DotProduct(Omega,T.TargetUp);
    FVector Request=Kp*ErrorVector(T.Body->GetUpVector(),T.TargetUp)-Kd*TiltOmega;
    Request-=T.TargetUp*FVector::DotProduct(Request,T.TargetUp);
    const double RequestNm=Request.Size()*UEToNm;
    const int32 Modules=I==5?2:1;
    const double PerCap=MaxTorqueNm*Health/Modules;
    const double PerSupply=Supply/Modules;
    const double PerIdle=IdleW; // each physical module has its own idle cost
    FVector Total=FVector::ZeroVector;
    double TotalPower=0;
    for(int32 M=0;M<Modules;++M)
    {
        FVector Torque=(Request/Modules).GetClampedToMaxSize(PerCap/UEToNm);
        const double MechanicalW=FMath::Abs(FVector::DotProduct(Torque,Omega))*UEToNm;
        const double VariableW=HoldWPerNm*Torque.Size()*UEToNm+MechanicalW/Efficiency;
        double Power=0;
        if(PerSupply>=PerIdle)
        {
            const double Scale=VariableW>1.e-9?FMath::Clamp((PerSupply-PerIdle)/VariableW,0.0,1.0):1.0;
            Torque*=Scale; Power=PerIdle+VariableW*Scale;
        }
        else Torque=FVector::ZeroVector;
        Total+=Torque; TotalPower+=Power;
        if(M==0) T.Module1EnergyJ+=Power*Dt; else T.Module2EnergyJ+=Power*Dt;
    }
    const double AppliedNm=Total.Size()*UEToNm;
    T.LastTorqueNm=AppliedNm; T.LastPowerW=TotalPower; T.LastRequestedNm=RequestNm; T.LastSupplyW=Supply; T.LastHealth=Health;
    T.MaxBudgetOverW=FMath::Max(T.MaxBudgetOverW,TotalPower-Supply);
    T.MaxTorqueOverNm=FMath::Max(T.MaxTorqueOverNm,AppliedNm-MaxTorqueNm*Health);
    T.PeakTorqueNm=FMath::Max(T.PeakTorqueNm,AppliedNm); T.PeakPowerW=FMath::Max(T.PeakPowerW,TotalPower);
    T.PeakYawTorqueNm=FMath::Max(T.PeakYawTorqueNm,FMath::Abs(FVector::DotProduct(Total,T.TargetUp))*UEToNm);
    T.EnergyJ+=TotalPower*Dt; ++T.Samples;
    if(AppliedNm+0.01<RequestNm) ++T.SaturatedSamples;
    if(T.bEvent) { ++T.AfterSamples; T.PeakAfterTorqueNm=FMath::Max(T.PeakAfterTorqueNm,AppliedNm); T.PeakAfterPowerW=FMath::Max(T.PeakAfterPowerW,TotalPower); }
    T.bFinite &= !Total.ContainsNaN()&&FMath::IsFinite(TotalPower)&&FMath::IsFinite(T.EnergyJ)&&FMath::IsFinite(RequestNm);
    if(T.bFinite&&!Total.IsNearlyZero()) T.Body->AddTorqueInRadians(Total,NAME_None,false);
    if(T.Rotor&&T.bFinite)
    {
        // Internal ring actuator: equal/opposite physical torque on the two bodies.
        const FVector Axis=T.Body->GetUpVector();
        const double RelSpeed=FVector::DotProduct(T.Rotor->GetPhysicsAngularVelocityInDegrees()-T.Body->GetPhysicsAngularVelocityInDegrees(),Axis);
        const double E=FMath::FindDeltaAngleDegrees(T.RelativeRingAngle,60.0);
        const double Drive=FMath::Clamp(18000.0*E-10000.0*RelSpeed,-1080000.0,1080000.0);
        T.PeakRingTorqueNm=FMath::Max(T.PeakRingTorqueNm,FMath::Abs(Drive)*UEToNm);
        T.Rotor->AddTorqueInRadians(Axis*Drive,NAME_None,false);
        T.Body->AddTorqueInRadians(-Axis*Drive,NAME_None,false);
    }
}
void AMachinePhysicsStabilizationBatchFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    for(FTrial& T:Trials) Measure(T);
    if(Elapsed>=EndTime) { Report(); SetActorTickEnabled(false); return; }
    const double Dt=FMath::Min(static_cast<double>(DeltaSeconds),EndTime-Elapsed);
    if(Dt<=0.0) return;
    for(int32 I=0;I<Trials.Num();++I)
    {
        FTrial& T=Trials[I]; ApplyControl(I,T,Dt);
        DrawDebugBox(GetWorld(),T.Body->GetComponentLocation(),FVector(25,25,50),T.Body->GetComponentQuat(),FColor::Cyan,false,0.0f,0,1.0f);
        DrawDebugLine(GetWorld(),T.Pivot,T.Pivot+T.TargetUp*150,FColor::Green,false,0.0f,0,2.0f);
        if(T.Rotor) DrawDebugBox(GetWorld(),T.Rotor->GetComponentLocation(),FVector(65,25,15),T.Rotor->GetComponentQuat(),FColor::Yellow,false,0.0f,0,1.0f);
        if(Elapsed>=NextSample)
        {
            UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD4 %s SAMPLE t=%.3f error=%.3f requestNm=%.3f appliedNm=%.3f powerW=%.3f supplyW=%.3f energyJ=%.3f health=%.2f yawTravel=%.3f ringAngle=%.3f"),Names[I],Elapsed,T.Error,T.LastRequestedNm,T.LastTorqueNm,T.LastPowerW,T.LastSupplyW,T.EnergyJ,T.LastHealth,T.YawTravel,T.RelativeRingAngle);
        }
    }
    if(Elapsed>=NextSample) ++NextSample;
    Elapsed+=DeltaSeconds;
}
void AMachinePhysicsStabilizationBatchFixture::Report()
{
    int32 SetupCount=0,Passed=0;
    for(int32 I=0;I<Trials.Num();++I)
    {
        const FTrial& T=Trials[I];
        const bool bSetup=T.bValid&&T.bFinite&&T.Samples>0;
        bool bPass=bSetup&&T.PeakAnchor<=3.0&&T.MaxBudgetOverW<=0.01&&T.MaxTorqueOverNm<=0.01&&T.EnergyJ>0.0&&T.PeakYawTorqueNm<=0.01;
        switch(I)
        {
        case 0: bPass &= T.InitialError>=15.0&&T.Error<=3.0; break;
        case 1: bPass &= T.InitialError>=15.0&&T.Error<=6.0&&T.LastPowerW>IdleW; break;
        case 2: bPass &= T.bEvent&&T.BeforeEventError<=3.0&&T.PeakAfterEventError>=2.0&&T.Error<=3.0; break;
        case 3: bPass &= T.PeakPowerW<=30.01&&T.SaturatedSamples>0&&T.PeakTorqueNm>0.0&&T.Error>Trials[0].Error+5.0; break;
        case 4: bPass &= T.bEvent&&T.AfterSamples>0&&T.BeforeEventError<=6.0&&T.PeakAfterTorqueNm<=0.01&&T.PeakAfterPowerW<=0.01&&FMath::Abs(T.EnergyJ-T.EventEnergyJ)<=0.01&&T.PeakAfterEventError>=20.0; break;
        case 5: bPass &= T.Error<=3.0&&T.Module1EnergyJ>0&&T.Module2EnergyJ>0&&FMath::Abs(T.Module1EnergyJ-T.Module2EnergyJ)<=0.01; break;
        case 6: bPass &= T.Error<=3.0&&FMath::Abs(T.YawTravel)>=60.0; break;
        case 7: bPass &= T.Error<=3.0&&T.PeakRingAnchor<=3.0&&FMath::Abs(FMath::FindDeltaAngleDegrees(T.RelativeRingAngle,60.0))<=5.0&&T.PeakRingTorqueNm>1.0; break;
        case 8: bPass &= T.bEvent&&T.AfterSamples>0&&T.BeforeEventError<=6.0&&T.PeakAfterTorqueNm<=60.01&&T.PeakAfterTorqueNm>=1.0&&T.PeakAfterEventError>=10.0; break;
        case 9: bPass &= T.bEvent&&T.BeforeEventError<=3.0&&T.Error<=3.0&&Tilt(T.Body->GetUpVector(),FVector::UpVector)>=17.0; break;
        default: bPass=false; break;
        }
        SetupCount+=bSetup?1:0; Passed+=bPass?1:0;
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD4 %s RESULT: %s setup=%d initial=%.3f error=%.3f beforeEvent=%.3f peakAfterEvent=%.3f peakTorqueNm=%.3f peakPowerW=%.3f energyJ=%.3f eventEnergyJ=%.3f afterTorqueNm=%.3f afterPowerW=%.3f module1J=%.3f module2J=%.3f saturated=%d samples=%d anchor=%.3f yawTravel=%.3f yawTorqueNm=%.6f ringAngle=%.3f ringAnchor=%.3f ringTorqueNm=%.3f budgetOverW=%.6f torqueOverNm=%.6f"),Names[I],bPass?TEXT("PASS"):TEXT("FAIL"),bSetup,T.InitialError,T.Error,T.BeforeEventError,T.PeakAfterEventError,T.PeakTorqueNm,T.PeakPowerW,T.EnergyJ,T.EventEnergyJ,T.PeakAfterTorqueNm,T.PeakAfterPowerW,T.Module1EnergyJ,T.Module2EnergyJ,T.SaturatedSamples,T.Samples,T.PeakAnchor,T.YawTravel,T.PeakYawTorqueNm,T.RelativeRingAngle,T.PeakRingAnchor,T.PeakRingTorqueNm,T.MaxBudgetOverW,T.MaxTorqueOverNm);
    }
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD4 SUMMARY: setup=%d/%d passed=%d/%d t=%.3f"),SetupCount,Count,Passed,Count,Elapsed);
}

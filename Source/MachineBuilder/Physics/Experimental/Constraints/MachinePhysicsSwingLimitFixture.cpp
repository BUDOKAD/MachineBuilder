#include "Physics/Experimental/Constraints/MachinePhysicsSwingLimitFixture.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

namespace
{
    const TCHAR* Names[] = {TEXT("MIXED"), TEXT("SWING-Y"), TEXT("SWING-Z"), TEXT("TWIST-X"), TEXT("SWING-YZ"), TEXT("MIXED-TWIST-LOCKED")};
    const FVector InitialRates[] = {FVector(50,30,0), FVector(0,50,0), FVector(0,0,50), FVector(50,0,0), FVector(0,35.355339,35.355339), FVector(50,30,0)};
    constexpr int32 TrialCount = UE_ARRAY_COUNT(Names);
    static_assert(TrialCount == UE_ARRAY_COUNT(InitialRates));
    constexpr double Limit = 30.0;
    constexpr double Tolerance = 3.0;
}
AMachinePhysicsSwingLimitFixture::AMachinePhysicsSwingLimitFixture()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
UBoxComponent* AMachinePhysicsSwingLimitFixture::Box(const FVector& P, bool bDynamic)
{
    UBoxComponent* C = NewObject<UBoxComponent>(this);
    AddInstanceComponent(C); OwnedComponents.Add(C);
    C->SetMobility(EComponentMobility::Movable);
    C->InitBoxExtent(FVector(25)); C->SetWorldLocation(P);
    C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    C->SetCollisionObjectType(ECC_PhysicsBody);
    C->SetCollisionResponseToAllChannels(ECR_Ignore);
    C->SetEnableGravity(false); C->SetLinearDamping(0); C->SetAngularDamping(0);
    if (bDynamic) C->SetPhysMaterialOverride(AwakeMaterial);
    C->RegisterComponent(); C->SetSimulatePhysics(bDynamic);
    if (bDynamic) C->SetMassOverrideInKg(NAME_None,10,true);
    return C;
}
void AMachinePhysicsSwingLimitFixture::BeginPlay()
{
    Super::BeginPlay();
    AwakeMaterial = NewObject<UPhysicalMaterial>(this);
    AwakeMaterial->SleepLinearVelocityThreshold=0;
    AwakeMaterial->SleepAngularVelocityThreshold=0;
    AwakeMaterial->SleepCounterThreshold=100000;
    for (int32 I=0; I<TrialCount; ++I)
    {
        FTrial& T=Trials.AddDefaulted_GetRef();
        T.Origin=GetActorLocation()+FVector(0,I*1500.0,500);
        UBoxComponent* Base=Box(T.Origin-FVector(0,0,100),false);
        T.Body=Box(T.Origin,true);
        T.Joint=NewObject<UPhysicsConstraintComponent>(this);
        auto* J=T.Joint;
        AddInstanceComponent(J); OwnedComponents.Add(J);
        J->SetWorldLocation(T.Origin);
        J->SetLinearYLimit(LCM_Locked,0); J->SetLinearZLimit(LCM_Locked,0); J->SetLinearXLimit(LCM_Locked,50);
        J->SetAngularSwing1Limit(ACM_Limited,Limit);
        J->SetAngularSwing2Limit(ACM_Limited,Limit);
        J->SetAngularTwistLimit(I==5?ACM_Locked:ACM_Limited,Limit);
        J->ConstraintInstance.ProfileInstance.LinearLimit.bSoftConstraint=false;
        J->ConstraintInstance.ProfileInstance.ConeLimit.bSoftConstraint=false;
        J->ConstraintInstance.ProfileInstance.TwistLimit.bSoftConstraint=false;
        J->SetDisableCollision(true); J->RegisterComponent(); J->SetConstrainedComponents(Base,NAME_None,T.Body,NAME_None);
        const auto& P=J->ConstraintInstance.ProfileInstance;
        T.bValid=T.Body->IsSimulatingPhysics() && !Base->IsSimulatingPhysics() && FMath::Abs(T.Body->GetMass()-10)<0.1
            && P.ConeLimit.Swing1Motion==ACM_Limited && P.ConeLimit.Swing2Motion==ACM_Limited
            && FMath::Abs(P.ConeLimit.Swing1LimitDegrees-Limit)<0.01 && FMath::Abs(P.ConeLimit.Swing2LimitDegrees-Limit)<0.01
            && P.TwistLimit.TwistMotion==(I==5?ACM_Locked:ACM_Limited)
            && (I==5 || FMath::Abs(P.TwistLimit.TwistLimitDegrees-Limit)<0.01)
            && !P.ConeLimit.bSoftConstraint && !P.TwistLimit.bSoftConstraint;
        T.Body->SetPhysicsAngularVelocityInDegrees(InitialRates[I]);
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD32 %s START setup=%d swing1=%.3f swing2=%.3f twist=%.3f twistLocked=%d softSwing=%d rate=%s"),Names[I],T.bValid,P.ConeLimit.Swing1LimitDegrees,P.ConeLimit.Swing2LimitDegrees,P.TwistLimit.TwistLimitDegrees,I==5,P.ConeLimit.bSoftConstraint,*InitialRates[I].ToString());
    }
}
void AMachinePhysicsSwingLimitFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const bool bFinish=Elapsed>=4.0;
    int32 Setup=0, Passed=0;
    for (int32 I=0; I<Trials.Num(); ++I)
    {
        FTrial& T=Trials[I];
        const FQuat Q=T.Body->GetComponentQuat().GetNormalized();
        // Base and both constraint frames start aligned with world axes.
        const double Swing=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Q.RotateVector(FVector::ForwardVector).X,-1.0,1.0)));
        const double Twist=FMath::RadiansToDegrees(2.0*FMath::Atan2(FMath::Abs(Q.X),FMath::Abs(Q.W)));
        const double N1=T.Joint->GetCurrentSwing1(), N2=T.Joint->GetCurrentSwing2(), NT=T.Joint->GetCurrentTwist();
        const double Offset=FVector::Dist(T.Body->GetComponentLocation(),T.Origin);
        T.bFinite &= !Q.ContainsNaN() && FMath::IsFinite(Swing) && FMath::IsFinite(Twist) && FMath::IsFinite(Offset);
        if(Swing>T.PeakSwing) { T.PeakSwing=Swing; T.PeakSwingTime=Elapsed; }
        T.PeakTwist=FMath::Max(T.PeakTwist,Twist); T.PeakOffset=FMath::Max(T.PeakOffset,Offset);
        T.PeakNative1=FMath::Max(T.PeakNative1,FMath::Abs(N1)); T.PeakNative2=FMath::Max(T.PeakNative2,FMath::Abs(N2)); T.PeakNativeTwist=FMath::Max(T.PeakNativeTwist,FMath::Abs(NT));
        if(bFinish)
        {
            const bool bMoved=I==3?T.PeakTwist>=20:T.PeakSwing>=20;
            const bool bPass=T.bValid && T.bFinite && bMoved && T.PeakOffset<=3 && T.PeakSwing<=Limit+Tolerance && T.PeakTwist<=(I==5?Tolerance:Limit+Tolerance);
            Setup+=T.bValid?1:0; Passed+=bPass?1:0;
            UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD32 %s RESULT: %s setup=%d swing=%.3f twist=%.3f peakSwing=%.3f peakTwist=%.3f peakSwingT=%.3f nativeRaw1=%.3f nativeRaw2=%.3f nativeRawTwist=%.3f peakNativeRaw1=%.3f peakNativeRaw2=%.3f peakNativeRawTwist=%.3f offset=%.3f"),Names[I],bPass?TEXT("PASS"):TEXT("FAIL"),T.bValid,Swing,Twist,T.PeakSwing,T.PeakTwist,T.PeakSwingTime,N1,N2,NT,T.PeakNative1,T.PeakNative2,T.PeakNativeTwist,T.PeakOffset);
        }
    }
    if(bFinish)
    {
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD32 SUMMARY: setup=%d/%d strictCone=%d/%d t=%.3f"),Setup,TrialCount,Passed,TrialCount,Elapsed);
        SetActorTickEnabled(false);
    }
    Elapsed+=DeltaSeconds;
}

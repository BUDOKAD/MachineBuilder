#include "Physics/Experimental/Destruction/MachinePhysicsSplitBatchFixture.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

namespace
{
    const TCHAR* SplitNames[] = {TEXT("SPLIT-001"),TEXT("SPLIT-002"),TEXT("SPLIT-003"),TEXT("SPLIT-004"),TEXT("SPLIT-005"),TEXT("SPLIT-006")};
    constexpr int32 SplitCount = UE_ARRAY_COUNT(SplitNames);
    constexpr int32 PartCount = 4;
    constexpr double SplitTime = 1.0;
    constexpr double FinishTime = 2.0;
}
AMachinePhysicsSplitBatchFixture::AMachinePhysicsSplitBatchFixture()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
UBoxComponent* AMachinePhysicsSplitBatchFixture::MakeBox(const FTransform& Pose,float Mass)
{
    UBoxComponent* C = NewObject<UBoxComponent>(this);
    AddInstanceComponent(C); OwnedComponents.Add(C);
    C->SetMobility(EComponentMobility::Movable);
    C->InitBoxExtent(FVector(25)); C->SetWorldTransform(Pose);
    C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    C->SetCollisionObjectType(ECC_PhysicsBody);
    C->SetCollisionResponseToAllChannels(ECR_Ignore);
    C->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    C->SetEnableGravity(false); C->SetLinearDamping(0); C->SetAngularDamping(0);
    C->SetPhysMaterialOverride(AwakeMaterial);
    C->RegisterComponent(); C->SetSimulatePhysics(true);
    C->SetMassOverrideInKg(NAME_None,Mass,true);
    return C;
}
bool AMachinePhysicsSplitBatchFixture::Weld(FTrial& T,const TArray<int32>& Roots)
{
    T.Roots = Roots;
    for(int32 I=0;I<PartCount;++I)
    {
        if(I==Roots[I]) continue;
        UBoxComponent* Child=T.Parts[I].Box;
        UBoxComponent* Parent=T.Parts[Roots[I]].Box;
        if(!Child->AttachToComponent(Parent,FAttachmentTransformRules(EAttachmentRule::KeepWorld,true))) return false;
    }
    return CheckGroups(T);
}
bool AMachinePhysicsSplitBatchFixture::CheckGroups(const FTrial& T) const
{
    if(T.Parts.Num()!=PartCount||T.Roots.Num()!=PartCount) return false;
    for(int32 I=0;I<PartCount;++I)
    {
        const UBoxComponent* C=T.Parts[I].Box;
        const UBoxComponent* Root=T.Parts[T.Roots[I]].Box;
        if(!IsValid(C)||!IsValid(Root)||!Root->IsSimulatingPhysics()) return false;
        const auto* BI=C->GetBodyInstance(NAME_None,true);
        if(!BI||BI!=Root->GetBodyInstance(NAME_None,true)) return false;
        if(I!=T.Roots[I]&&!C->IsWelded()) return false;
        if(I==T.Roots[I]&&C->IsWelded()) return false;
        for(int32 J=0;J<I;++J)
            if((BI==T.Parts[J].Box->GetBodyInstance(NAME_None,true))!=(T.Roots[I]==T.Roots[J])) return false;
    }
    return true;
}
int32 AMachinePhysicsSplitBatchFixture::TraceParts(const FTrial& T) const
{
    int32 Hits=0;
    for(const FPart& P:T.Parts)
    {
        if(!IsValid(P.Box)) continue;
        const FVector Center=P.Box->GetComponentLocation();
        const FVector Up=P.Box->GetUpVector();
        FHitResult Hit; FCollisionQueryParams Params; Params.bTraceComplex=false;
        if(GetWorld()->LineTraceSingleByChannel(Hit,Center+Up*75,Center-Up*5,ECC_Visibility,Params)
            &&Hit.GetComponent()==P.Box&&P.ID.IsValid()
            &&P.Box->GetComponentTransform().InverseTransformPosition(Hit.ImpactPoint).Equals(P.LocalHit,1.0)) ++Hits;
    }
    return Hits;
}
void AMachinePhysicsSplitBatchFixture::Setup(int32 I)
{
    FTrial& T=Trials.AddDefaulted_GetRef();
    for(int32 J=0;J<PartCount;++J)
    {
        FPart& P=T.Parts.AddDefaulted_GetRef();
        P.ID=FGuid(7,5,I+1,J+1); P.HitID=FGuid(7,51,I+1,J+1);
        P.Mass=5.0f*(J+1); P.Health=100-J*17;
        P.Box=MakeBox(FTransform(FQuat::Identity,GetActorLocation()+FVector(J*100,I*1800,500)),P.Mass);
    }
    T.bSetup=Weld(T,{0,0,0,0});
    if(T.bSetup)
    {
        UBoxComponent* Root=T.Parts[0].Box;
        T.bSetup=FMath::Abs(Root->GetMass()-50.0)<=0.1;
        Root->SetPhysicsLinearVelocity(I==0?FVector::ZeroVector:FVector(80,30,0));
        Root->SetPhysicsAngularVelocityInRadians(I>=2?FVector(0,0,0.6):FVector::ZeroVector);
        Root->WakeAllRigidBodies();
    }
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHE %s START setup=%d mass=%.3f"),SplitNames[I],T.bSetup,T.Parts[0].Box->GetMass());
}
void AMachinePhysicsSplitBatchFixture::BeginPlay()
{
    Super::BeginPlay();
    if(!GetActorScale3D().Equals(FVector::OneVector)||!GetActorQuat().Equals(FQuat::Identity))
    { UE_LOG(LogTemp,Error,TEXT("MBPhysicsLab BATCHE INVALID transform")); SetActorTickEnabled(false); return; }
    AwakeMaterial=NewObject<UPhysicalMaterial>(this);
    AwakeMaterial->SleepLinearVelocityThreshold=0;
    AwakeMaterial->SleepAngularVelocityThreshold=0;
    AwakeMaterial->SleepCounterThreshold=100000;
    for(int32 I=0;I<SplitCount;++I) Setup(I);
}
void AMachinePhysicsSplitBatchFixture::Split(int32 I)
{
    FTrial& T=Trials[I];
    if(!T.bSetup||!CheckGroups(T)) return;
    T.PreHits=TraceParts(T);
    UBoxComponent* OldRoot=T.Parts[0].Box;
    T.OldCOM=OldRoot->GetCenterOfMass();
    T.OldV=OldRoot->GetPhysicsLinearVelocity();
    T.OldW=OldRoot->GetPhysicsAngularVelocityInRadians();
    for(FPart& P:T.Parts) P.Before=P.Box->GetComponentTransform();
    if(I<4)
    {
        // Native leaf detach. Do not repair velocities in the first three trials.
        UBoxComponent* Child=T.Parts[3].Box;
        Child->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        if(!Child->IsSimulatingPhysics()) Child->SetSimulatePhysics(true);
        T.Roots={0,0,0,3};
    }
    else
    {
        // Recreate physical components from the logical records; do not destroy logical parts.
        for(int32 J=PartCount-1;J>0;--J)
            T.Parts[J].Box->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        for(FPart& P:T.Parts)
        {
            UBoxComponent* Old=P.Box; Old->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            OwnedComponents.Remove(Old); Old->DestroyComponent(); P.Box=nullptr;
        }
        for(FPart& P:T.Parts) P.Box=MakeBox(P.Before,P.Mass);
        const TArray<int32> NewRoots=I==4?TArray<int32>{0,0,2,2}:TArray<int32>{0,1,1,1};
        if(!Weld(T,NewRoots)) return;
    }
    T.bGroups=CheckGroups(T);
    if(!T.bGroups) return;
    if(I>=3)
    {
        // Rigid velocity field at each new center of mass: v + omega cross r.
        for(int32 J=0;J<PartCount;++J)
        {
            if(J!=T.Roots[J]) continue;
            UBoxComponent* Root=T.Parts[J].Box;
            const FVector Expected=T.OldV+FVector::CrossProduct(T.OldW,Root->GetCenterOfMass()-T.OldCOM);
            Root->SetPhysicsLinearVelocity(Expected);
            Root->SetPhysicsAngularVelocityInRadians(T.OldW);
            Root->WakeAllRigidBodies();
        }
    }
    T.bSplit=true;
    MeasureSplit(T);
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHE %s SPLIT oldCOM=%s oldV=%s oldW=%s massError=%.3f posError=%.3f velError=%.3f angularError=%.3f momentumErrorPct=%.3f"),SplitNames[I],*T.OldCOM.ToString(),*T.OldV.ToString(),*T.OldW.ToString(),T.MassError,T.PositionError,T.VelocityError,T.AngularError,T.MomentumError);
}
void AMachinePhysicsSplitBatchFixture::MeasureSplit(FTrial& T)
{
    FVector Momentum=FVector::ZeroVector;
    double TotalMass=0;
    for(int32 J=0;J<PartCount;++J)
    {
        const FPart& P=T.Parts[J]; UBoxComponent* C=P.Box;
        T.PositionError=FMath::Max(T.PositionError,FVector::Dist(P.Before.GetLocation(),C->GetComponentLocation()));
        T.AngleError=FMath::Max(T.AngleError,FMath::RadiansToDegrees(P.Before.GetRotation().AngularDistance(C->GetComponentQuat())));
        if(J!=T.Roots[J]) continue;
        double ExpectedMass=0;
        for(int32 K=0;K<PartCount;++K) if(T.Roots[K]==J) ExpectedMass+=T.Parts[K].Mass;
        const double Mass=C->GetMass(); TotalMass+=Mass;
        T.MassError=FMath::Max(T.MassError,FMath::Abs(Mass-ExpectedMass));
        const FVector V=C->GetPhysicsLinearVelocity();
        const FVector Expected=T.OldV+FVector::CrossProduct(T.OldW,C->GetCenterOfMass()-T.OldCOM);
        T.VelocityError=FMath::Max(T.VelocityError,FVector::Dist(V,Expected));
        T.AngularError=FMath::Max(T.AngularError,FMath::RadiansToDegrees(FVector::Dist(C->GetPhysicsAngularVelocityInRadians(),T.OldW)));
        Momentum+=V*Mass;
    }
    T.MassError=FMath::Max(T.MassError,FMath::Abs(TotalMass-50.0));
    const FVector ExpectedP=T.OldV*50.0;
    T.MomentumError=100.0*FVector::Dist(Momentum,ExpectedP)/FMath::Max(ExpectedP.Size(),50.0);
    T.bMeasured=FMath::IsFinite(T.MassError)&&FMath::IsFinite(T.PositionError)&&FMath::IsFinite(T.AngleError)&&FMath::IsFinite(T.VelocityError)&&FMath::IsFinite(T.AngularError)&&FMath::IsFinite(T.MomentumError);
}
void AMachinePhysicsSplitBatchFixture::Report()
{
    int32 SetupCount=0,Passed=0;
    for(int32 I=0;I<Trials.Num();++I)
    {
        FTrial& T=Trials[I];
        T.bState=T.Parts.Num()==PartCount;
        for(int32 J=0;J<T.Parts.Num();++J)
        {
            const FPart& P=T.Parts[J];
            T.bState &= P.ID==FGuid(7,5,I+1,J+1)&&P.HitID==FGuid(7,51,I+1,J+1)&&P.Health==100-J*17&&P.Mass==5.0f*(J+1)&&P.LocalHit==FVector(0,0,25);
        }
        T.bGroups=T.bGroups&&CheckGroups(T);
        const bool bPass=T.bSetup&&T.bSplit&&T.bMeasured&&T.bGroups&&T.bState&&T.PreHits==4&&T.PostHits==4&&T.MassError<=0.1&&T.PositionError<=0.5&&T.AngleError<=0.5&&T.VelocityError<=2.0&&T.AngularError<=2.0&&T.MomentumError<=5.0;
        SetupCount+=T.bSetup?1:0; Passed+=bPass?1:0;
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHE %s RESULT: %s setup=%d split=%d groups=%d state=%d preHits=%d postHits=%d massError=%.3f posError=%.3f angleError=%.3f velError=%.3f angularError=%.3f momentumErrorPct=%.3f"),SplitNames[I],bPass?TEXT("PASS"):TEXT("FAIL"),T.bSetup,T.bSplit,T.bGroups,T.bState,T.PreHits,T.PostHits,T.MassError,T.PositionError,T.AngleError,T.VelocityError,T.AngularError,T.MomentumError);
    }
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHE SUMMARY: setup=%d/%d passed=%d/%d t=%.3f"),SetupCount,SplitCount,Passed,SplitCount,Elapsed);
}
void AMachinePhysicsSplitBatchFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds); Elapsed+=DeltaSeconds;
    if(bStarted&&!bSampled)
    {
        for(FTrial& T:Trials) if(T.bSplit) T.PostHits=TraceParts(T);
        bSampled=true;
    }
    if(!bStarted&&Elapsed>=SplitTime)
    {
        bStarted=true;
        for(int32 I=0;I<Trials.Num();++I) Split(I);
    }
    for(const FTrial& T:Trials) for(const FPart& P:T.Parts)
        if(IsValid(P.Box)) DrawDebugBox(GetWorld(),P.Box->GetComponentLocation(),FVector(25),P.Box->GetComponentQuat(),FColor::Cyan,false,0,0,1);
    if(Elapsed>=FinishTime&&bSampled) { Report(); SetActorTickEnabled(false); }
}

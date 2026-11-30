#include "Physics/Experimental/Destruction/MachinePhysicsTopologySplitFixture.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "Physics/Experimental/Topology/MachineMechanicalTopologyAnalyzer.h"
#include "Persistence/MachineDesignRestoration.h"
#include "Design/MachineDesign.h"
#include "Catalogue/MachinePartRegistry.h"

namespace
{
    const TCHAR* SplitNames[] = {TEXT("SPLIT-007"),TEXT("SPLIT-008"),TEXT("SPLIT-009"),TEXT("SPLIT-010"),TEXT("SPLIT-011")};
    constexpr int32 SplitCount = UE_ARRAY_COUNT(SplitNames);
    constexpr int32 PartCount = 4;
    constexpr double SplitTime = 1.0;
    constexpr double FinishTime = 2.0;
}
AMachinePhysicsTopologySplitFixture::AMachinePhysicsTopologySplitFixture()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
UBoxComponent* AMachinePhysicsTopologySplitFixture::MakeBox(const FTransform& Pose,float Mass)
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
bool AMachinePhysicsTopologySplitFixture::Weld(FTrial& T,const TArray<int32>& Roots)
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
bool AMachinePhysicsTopologySplitFixture::CheckGroups(const FTrial& T) const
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
int32 AMachinePhysicsTopologySplitFixture::TraceParts(const FTrial& T) const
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
void AMachinePhysicsTopologySplitFixture::Setup(int32 I)
{
    FTrial& T=Trials.AddDefaulted_GetRef();
    for(int32 J=0;J<PartCount;++J)
    {
        FPart& P=T.Parts.AddDefaulted_GetRef();
        P.ID=FGuid(7,52,I+1,J+1); P.HitID=FGuid(7,53,I+1,J+1);
        P.Mass=5.0f*(J+1); P.Health=100-J*17;
        P.Box=MakeBox(FTransform(FQuat::Identity,GetActorLocation()+FVector(J*100,I*1800+(I==4 && J%2==1?80:0),500)),P.Mass);
    }
    TArray<int32> InitialRoots;
    T.bSetup=AnalyzeRoots(T,I,false,InitialRoots)&&InitialRoots==TArray<int32>{0,0,0,0};
    if(T.bSetup) T.bSetup=Weld(T,InitialRoots);
    if(T.bSetup)
    {
        UBoxComponent* Root=T.Parts[0].Box;
        T.bSetup=FMath::Abs(Root->GetMass()-50.0)<=0.1;
        Root->SetPhysicsLinearVelocity(FVector(80,30,0));
        Root->SetPhysicsAngularVelocityInRadians(FVector(0,0,0.6));
        Root->WakeAllRigidBodies();
    }
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHE2 %s START setup=%d mass=%.3f"),SplitNames[I],T.bSetup,T.Parts[0].Box->GetMass());
}
void AMachinePhysicsTopologySplitFixture::BeginPlay()
{
    Super::BeginPlay();
    if(!GetActorScale3D().Equals(FVector::OneVector)||!GetActorQuat().Equals(FQuat::Identity))
    { UE_LOG(LogTemp,Error,TEXT("MBPhysicsLab BATCHE2 INVALID transform")); SetActorTickEnabled(false); return; }
    AwakeMaterial=NewObject<UPhysicalMaterial>(this);
    AwakeMaterial->SleepLinearVelocityThreshold=0;
    AwakeMaterial->SleepAngularVelocityThreshold=0;
    AwakeMaterial->SleepCounterThreshold=100000;
    for(int32 I=0;I<SplitCount;++I) Setup(I);
}
void AMachinePhysicsTopologySplitFixture::Split(int32 I)
{
    FTrial& T=Trials[I];
    if(!T.bSetup||!CheckGroups(T)) return;
    T.PreHits=TraceParts(T);
    UBoxComponent* OldRoot=T.Parts[0].Box;
    T.OldCOM=OldRoot->GetCenterOfMass();
    T.OldV=OldRoot->GetPhysicsLinearVelocity();
    T.OldW=OldRoot->GetPhysicsAngularVelocityInRadians();
    for(FPart& P:T.Parts) P.Before=P.Box->GetComponentTransform();
    double InitialCOMError=0;
    if(!MeasureMomentum(T,T.BeforeP,T.BeforeL,InitialCOMError)) return;
    T.COMError=InitialCOMError;
    TArray<int32> NewRoots;
    if(!AnalyzeRoots(T,I,true,NewRoots)) return;
    const TArray<int32> ExpectedRoots = I==0||I==4?TArray<int32>{0,0,2,2}:
        I==1?TArray<int32>{0,0,0,0}:I==2?TArray<int32>{0,1,1,1}:TArray<int32>{0,1,1,3};
    T.bTopology=NewRoots==ExpectedRoots;
    if(!T.bTopology) return;
    for(int32 J=0;J<PartCount;++J) if(NewRoots[J]==J) ++T.ActualGroups;
    if(NewRoots==T.Roots)
    {
        // A redundant edge was removed. Preserve the existing physics representation.
        for(const FPart& Part:T.Parts) T.NoOpComponents.Add(Part.Box);
        T.bNoOpPreserved=true;
    }
    else
    {
        for(int32 J=PartCount-1;J>0;--J)
            if(T.Roots[J]!=J) T.Parts[J].Box->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        for(FPart& P:T.Parts)
        {
            UBoxComponent* Old=P.Box; Old->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            OwnedComponents.Remove(Old); Old->DestroyComponent(); P.Box=nullptr;
        }
        for(FPart& P:T.Parts) P.Box=MakeBox(P.Before,P.Mass);
        if(!Weld(T,NewRoots)) return;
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
    T.bGroups=CheckGroups(T);
    if(!T.bGroups) return;
    T.bSplit=true;
    MeasureSplit(T);
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHE2 %s SPLIT oldCOM=%s oldV=%s oldW=%s massError=%.3f posError=%.3f velError=%.3f angularError=%.3f momentumErrorPct=%.3f"),SplitNames[I],*T.OldCOM.ToString(),*T.OldV.ToString(),*T.OldW.ToString(),T.MassError,T.PositionError,T.VelocityError,T.AngularError,T.MomentumError);
}
bool AMachinePhysicsTopologySplitFixture::AnalyzeRoots(const FTrial& T,int32 Scenario,bool bCut,TArray<int32>& OutRoots) const
{
    using namespace MachinePhysicsExperimental;
    if(T.Parts.Num()!=PartCount) return false;
    FMachineDesignRestorationData Data;
    Data.SchemaVersion=FMachineDesign::CurrentSchemaVersion;
    Data.Identity.MachineDesignID=FGuid(7,52,Scenario+1,100);
    Data.Identity.RevisionID=FGuid(7,52,Scenario+1,bCut?102:101);
    if(bCut) Data.ParentRevisionID=FGuid(7,52,Scenario+1,101);
    Data.DisplayName=TEXT("Topology split laboratory");
    for(const FPart& P:T.Parts)
    {
        FMachineDesignNode N;
        N.DesignNodeID=P.ID;
        N.DefinitionIdentity.PartDefinitionID=FGuid(7,52,99,1);
        N.DefinitionIdentity.DefinitionVersion=1;
        N.RelativeTransform=FTransform::Identity;
        Data.Nodes.Add(N);
    }
    auto Edge=[&](int32 ID,int32 A,int32 B,EConnectionType Type)
    {
        FMachineDesignConnection C;
        C.DesignConnectionID=FGuid(7,54,Scenario+1,ID+1);
        C.NodeA=T.Parts[A].ID; C.NodeB=T.Parts[B].ID;
        C.SocketA=FName(*FString::Printf(TEXT("Edge%dA"),ID));
        C.SocketB=FName(*FString::Printf(TEXT("Edge%dB"),ID));
        C.ConnectionType=Type; Data.Connections.Add(C);
    };
    for(int32 J=0;J<3;++J)
    {
        const bool bRemove=bCut&&((Scenario==2&&J==0)||(Scenario==3&&(J==0||J==2))||((Scenario==0||Scenario==1||Scenario==4)&&J==1));
        if(!bRemove) Edge(J,J,J+1,J==1?EConnectionType::Fixed:EConnectionType::Structural);
    }
    if(Scenario==1) Edge(3,0,3,EConnectionType::Structural);
    if(Scenario==4) Edge(4,1,2,EConnectionType::Electrical);
    FMachinePartRegistry Registry;
    FMachineDesign Design;
    if(!FMachineDesignRestoration::Restore(Data,Registry,Design).IsSuccess()) return false;
    FMechanicalTopology Topology;
    if(!FMachineMechanicalTopologyAnalyzer::Analyze(Design,Registry,Topology).IsSuccess()) return false;
    if(Topology.NodeToGroup.Num()!=PartCount||Topology.Articulations.Num()!=0||Topology.NonMechanicalConnections.Num()!=(Scenario==4?1:0)) return false;
    TArray<int32> Roots;
    for(const FPart& P:T.Parts)
    {
        const FGuid* Key=Topology.NodeToGroup.Find(P.ID);
        if(!Key) return false;
        const int32 Root=T.Parts.IndexOfByPredicate([&](const FPart& Candidate){return Candidate.ID==*Key;});
        if(Root==INDEX_NONE) return false;
        Roots.Add(Root);
    }
    OutRoots=MoveTemp(Roots);
    return true;
}
bool AMachinePhysicsTopologySplitFixture::MeasureMomentum(const FTrial& T,FVector& P,FVector& L,double& COMError) const
{
    if(!CheckGroups(T)) return false;
    P=FVector::ZeroVector; L=FVector::ZeroVector; COMError=0;
    // Independent analytic model: uniform 50 cm cubes, scalar inertia m*a^2/6.
    // Report angular momentum about the fixed world point OldCOM, not about a moving origin.
    for(int32 J=0;J<PartCount;++J)
    {
        if(T.Roots[J]!=J) continue;
        UBoxComponent* Root=T.Parts[J].Box;
        const FVector C=Root->GetCenterOfMass();
        const FVector V=Root->GetPhysicsLinearVelocity();
        const FVector W=Root->GetPhysicsAngularVelocityInRadians();
        FVector Weighted=FVector::ZeroVector; double Mass=0;
        for(int32 K=0;K<PartCount;++K)
        {
            if(T.Roots[K]!=J) continue;
            const FPart& Part=T.Parts[K];
            const FVector R=Part.Box->GetComponentLocation();
            const FVector PartP=(V+FVector::CrossProduct(W,R-C))*Part.Mass;
            P+=PartP;
            L+=W*(Part.Mass*2500.0/6.0)+FVector::CrossProduct(R-T.OldCOM,PartP);
            Weighted+=R*Part.Mass; Mass+=Part.Mass;
        }
        if(Mass<=0) return false;
        COMError=FMath::Max(COMError,FVector::Dist(C,Weighted/Mass));
    }
    return !P.ContainsNaN()&&!L.ContainsNaN()&&FMath::IsFinite(COMError);
}
void AMachinePhysicsTopologySplitFixture::MeasureSplit(FTrial& T)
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
    FVector MeasuredP=FVector::ZeroVector,MeasuredL=FVector::ZeroVector; double CurrentCOMError=0;
    const bool bMomentumMeasured=MeasureMomentum(T,MeasuredP,MeasuredL,CurrentCOMError);
    T.COMError=FMath::Max(T.COMError,CurrentCOMError);
    T.AngularMomentumError=100.0*FVector::Dist(MeasuredL,T.BeforeL)/FMath::Max(T.BeforeL.Size(),1.0);
    T.bMeasured=bMomentumMeasured&&FMath::IsFinite(T.AngularMomentumError)&&FMath::IsFinite(T.MassError)&&FMath::IsFinite(T.PositionError)&&FMath::IsFinite(T.AngleError)&&FMath::IsFinite(T.VelocityError)&&FMath::IsFinite(T.AngularError)&&FMath::IsFinite(T.MomentumError);
}
void AMachinePhysicsTopologySplitFixture::Report()
{
    int32 SetupCount=0,Passed=0;
    for(int32 I=0;I<Trials.Num();++I)
    {
        FTrial& T=Trials[I];
        T.bState=T.Parts.Num()==PartCount;
        for(int32 J=0;J<T.Parts.Num();++J)
        {
            const FPart& P=T.Parts[J];
            T.bState &= P.ID==FGuid(7,52,I+1,J+1)&&P.HitID==FGuid(7,53,I+1,J+1)&&P.Health==100-J*17&&P.Mass==5.0f*(J+1)&&P.LocalHit==FVector(0,0,25);
        }
        T.bGroups=T.bGroups&&CheckGroups(T);
        if(T.bSplit&&T.bGroups) T.PostHits=FMath::Min(T.PostHits,TraceParts(T));
        if(T.bSplit&&T.bGroups)
        {
            FVector P=FVector::ZeroVector,L=FVector::ZeroVector; double E=0;
            T.bPostMeasured=MeasureMomentum(T,P,L,E);
            T.COMError=FMath::Max(T.COMError,E);
            T.PostMomentumError=100.0*FVector::Dist(P,T.BeforeP)/FMath::Max(T.BeforeP.Size(),1.0);
            T.PostAngularMomentumError=100.0*FVector::Dist(L,T.BeforeL)/FMath::Max(T.BeforeL.Size(),1.0);
            T.bPostMeasured &= FMath::IsFinite(T.PostMomentumError)&&FMath::IsFinite(T.PostAngularMomentumError);
        }
        if(I==1)
        {
            T.bNoOpPreserved &= T.NoOpComponents.Num()==PartCount;
            if(T.bNoOpPreserved) for(int32 J=0;J<PartCount;++J)
                T.bNoOpPreserved &= T.NoOpComponents[J]==T.Parts[J].Box;
        }
        const int32 ExpectedGroups=I==1?1:I==3?3:2;
        const bool bPass=T.bTopology&&T.ActualGroups==ExpectedGroups&&(I!=1||T.bNoOpPreserved)&&T.bPostMeasured&&T.COMError<=0.5&&T.AngularMomentumError<=5.0&&T.PostMomentumError<=5.0&&T.PostAngularMomentumError<=5.0&&T.bSetup&&T.bSplit&&T.bMeasured&&T.bGroups&&T.bState&&T.PreHits==4&&T.PostHits==4&&T.MassError<=0.1&&T.PositionError<=0.5&&T.AngleError<=0.5&&T.VelocityError<=2.0&&T.AngularError<=2.0&&T.MomentumError<=5.0;
        SetupCount+=T.bSetup?1:0; Passed+=bPass?1:0;
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHE2 %s RESULT: %s setup=%d split=%d groups=%d state=%d preHits=%d postHits=%d massError=%.3f posError=%.3f angleError=%.3f velError=%.3f angularError=%.3f momentumErrorPct=%.3f topology=%d groupCount=%d noRebuild=%d comError=%.3f angularMomentumErrorPct=%.3f postMomentumErrorPct=%.3f postAngularMomentumErrorPct=%.3f postMeasured=%d"),SplitNames[I],bPass?TEXT("PASS"):TEXT("FAIL"),T.bSetup,T.bSplit,T.bGroups,T.bState,T.PreHits,T.PostHits,T.MassError,T.PositionError,T.AngleError,T.VelocityError,T.AngularError,T.MomentumError,T.bTopology,T.ActualGroups,T.bNoOpPreserved,T.COMError,T.AngularMomentumError,T.PostMomentumError,T.PostAngularMomentumError,T.bPostMeasured);
    }
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHE2 SUMMARY: setup=%d/%d passed=%d/%d t=%.3f"),SetupCount,SplitCount,Passed,SplitCount,Elapsed);
}
void AMachinePhysicsTopologySplitFixture::Tick(float DeltaSeconds)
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

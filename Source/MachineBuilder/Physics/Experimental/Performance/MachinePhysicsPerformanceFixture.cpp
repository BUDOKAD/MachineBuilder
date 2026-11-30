#include "Physics/Experimental/Performance/MachinePhysicsPerformanceFixture.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "HAL/PlatformTime.h"

AMachinePhysicsPerformanceFixture::AMachinePhysicsPerformanceFixture()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
UBoxComponent* AMachinePhysicsPerformanceFixture::MakeBox(const FVector& Position,const FVector& Extent,bool bDynamic)
{
    UBoxComponent* Box=NewObject<UBoxComponent>(this);
    AddInstanceComponent(Box); OwnedComponents.Add(Box);
    Box->SetMobility(bDynamic?EComponentMobility::Movable:EComponentMobility::Static);
    Box->InitBoxExtent(Extent); Box->SetWorldLocation(Position);
    Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Box->SetCollisionObjectType(bDynamic?ECC_PhysicsBody:ECC_WorldStatic);
    Box->SetCollisionResponseToAllChannels(ECR_Ignore);
    Box->SetCollisionResponseToChannel(bDynamic?ECC_WorldStatic:ECC_PhysicsBody,ECR_Block);
    Box->SetPhysMaterialOverride(SurfaceMaterial);
    Box->RegisterComponent();
    if(bDynamic)
    {
        Box->SetEnableGravity(true); Box->SetLinearDamping(0); Box->SetAngularDamping(0);
        Box->SetSimulatePhysics(true); Box->SetMassOverrideInKg(NAME_None,10,true);
    }
    return Box;
}
void AMachinePhysicsPerformanceFixture::BeginPlay()
{
    Super::BeginPlay();
    if(ExperimentGroup<1||ExperimentGroup>15||!GetActorScale3D().Equals(FVector::OneVector)||!GetActorQuat().Equals(FQuat::Identity))
    { UE_LOG(LogTemp,Error,TEXT("MBPhysicsLab G1 INVALID group or transform")); SetActorTickEnabled(false); return; }
    const int32 Sizes[]={10,50,100,250,500};
    PartTotal=Sizes[(ExperimentGroup-1)/3]; Mode=(ExperimentGroup-1)%3;
    const double Begin=FPlatformTime::Seconds();
    SurfaceMaterial=NewObject<UPhysicalMaterial>(this);
    SurfaceMaterial->Friction=0; SurfaceMaterial->StaticFriction=0; SurfaceMaterial->Restitution=0;
    SurfaceMaterial->bOverrideFrictionCombineMode=true; SurfaceMaterial->FrictionCombineMode=EFrictionCombineMode::Min;
    MakeBox(GetActorLocation()+FVector(2500,2500,0),FVector(6000,6000,10),false);
    bSetup=true;
    for(int32 I=0;I<PartTotal;++I)
    {
        const int32 Cluster=I/10, Slot=I%10;
        const FVector P=GetActorLocation()+FVector((Cluster%5)*1000+Slot*60,(Cluster/5)*300,100);
        UBoxComponent* Box=MakeBox(P,FVector(25),true); Parts.Add(Box);
        bSetup &= Box->IsSimulatingPhysics();
        if(Mode!=2||Slot==0) Roots.Add(Box);
        if(Slot==0||Mode==0) continue;
        if(Mode==1)
        {
            UPhysicsConstraintComponent* Joint=NewObject<UPhysicsConstraintComponent>(this);
            AddInstanceComponent(Joint); OwnedComponents.Add(Joint);
            Joint->SetWorldLocation(P-FVector(30,0,0));
            Joint->SetLinearXLimit(LCM_Locked,0); Joint->SetLinearYLimit(LCM_Locked,0); Joint->SetLinearZLimit(LCM_Locked,0);
            Joint->SetAngularSwing1Limit(ACM_Locked,0); Joint->SetAngularSwing2Limit(ACM_Locked,0); Joint->SetAngularTwistLimit(ACM_Locked,0);
            Joint->SetDisableCollision(true); Joint->RegisterComponent();
            Joint->SetConstrainedComponents(Parts[I-1],NAME_None,Box,NAME_None); ++JointTotal;
        }
        else
        {
            UBoxComponent* Parent=Parts[I-Slot];
            const FAttachmentTransformRules Rules(EAttachmentRule::KeepWorld,true);
            bSetup &= Box->AttachToComponent(Parent,Rules)&&Box->IsWelded()&&Box->GetBodyInstance(NAME_None,true)==Parent->GetBodyInstance(NAME_None,true);
        }
    }
    double TotalMass=0;
    for(UBoxComponent* B:Roots)
    {
        // Each welded shape already contributes its individual 10 kg mass.
        TotalMass+=B->GetMass(); B->SetPhysicsLinearVelocity(FVector(100,0,0)); B->WakeAllRigidBodies();
    }
    bSetup &= FMath::Abs(TotalMass-PartTotal*10.0)<0.1;
    SetupMs=(FPlatformTime::Seconds()-Begin)*1000;
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab G1 START group=%d mode=%d parts=%d bodies=%d joints=%d mass=%.3f setupMs=%.3f setup=%d"),ExperimentGroup,Mode,PartTotal,Roots.Num(),JointTotal,TotalMass,SetupMs,bSetup);
    if(!bSetup) { Report(); SetActorTickEnabled(false); }
}
void AMachinePhysicsPerformanceFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const double Now=FPlatformTime::Seconds();
    Elapsed+=DeltaSeconds;
    if(Elapsed>=2 && LastWall>0)
    {
        FrameMs.Add((Now-LastWall)*1000);
        // Sample awake population every 60 frames; identical cadence for every mode.
        if(FrameMs.Num()%60==1)
        {
            int32 AwakeBodies=0;
            for(UBoxComponent* B:Roots) AwakeBodies+=B->IsAnyRigidBodyAwake()?1:0;
            AwakeSum+=double(AwakeBodies)/FMath::Max(1,Roots.Num()); ++AwakeSamples;
        }
    }
    LastWall=Now;
    if(Elapsed>=12) { Report(); SetActorTickEnabled(false); }
}
void AMachinePhysicsPerformanceFixture::Report()
{
    bool bFinite=true;
    for(int32 I=0;I<Parts.Num();++I)
    {
        const FVector P=Parts[I]->GetComponentLocation();
        bFinite &= !P.ContainsNaN();
        if(Mode!=0 && I%10!=0)
        {
            UBoxComponent* Parent=Parts[I-I%10];
            const FVector Expected=Parent->GetComponentTransform().TransformPosition(FVector((I%10)*60,0,0));
            PeakGeometry=FMath::Max(PeakGeometry,FVector::Dist(P,Expected));
        }
    }
    FrameMs.Sort(); double SumMs=0; for(double V:FrameMs) SumMs+=V;
    const int32 Samples=FrameMs.Num();
    const double Mean=Samples?SumMs/Samples:0;
    const double P95=Samples?FrameMs[FMath::Clamp(FMath::CeilToInt(Samples*0.95)-1,0,Samples-1)]:0;
    const double P50=Samples?FrameMs[(Samples-1)/2]:0;
    const double Worst=Samples?FrameMs.Last():0;
    const double AwakeFraction=AwakeSamples?AwakeSum/AwakeSamples:0;
    const bool bValid=bSetup&&bFinite&&Samples>=30&&Elapsed>=12;
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab G1 RESULT group=%d mode=%d parts=%d bodies=%d joints=%d valid=%d finite=%d samples=%d simTime=%.3f setupMs=%.3f meanMs=%.3f p50Ms=%.3f p95Ms=%.3f maxMs=%.3f fps=%.3f awakeFraction=%.3f awakeSamples=%d finalGeometryCm=%.3f"),ExperimentGroup,Mode,PartTotal,Roots.Num(),JointTotal,bValid,bFinite,Samples,Elapsed,SetupMs,Mean,P50,P95,Worst,Mean>0?1000/Mean:0,AwakeFraction,AwakeSamples,PeakGeometry);
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab G1 SUMMARY group=%d valid=%d"),ExperimentGroup,bValid);
}

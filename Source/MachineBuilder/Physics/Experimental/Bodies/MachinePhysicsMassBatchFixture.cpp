#include "Physics/Experimental/Bodies/MachinePhysicsMassBatchFixture.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "PhysicsEngine/BodyInstance.h"

AMachinePhysicsMassBatchFixture::AMachinePhysicsMassBatchFixture()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AMachinePhysicsMassBatchFixture::Setup(const TCHAR* ID, const TArray<double>& Masses, const TArray<FVector>& Extents, const TArray<FVector>& Offsets)
{
    FTrial& T = Trials.AddDefaulted_GetRef();
    T.ID = ID; T.Masses = Masses; T.Extents = Extents; T.Offsets = Offsets;
    const FVector Origin = GetActorLocation() + FVector(0, 2000.0 * Trials.Num(), 300);
    for (int32 I = 0; I < Masses.Num(); ++I)
    {
        UBoxComponent* Box = NewObject<UBoxComponent>(this);
        AddInstanceComponent(Box);
        OwnedComponents.Add(Box);
        Box->SetMobility(EComponentMobility::Movable);
        Box->InitBoxExtent(Extents[I]);
        Box->SetWorldLocation(Origin + Offsets[I]);
        Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Box->SetCollisionObjectType(ECC_PhysicsBody);
        Box->SetCollisionResponseToAllChannels(ECR_Ignore);
        Box->RegisterComponent();
        Box->SetEnableGravity(false);
        Box->SetSimulatePhysics(true);
        Box->SetMassOverrideInKg(NAME_None, static_cast<float>(Masses[I]), true);
        T.bValid &= Box->IsSimulatingPhysics() && FMath::Abs(Box->GetMass() - Masses[I]) <= 0.01;
        T.Parts.Add(Box);
    }
    for (int32 I = 1; I < T.Parts.Num(); ++I)
    {
        UBoxComponent* Child = T.Parts[I];
        T.bValid &= Child->AttachToComponent(T.Parts[0], FAttachmentTransformRules(EAttachmentRule::KeepWorld, true));
        T.bValid &= Child->IsWelded() && Child->GetBodyInstance(NAME_None, true) == T.Parts[0]->GetBodyInstance(NAME_None, true);
    }
    UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab BATCHB %s START parts=%d valid=%d"), *T.ID, T.Parts.Num(), T.bValid);
}

void AMachinePhysicsMassBatchFixture::BeginPlay()
{
    Super::BeginPlay();
    if (!GetActorScale3D().Equals(FVector::OneVector) || !GetActorQuat().Equals(FQuat::Identity))
    { UE_LOG(LogTemp, Error, TEXT("MBPhysicsLab BATCHB INVALID transform")); SetActorTickEnabled(false); return; }
    Setup(TEXT("MASS-001"), {10}, {FVector(25)}, {FVector::ZeroVector});
    Setup(TEXT("MASS-002"), {10,10}, {FVector(25),FVector(25)}, {FVector::ZeroVector,FVector(100,0,0)});
    Setup(TEXT("MASS-003"), {10,30}, {FVector(25),FVector(25)}, {FVector::ZeroVector,FVector(100,0,0)});
    Setup(TEXT("MASS-004"), {30,10}, {FVector(25),FVector(25)}, {FVector::ZeroVector,FVector(100,0,0)});
    Setup(TEXT("MASS-005"), {10,20,30}, {FVector(25,15,10),FVector(35,20,15),FVector(15,30,20)}, {FVector::ZeroVector,FVector(100,0,0),FVector(250,0,0)});
}

bool AMachinePhysicsMassBatchFixture::Evaluate(const FTrial& T)
{
    double ExpectedMass = 0;
    FVector ExpectedCOM = FVector::ZeroVector;
    for (int32 I = 0; I < T.Masses.Num(); ++I)
    {
        ExpectedMass += T.Masses[I];
        ExpectedCOM += T.Offsets[I] * T.Masses[I];
    }
    ExpectedCOM /= ExpectedMass;
    FVector ExpectedInertia = FVector::ZeroVector;
    for (int32 I = 0; I < T.Masses.Num(); ++I)
    {
        const FVector E = T.Extents[I];
        const FVector D = T.Offsets[I] - ExpectedCOM;
        const double M = T.Masses[I];
        // Uniform box inertia about its own center, then parallel-axis theorem.
        ExpectedInertia += FVector(M*(E.Y*E.Y+E.Z*E.Z)/3.0, M*(E.X*E.X+E.Z*E.Z)/3.0, M*(E.X*E.X+E.Y*E.Y)/3.0);
        ExpectedInertia += M * FVector(D.Y*D.Y+D.Z*D.Z, D.X*D.X+D.Z*D.Z, D.X*D.X+D.Y*D.Y);
    }
    UBoxComponent* Root = T.Parts[0];
    const double ActualMass = Root->GetMass();
    const FVector ActualCOM = Root->GetComponentTransform().InverseTransformPosition(Root->GetCenterOfMass(NAME_None));
    const FVector ActualInertia = Root->GetInertiaTensor(NAME_None);
    // Compare unordered principal magnitudes; axis mapping is a separate experiment.
    TArray<double> A = {ActualInertia.X,ActualInertia.Y,ActualInertia.Z};
    TArray<double> E = {ExpectedInertia.X,ExpectedInertia.Y,ExpectedInertia.Z};
    A.Sort(); E.Sort();
    double InertiaError = 0;
    for (int32 I = 0; I < 3; ++I) { InertiaError = FMath::Max(InertiaError, FMath::Abs(A[I]-E[I])/E[I]*100.0); }
    const double COMError = FVector::Dist(ActualCOM,ExpectedCOM);
    const bool bFinite = FMath::IsFinite(ActualMass) && !ActualCOM.ContainsNaN() && !ActualInertia.ContainsNaN();
    const bool bMass = bFinite && FMath::Abs(ActualMass-ExpectedMass) <= 0.1;
    const bool bCOM = bFinite && COMError <= 0.5;
    const bool bInertia = bFinite && InertiaError <= 5.0;
    const bool bPass = T.bValid && bMass && bCOM && bInertia;
    UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab BATCHB %s RESULT: %s setup=%d mass=%.3f expectedMass=%.3f massOK=%d com=(%s) expectedCOM=(%s) comError=%.3f comOK=%d inertia=(%s) expectedInertia=(%s) inertiaErrorPct=%.3f inertiaOK=%d"), *T.ID,bPass?TEXT("PASS"):TEXT("FAIL"),T.bValid,ActualMass,ExpectedMass,bMass,*ActualCOM.ToString(),*ExpectedCOM.ToString(),COMError,bCOM,*ActualInertia.ToString(),*ExpectedInertia.ToString(),InertiaError,bInertia);
    return bPass;
}

void AMachinePhysicsMassBatchFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Elapsed += DeltaSeconds;
    if (Elapsed < 2.0f) { return; }
    int32 Passed = 0;
    for (const FTrial& T : Trials) { Passed += Evaluate(T) ? 1 : 0; }
    UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab BATCHB SUMMARY: passed=%d/%d t=%.3f"),Passed,Trials.Num(),Elapsed);
    SetActorTickEnabled(false);
}

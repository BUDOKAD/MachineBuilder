#include "Physics/Experimental/Bodies/MachinePhysicsIndependentFixture.h"
#include "Components/BoxComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"

AMachinePhysicsIndependentFixture::AMachinePhysicsIndependentFixture()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    Floor = CreateDefaultSubobject<UBoxComponent>(TEXT("Floor"));
    SetRootComponent(Floor);
    Floor->SetMobility(EComponentMobility::Static);
    Floor->InitBoxExtent(FVector(500.0, 500.0, 10.0));
    Floor->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Floor->SetCollisionObjectType(ECC_WorldStatic);
    Floor->SetCollisionResponseToAllChannels(ECR_Ignore);
    Floor->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
    for (int32 Index = 0; Index < 10; ++Index)
    {
        const FName Name(*FString::Printf(TEXT("Body_%02d"), Index));
        UBoxComponent* Body = CreateDefaultSubobject<UBoxComponent>(Name);
        Body->SetupAttachment(Floor);
        Body->SetMobility(EComponentMobility::Movable);
        Body->InitBoxExtent(FVector(25.0));
        Body->SetRelativeLocation(FVector((Index % 5 - 2) * 100.0,
            (Index / 5 - 0.5) * 100.0, 210.0));
        Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Body->SetCollisionObjectType(ECC_PhysicsBody);
        Body->SetCollisionResponseToAllChannels(ECR_Ignore);
        Body->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
        Body->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
        Body->SetEnableGravity(true);
        Bodies.Add(Body);
    }
}

void AMachinePhysicsIndependentFixture::BeginPlay()
{
    Super::BeginPlay();
    if (!GetActorScale3D().Equals(FVector::OneVector) ||
        !GetActorQuat().Equals(FQuat::Identity) || Bodies.Num() != 10)
    {
        UE_LOG(LogTemp, Error, TEXT("MBPhysicsLab INDEPENDENT INVALID: fixture transform or count"));
        SetActorTickEnabled(false);
        return;
    }
    for (UBoxComponent* Body : Bodies)
    {
        Body->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        Body->SetSimulatePhysics(true);
        Body->SetMassOverrideInKg(NAME_None, 10.0f, true);
        Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Body->WakeAllRigidBodies();
        if (!Body->IsSimulatingPhysics())
        {
            UE_LOG(LogTemp, Error, TEXT("MBPhysicsLab INDEPENDENT INVALID: simulation did not start"));
            SetActorTickEnabled(false);
            return;
        }
    }
    UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab INDEPENDENT START: bodies=%d gravityZ=%.3f"),
        Bodies.Num(), GetWorld()->GetGravityZ());
}

void AMachinePhysicsIndependentFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Elapsed += DeltaSeconds;
    DrawDebugBox(GetWorld(), Floor->GetComponentLocation(), Floor->GetScaledBoxExtent(),
        Floor->GetComponentQuat(), FColor::Green, false, 0.0f, 0, 2.0f);
    for (UBoxComponent* Body : Bodies)
    {
        DrawDebugBox(GetWorld(), Body->GetComponentLocation(), Body->GetScaledBoxExtent(),
            Body->GetComponentQuat(), FColor::Cyan, false, 0.0f, 0, 2.0f);
    }
    if (!bSampled && Elapsed >= 3.0f)
    {
        for (UBoxComponent* Body : Bodies)
        {
            RestSamples.Add(Body->GetComponentLocation());
        }
        bSampled = true;
        UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab INDEPENDENT SAMPLE: t=%.3f count=%d"), Elapsed, RestSamples.Num());
    }
    if (Elapsed < 5.0f) { return; }
    int32 Passed = 0;
    double TotalMass = 0.0;
    for (int32 Index = 0; Index < Bodies.Num(); ++Index)
    {
        UBoxComponent* Body = Bodies[Index];
        const FVector Position = Body->GetComponentLocation();
        const double Z = Position.Z - Floor->GetComponentLocation().Z;
        const double Speed = Body->GetPhysicsLinearVelocity().Size();
        const double Drift = RestSamples.IsValidIndex(Index) ? FVector::Dist(Position, RestSamples[Index]) : -1.0;
        const double Mass = Body->GetMass();
        TotalMass += Mass;
        const bool bPass = Body->IsSimulatingPhysics() && FMath::Abs(Z - 35.0) <= 2.0 &&
            Speed <= 1.0 && Drift >= 0.0 && Drift <= 1.0 && FMath::Abs(Mass - 10.0) <= 0.1;
        Passed += bPass ? 1 : 0;
        UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab INDEPENDENT BODY %d: %s relativeZ=%.3f speed=%.3f drift=%.3f mass=%.3f"),
            Index, bPass ? TEXT("PASS") : TEXT("FAIL"), Z, Speed, Drift, Mass);
    }
    UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab INDEPENDENT RESULT: %s t=%.3f passed=%d/%d totalMass=%.3f kg"),
        Passed == 10 && Bodies.Num() == 10 ? TEXT("PASS") : TEXT("FAIL"), Elapsed, Passed, Bodies.Num(), TotalMass);
    SetActorTickEnabled(false);
}

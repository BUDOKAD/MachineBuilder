#include "Physics/Experimental/Bodies/MachinePhysicsDropFixture.h"
#include "Components/BoxComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"

AMachinePhysicsDropFixture::AMachinePhysicsDropFixture()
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

    Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
    Body->SetupAttachment(Floor);
    Body->SetMobility(EComponentMobility::Movable);
    Body->InitBoxExtent(FVector(25.0));
    Body->SetRelativeLocation(FVector(0.0, 0.0, 210.0));
    Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Body->SetCollisionObjectType(ECC_PhysicsBody);
    Body->SetCollisionResponseToAllChannels(ECR_Ignore);
    Body->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
    Body->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
    Body->SetEnableGravity(true);
}

void AMachinePhysicsDropFixture::BeginPlay()
{
    Super::BeginPlay();
    if (!GetActorScale3D().Equals(FVector::OneVector) ||
        !GetActorQuat().Equals(FQuat::Identity))
    {
        UE_LOG(LogTemp, Error, TEXT("MBPhysicsLab DROP INVALID: fixture needs zero rotation and unit scale"));
        SetActorTickEnabled(false);
        return;
    }
    Body->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
    Body->SetSimulatePhysics(true);
    Body->SetMassOverrideInKg(NAME_None, 10.0f, true);
    Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
    Body->WakeAllRigidBodies();
    if (!Body->IsSimulatingPhysics())
    {
        UE_LOG(LogTemp, Error, TEXT("MBPhysicsLab DROP INVALID: simulation did not start"));
        SetActorTickEnabled(false);
        return;
    }
    UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab DROP START: relativeZ=%.3f cm mass=%.3f kg gravityZ=%.3f cm/s2"),
        Body->GetComponentLocation().Z - Floor->GetComponentLocation().Z,
        Body->GetMass(), GetWorld()->GetGravityZ());
}

void AMachinePhysicsDropFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Elapsed += DeltaSeconds;
    const FVector Position = Body->GetComponentLocation();
    DrawDebugBox(GetWorld(), Floor->GetComponentLocation(), Floor->GetScaledBoxExtent(),
        Floor->GetComponentQuat(), FColor::Green, false, 0.0f, 0, 2.0f);
    DrawDebugBox(GetWorld(), Position, Body->GetScaledBoxExtent(),
        Body->GetComponentQuat(), FColor::Cyan, false, 0.0f, 0, 2.0f);
    if (!bRestSample && Elapsed >= 3.0f)
    {
        RestSample = Position;
        bRestSample = true;
        UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab DROP SAMPLE: t=%.3f relativeZ=%.3f speed=%.3f cm/s"),
            Elapsed, Position.Z - Floor->GetComponentLocation().Z, Body->GetPhysicsLinearVelocity().Size());
    }
    if (Elapsed >= 5.0f)
    {
        const double RelativeZ = Position.Z - Floor->GetComponentLocation().Z;
        const double Speed = Body->GetPhysicsLinearVelocity().Size();
        const double Drift = FVector::Dist(Position, RestSample);
        const double Mass = Body->GetMass();
        const bool bPass = bRestSample && Body->IsSimulatingPhysics() &&
            FMath::Abs(RelativeZ - 35.0) <= 2.0 && Speed <= 1.0 &&
            Drift <= 1.0 && FMath::Abs(Mass - 10.0) <= 0.1;
        UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab DROP RESULT: %s t=%.3f relativeZ=%.3f cm speed=%.3f cm/s drift=%.3f cm mass=%.3f kg"),
            bPass ? TEXT("PASS") : TEXT("FAIL"), Elapsed, RelativeZ, Speed, Drift, Mass);
        SetActorTickEnabled(false);
    }
}

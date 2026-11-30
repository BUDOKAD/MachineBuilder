#include "Physics/Experimental/Bodies/MachinePhysicsConstrainedFixture.h"
#include "Components/BoxComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"

AMachinePhysicsConstrainedFixture::AMachinePhysicsConstrainedFixture()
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
        Body->SetRelativeLocation(FVector(((Index < 5 ? Index : 9 - Index) - 2) * 100.0,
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

void AMachinePhysicsConstrainedFixture::BeginPlay()
{
    Super::BeginPlay();
    if (!GetActorScale3D().Equals(FVector::OneVector) ||
        !GetActorQuat().Equals(FQuat::Identity) || Bodies.Num() != 10)
    {
        UE_LOG(LogTemp, Error, TEXT("MBPhysicsLab CONSTRAINED INVALID: fixture transform or count"));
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
            UE_LOG(LogTemp, Error, TEXT("MBPhysicsLab CONSTRAINED INVALID: simulation did not start"));
            SetActorTickEnabled(false);
            return;
        }
    }
    for (UBoxComponent* Body : Bodies)
    {
        InitialOffsets.Add(Bodies[0]->GetComponentQuat().UnrotateVector(
            Body->GetComponentLocation() - Bodies[0]->GetComponentLocation()));
    }
    for (int32 Index = 1; Index < Bodies.Num(); ++Index)
    {
        UPhysicsConstraintComponent* Joint = NewObject<UPhysicsConstraintComponent>(this);
        AddInstanceComponent(Joint);
        Joint->SetupAttachment(Floor);
        Joint->SetMobility(EComponentMobility::Movable);
        Joint->SetWorldLocation((Bodies[Index-1]->GetComponentLocation() +
            Bodies[Index]->GetComponentLocation()) * 0.5);
        Joint->SetLinearXLimit(LCM_Locked, 0.0f);
        Joint->SetLinearYLimit(LCM_Locked, 0.0f);
        Joint->SetLinearZLimit(LCM_Locked, 0.0f);
        Joint->SetAngularSwing1Limit(ACM_Locked, 0.0f);
        Joint->SetAngularSwing2Limit(ACM_Locked, 0.0f);
        Joint->SetAngularTwistLimit(ACM_Locked, 0.0f);
        Joint->SetDisableCollision(true);
        Joint->RegisterComponent();
        Joint->SetConstrainedComponents(Bodies[Index-1], NAME_None, Bodies[Index], NAME_None);
        Joints.Add(Joint);
    }
    UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab CONSTRAINED START: bodies=%d joints=%d gravityZ=%.3f"),
        Bodies.Num(), Joints.Num(), GetWorld()->GetGravityZ());
}

void AMachinePhysicsConstrainedFixture::Tick(float DeltaSeconds)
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
    double OffsetError = 0.0;
    double AngleError = 0.0;
    const FQuat RootRotation = Bodies[0]->GetComponentQuat();
    const FVector RootPosition = Bodies[0]->GetComponentLocation();
    for (int32 Index = 1; Index < Bodies.Num(); ++Index)
    {
        DrawDebugLine(GetWorld(), Bodies[Index-1]->GetComponentLocation(),
            Bodies[Index]->GetComponentLocation(), FColor::Yellow, false, 0.0f, 0, 2.0f);
        OffsetError = FMath::Max(OffsetError, FVector::Dist(InitialOffsets[Index],
            RootRotation.UnrotateVector(Bodies[Index]->GetComponentLocation() - RootPosition)));
        AngleError = FMath::Max(AngleError, FMath::RadiansToDegrees(
            RootRotation.AngularDistance(Bodies[Index]->GetComponentQuat())));
    }
    PeakOffsetError = FMath::Max(PeakOffsetError, OffsetError);
    PeakAngleError = FMath::Max(PeakAngleError, AngleError);
    if (!bSampled && Elapsed >= 3.0f)
    {
        for (UBoxComponent* Body : Bodies)
        {
            RestSamples.Add(Body->GetComponentLocation());
        }
        bSampled = true;
        UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab CONSTRAINED SAMPLE: t=%.3f count=%d"), Elapsed, RestSamples.Num());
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
        const double AngularSpeed = Body->GetPhysicsAngularVelocityInDegrees().Size();
        const double Mass = Body->GetMass();
        TotalMass += Mass;
        const bool bPass = Body->IsSimulatingPhysics() && FMath::Abs(Z - 35.0) <= 2.0 &&
            Speed <= 1.0 && AngularSpeed <= 1.0 && Drift >= 0.0 && Drift <= 1.0 && FMath::Abs(Mass - 10.0) <= 0.1;
        Passed += bPass ? 1 : 0;
        UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab CONSTRAINED BODY %d: %s relativeZ=%.3f speed=%.3f angularSpeed=%.3f drift=%.3f mass=%.3f"),
            Index, bPass ? TEXT("PASS") : TEXT("FAIL"), Z, Speed, AngularSpeed, Drift, Mass);
    }
    const bool bGeometryPass = OffsetError <= 2.0 && AngleError <= 2.0 &&
        PeakOffsetError <= 5.0 && PeakAngleError <= 5.0;
    UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab CONSTRAINED GEOMETRY: finalOffset=%.3f cm finalAngle=%.3f deg peakOffset=%.3f cm peakAngle=%.3f deg"),
        OffsetError, AngleError, PeakOffsetError, PeakAngleError);
    UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab CONSTRAINED RESULT: %s t=%.3f passed=%d/%d joints=%d totalMass=%.3f kg"),
        Passed == 10 && Bodies.Num() == 10 && Joints.Num() == 9 && bGeometryPass ? TEXT("PASS") : TEXT("FAIL"),
        Elapsed, Passed, Bodies.Num(), Joints.Num(), TotalMass);
    SetActorTickEnabled(false);
}

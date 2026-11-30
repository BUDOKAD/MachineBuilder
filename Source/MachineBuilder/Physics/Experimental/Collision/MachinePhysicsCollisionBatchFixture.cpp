#include "Physics/Experimental/Collision/MachinePhysicsCollisionBatchFixture.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "PhysicsEngine/BodyInstance.h"

AMachinePhysicsCollisionBatchFixture::AMachinePhysicsCollisionBatchFixture()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AMachinePhysicsCollisionBatchFixture::Setup(const TCHAR* ID, bool bWeld, double Yaw, const TArray<FVector>& Offsets)
{
    FTrial& T = Trials.AddDefaulted_GetRef();
    T.ID = ID;
    T.Origin = GetActorLocation() + FVector(0, 2000.0 * Trials.Num(), 300);
    T.Rotation = FRotator(0, Yaw, 0).Quaternion();
    for (int32 I = 0; I < Offsets.Num(); ++I)
    {
        UBoxComponent* Box = NewObject<UBoxComponent>(this);
        AddInstanceComponent(Box);
        OwnedComponents.Add(Box);
        Box->SetMobility(EComponentMobility::Movable);
        Box->InitBoxExtent(FVector(25));
        Box->SetWorldLocationAndRotation(T.Origin + T.Rotation.RotateVector(Offsets[I]), T.Rotation);
        Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Box->SetCollisionObjectType(ECC_PhysicsBody);
        Box->SetCollisionResponseToAllChannels(ECR_Ignore);
        Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
        Box->RegisterComponent();
        Box->SetEnableGravity(false);
        Box->SetSimulatePhysics(true);
        Box->SetMassOverrideInKg(NAME_None, 10.0f, true);
        T.bValid &= Box->IsSimulatingPhysics();
        T.Parts.Add(Box);
        T.IDs.Add(FGuid(7, 3, Trials.Num(), I + 1));
    }
    if (bWeld)
    {
        for (int32 I = 1; I < T.Parts.Num(); ++I)
        {
            UBoxComponent* Child = T.Parts[I];
            T.bValid &= Child->AttachToComponent(T.Parts[0], FAttachmentTransformRules(EAttachmentRule::KeepWorld, true));
            T.bValid &= Child->IsWelded() && Child->GetBodyInstance(NAME_None, true) == T.Parts[0]->GetBodyInstance(NAME_None, true);
        }
    }
    UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab BATCHC %s START parts=%d welded=%d valid=%d"), *T.ID, T.Parts.Num(), bWeld, T.bValid);
}

void AMachinePhysicsCollisionBatchFixture::BeginPlay()
{
    Super::BeginPlay();
    if (!GetActorScale3D().Equals(FVector::OneVector) || !GetActorQuat().Equals(FQuat::Identity))
    { UE_LOG(LogTemp, Error, TEXT("MBPhysicsLab BATCHC INVALID transform")); SetActorTickEnabled(false); return; }
    const TArray<FVector> Row = {FVector::ZeroVector, FVector(100,0,0), FVector(200,0,0)};
    Setup(TEXT("HIT-001"), false, 0, Row);
    Setup(TEXT("HIT-002"), true, 0, Row);
    Setup(TEXT("HIT-003"), true, 37, Row);
    Setup(TEXT("HIT-004"), true, 0, Row);
    Setup(TEXT("HIT-005"), true, 0, {FVector::ZeroVector, FVector(0,0,100), FVector(100,0,0)});
}

bool AMachinePhysicsCollisionBatchFixture::Probe(const FTrial& T, const FVector& LocalStart, const FVector& LocalEnd, int32 Expected, int32& NativeCorrect, int32& NativeTotal)
{
    const FVector Start = T.Origin + T.Rotation.RotateVector(LocalStart);
    const FVector End = T.Origin + T.Rotation.RotateVector(LocalEnd);
    FHitResult Hit;
    FCollisionQueryParams Params;
    Params.bTraceComplex = false;
    Params.bReturnFaceIndex = true;
    const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);
    int32 Native = INDEX_NONE;
    int32 Geometric = INDEX_NONE;
    int32 Candidates = 0;
    FVector LocalPoint = FVector::ZeroVector;
    if (bHit)
    {
        for (int32 I = 0; I < T.Parts.Num(); ++I)
        {
            if (Hit.GetComponent() == T.Parts[I]) { Native = I; }
            const FVector P = T.Parts[I]->GetComponentTransform().InverseTransformPosition(Hit.ImpactPoint);
            const FVector A(FMath::Abs(P.X), FMath::Abs(P.Y), FMath::Abs(P.Z));
            const double MaxAxis = FMath::Max3(A.X, A.Y, A.Z);
            // Unique surface membership for separated axis-aligned local boxes only.
            if (MaxAxis <= 25.5 && MaxAxis >= 24.5)
            { ++Candidates; Geometric = I; LocalPoint = P; }
        }
        if (Candidates != 1) { Geometric = INDEX_NONE; }
    }
    const bool bOwnHit = bHit && Hit.GetActor() == this;
    const bool bNativeOK = Expected == INDEX_NONE ? !bHit : bOwnHit && Native == Expected;
    const bool bGeometryOK = Expected == INDEX_NONE ? !bHit : bOwnHit && Geometric == Expected && Candidates == 1;
    ++NativeTotal;
    NativeCorrect += bNativeOK ? 1 : 0;
    const FString MappedID = T.IDs.IsValidIndex(Geometric) ? T.IDs[Geometric].ToString() : TEXT("NONE");
    UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab BATCHC %s PROBE expected=%d hit=%d native=%d geometry=%d candidates=%d nativeOK=%d geometryOK=%d node=%s local=(%s) face=%d item=%d"), *T.ID, Expected, bHit, Native, Geometric, Candidates, bNativeOK, bGeometryOK, *MappedID, *LocalPoint.ToString(), Hit.FaceIndex, Hit.Item);
    return bGeometryOK;
}

void AMachinePhysicsCollisionBatchFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Elapsed += DeltaSeconds;
    if (Elapsed < 2.0f) { return; }
    int32 Passed = 0, NativeCorrect = 0, NativeTotal = 0;
    for (int32 I = 0; I < Trials.Num(); ++I)
    {
        const FTrial& T = Trials[I];
        bool bPass = T.bValid;
        const int32 BeforeCorrect = NativeCorrect, BeforeTotal = NativeTotal;
        if (I <= 2)
        {
            for (int32 Part = 0; Part < 3; ++Part)
            { bPass &= Probe(T, FVector(Part*100,0,200), FVector(Part*100,0,-200), Part, NativeCorrect, NativeTotal); }
        }
        else if (I == 3)
        {
            bPass &= Probe(T, FVector(50,0,200), FVector(50,0,-200), INDEX_NONE, NativeCorrect, NativeTotal);
            bPass &= Probe(T, FVector(150,0,200), FVector(150,0,-200), INDEX_NONE, NativeCorrect, NativeTotal);
            bPass &= Probe(T, FVector(100,0,200), FVector(100,0,-200), 1, NativeCorrect, NativeTotal);
        }
        else
        {
            bPass &= Probe(T, FVector(0,0,200), FVector(0,0,-200), 1, NativeCorrect, NativeTotal);
            bPass &= Probe(T, FVector(0,0,-200), FVector(0,0,200), 0, NativeCorrect, NativeTotal);
            bPass &= Probe(T, FVector(100,0,200), FVector(100,0,-200), 2, NativeCorrect, NativeTotal);
        }
        Passed += bPass ? 1 : 0;
        UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab BATCHC %s RESULT: %s native=%d/%d setup=%d"), *T.ID, bPass?TEXT("PASS"):TEXT("FAIL"), NativeCorrect-BeforeCorrect, NativeTotal-BeforeTotal, T.bValid);
    }
    UE_LOG(LogTemp, Display, TEXT("MBPhysicsLab BATCHC SUMMARY: passed=%d/%d native=%d/%d t=%.3f"), Passed, Trials.Num(), NativeCorrect, NativeTotal, Elapsed);
    SetActorTickEnabled(false);
}

#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsRigidBatchFixture.generated.h"

class UBoxComponent;
class UPhysicsConstraintComponent;

UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsRigidBatchFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsRigidBatchFixture();
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    struct FTrial
    {
        FString ID;
        UBoxComponent* Floor = nullptr;
        TArray<UBoxComponent*> Parts;
        TArray<UPhysicsConstraintComponent*> Joints;
        TArray<FTransform> InitialRelative;
        TArray<FVector> RestPositions;
        TArray<int32> Roots;
        double PeakOffset = 0.0;
        double PeakAngle = 0.0;
        double PeakAnchorError = 0.0;
        FVector AnchorA = FVector::ZeroVector;
        FVector AnchorB = FVector::ZeroVector;
        double InitialMass = 0.0;
        double PeakSpeedAfterImpulse = 0.0;
        bool bValid = true;
        bool bImpulse = false;
        bool bHybrid = false;
        bool bWeld = false;
    };
    TArray<FTrial> Trials;
    UPROPERTY()
    TArray<TObjectPtr<UActorComponent>> OwnedComponents;
    UBoxComponent* MakeBox(const FVector& Position, const FVector& Extent, const FQuat& Rotation, bool bDynamic);
    UPhysicsConstraintComponent* MakeJoint(UBoxComponent* A, UBoxComponent* B, const FVector& Anchor, bool bHinge);
    void SetupTrial(int32 Index, const TCHAR* ID, bool bWeld, bool bTilt, bool bImpulse, bool bHybrid);
    void Measure(FTrial& Trial, double& Offset, double& Angle, double& AnchorError);
    float Elapsed = 0.0f;
    bool bImpulsed = false;
    bool bSampled = false;
};

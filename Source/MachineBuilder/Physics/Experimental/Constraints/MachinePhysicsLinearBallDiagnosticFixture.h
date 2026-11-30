#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsLinearBallDiagnosticFixture.generated.h"
class UBoxComponent;
class UPhysicsConstraintComponent;
class UPhysicalMaterial;
UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsLinearBallDiagnosticFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsLinearBallDiagnosticFixture();
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    struct FTrial
    {
        UBoxComponent* Body = nullptr;
        UBoxComponent* Foot = nullptr;
        UPhysicsConstraintComponent* Joint = nullptr;
        FVector Origin = FVector::ZeroVector;
        FVector FootAnchor = FVector::ZeroVector;
        double PeakX = 0, PeakSide = 0, PeakAngle = 0, PeakAnchor = 0;
        double PeakSwing = 0, PeakTwist = 0;
        double PeakRotation = 0, PeakSpeed = 0, PeakY = 0, PeakZ = 0;
        bool bValid = false;
    };
    TArray<FTrial> Trials;
    UPROPERTY() TArray<TObjectPtr<UActorComponent>> OwnedComponents;
    UPROPERTY() TObjectPtr<UPhysicalMaterial> AwakeMaterial;
    UBoxComponent* Box(const FVector& P, bool bDynamic, bool bGravity = false);
    UPhysicsConstraintComponent* Joint(UBoxComponent* A, UBoxComponent* B, const FVector& P, int32 Kind, bool bLimited);
    double Elapsed = 0;
};

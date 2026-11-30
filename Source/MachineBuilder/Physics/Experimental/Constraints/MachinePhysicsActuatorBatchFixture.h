#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsActuatorBatchFixture.generated.h"

class UBoxComponent;
class UPhysicsConstraintComponent;

UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsActuatorBatchFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsActuatorBatchFixture();
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    struct FTrial
    {
        FString ID;
        UBoxComponent* Base = nullptr;
        UBoxComponent* Rotor = nullptr;
        UPhysicsConstraintComponent* Joint = nullptr;
        FVector Axis = FVector::UpVector;
        FVector BaseAnchor = FVector::ZeroVector;
        FVector RotorAnchor = FVector::ZeroVector;
        bool bValid = false;
        bool bUnlocked = false;
        double PreviousAngle = 0, Travel = 0, Angle = 0, Speed = 0;
        double PeakAnchor = 0, PeakAxis = 0, PeakTorque = 0;
        double LockedPeak = 0, EarlySpeed = 0, BaseSpeed = 0;
        double BaseYaw = 0, RotorYaw = 0, PeakReaction = 0;
        double PeakSpeed = 0, PeakMomentum = 0;
        double WindowError = 0;
        int32 Samples = 0;
        int32 DrivenSamples = 0, AsleepBeforeTorque = 0;
    };
    TArray<FTrial> Trials;
    UPROPERTY()
    TArray<TObjectPtr<UActorComponent>> OwnedComponents;
    UBoxComponent* Box(const FVector& Location, const FVector& Extent, bool bDynamic);
    void Setup(int32 Index, const TCHAR* ID);
    double Elapsed = 0;
};

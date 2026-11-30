#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsStabilizationBatchFixture.generated.h"

class UBoxComponent;
class UPhysicsConstraintComponent;
class UPhysicalMaterial;

// Experimental attitude controller. Not a production gyroscope or power network.
UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsStabilizationBatchFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsStabilizationBatchFixture();
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    struct FTrial
    {
        UBoxComponent* Body = nullptr;
        UBoxComponent* Rotor = nullptr;
        UPhysicsConstraintComponent* Support = nullptr;
        UPhysicsConstraintComponent* Ring = nullptr;
        FVector Pivot = FVector::ZeroVector;
        FVector LocalAnchor = FVector::ZeroVector;
        FVector RingBodyAnchor = FVector::ZeroVector;
        FVector RingRotorAnchor = FVector::ZeroVector;
        FVector TargetUp = FVector::UpVector;
        double InitialError = 0, Error = 0, BeforeEventError = -1;
        double PeakAfterEventError = 0, PeakAnchor = 0, PeakRingAnchor = 0;
        double PeakTorqueNm = 0, PeakPowerW = 0, EnergyJ = 0;
        double EventEnergyJ = -1, PeakAfterTorqueNm = 0, PeakAfterPowerW = 0;
        double PreviousYaw = 0, YawTravel = 0, PeakYawTorqueNm = 0;
        double RelativeRingAngle = 0, PeakRingTorqueNm = 0;
        double Module1EnergyJ = 0, Module2EnergyJ = 0;
        double LastTorqueNm = 0, LastPowerW = 0, LastRequestedNm = 0;
        double LastSupplyW = 0, LastHealth = 1, MaxBudgetOverW = 0, MaxTorqueOverNm = 0;
        int32 SaturatedSamples = 0, AfterSamples = 0, Samples = 0;
        bool bEvent = false, bValid = false, bFinite = true;
    };
    TArray<FTrial> Trials;
    UPROPERTY() TArray<TObjectPtr<UActorComponent>> OwnedComponents;
    UPROPERTY() TObjectPtr<UPhysicalMaterial> AwakeMaterial;
    UBoxComponent* Box(const FVector& P, const FVector& Extent, const FQuat& Q, bool bDynamic, bool bGravity, float Mass);
    UPhysicsConstraintComponent* Joint(UBoxComponent* A, UBoxComponent* B, const FVector& P, const FQuat& Q, bool bRing);
    void Setup(int32 I);
    void Measure(FTrial& T);
    void ApplyControl(int32 I, FTrial& T, double Dt);
    void Report();
    double Elapsed = 0;
    int32 NextSample = 1;
};

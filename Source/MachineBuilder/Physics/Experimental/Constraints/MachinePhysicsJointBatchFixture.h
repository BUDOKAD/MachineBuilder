#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsJointBatchFixture.generated.h"

class UBoxComponent;
class UPhysicsConstraintComponent;

UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsJointBatchFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsJointBatchFixture();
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
        FVector Origin = FVector::ZeroVector;
        bool bValid = false;
        double PreviousAngle = 0, Travel = 0, PeakAngle = 0;
        double PeakAnchor = 0, PeakAxisError = 0, FinalSpeed = 0;
        double PeakTrackingError = 0, PeakTorque = 0, InitialSpeed = 0;
        double MaxRelativeAngle = 0;
        int32 Samples = 0;
        bool bPowerCut = false;
    };
    TArray<FTrial> Trials;
    UPROPERTY()
    TArray<TObjectPtr<UActorComponent>> OwnedComponents;
    UBoxComponent* Box(const FVector& Location, const FVector& Extent, bool bDynamic);
    void Setup(int32 Index, const TCHAR* ID);
    double Elapsed = 0;
};

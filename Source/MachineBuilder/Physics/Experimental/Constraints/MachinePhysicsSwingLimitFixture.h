#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsSwingLimitFixture.generated.h"
class UBoxComponent;
class UPhysicsConstraintComponent;
class UPhysicalMaterial;
UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsSwingLimitFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsSwingLimitFixture();
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    struct FTrial
    {
        UBoxComponent* Body = nullptr;
        UPhysicsConstraintComponent* Joint = nullptr;
        FVector Origin = FVector::ZeroVector;
        double PeakSwing = 0, PeakTwist = 0, PeakOffset = 0;
        double PeakNative1 = 0, PeakNative2 = 0, PeakNativeTwist = 0;
        double PeakSwingTime = 0;
        bool bValid = false;
        bool bFinite = true;
    };
    TArray<FTrial> Trials;
    UPROPERTY() TArray<TObjectPtr<UActorComponent>> OwnedComponents;
    UPROPERTY() TObjectPtr<UPhysicalMaterial> AwakeMaterial;
    UBoxComponent* Box(const FVector& P, bool bDynamic);
    double Elapsed = 0;
};

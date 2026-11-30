#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsLowTorqueFixture.generated.h"
class UBoxComponent;
class UPhysicsConstraintComponent;
class UPhysicalMaterial;
UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsLowTorqueFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsLowTorqueFixture();
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    struct FTrial
    {
        UBoxComponent* Rotor = nullptr;
        UPhysicsConstraintComponent* Joint = nullptr;
        double Torque = 30000, Inertia = 0, StartSpeed = 0, LastSpeed = 0;
        double Peak = 0, EndDriveSpeed = 0, Expected = 0, DrivenTime = 0;
        double AnchorError = 0, AxisError = 0, LastAngle = 0, Travel = 0;
        int32 Samples = 0, Sleeping = 0;
        bool bValid = false;
        FVector Pivot = FVector::ZeroVector;
    };
    TArray<FTrial> Trials;
    UPROPERTY() TArray<TObjectPtr<UActorComponent>> OwnedComponents;
    UPROPERTY() TObjectPtr<UPhysicalMaterial> AwakeMaterial;
    UBoxComponent* Box(const FVector& Location, const FVector& Extent, bool bDynamic, bool bCustom);
    double Elapsed = 0, NextReport = 1;
    bool bCut = false;
};

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsConstrainedFixture.generated.h"

class UBoxComponent;
class UPhysicsConstraintComponent;

UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsConstrainedFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsConstrainedFixture();
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    UPROPERTY(VisibleAnywhere, Category="Physics Lab")
    TObjectPtr<UBoxComponent> Floor;
    UPROPERTY(VisibleAnywhere, Category="Physics Lab")
    TArray<TObjectPtr<UBoxComponent>> Bodies;
    UPROPERTY()
    TArray<TObjectPtr<UPhysicsConstraintComponent>> Joints;
    TArray<FVector> InitialOffsets;
    TArray<FVector> RestSamples;
    double PeakOffsetError = 0.0;
    double PeakAngleError = 0.0;
    float Elapsed = 0.0f;
    bool bSampled = false;
};

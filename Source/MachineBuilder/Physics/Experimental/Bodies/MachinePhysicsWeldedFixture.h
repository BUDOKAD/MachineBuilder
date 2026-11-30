#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsWeldedFixture.generated.h"

class UBoxComponent;

UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsWeldedFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsWeldedFixture();
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    UPROPERTY(VisibleAnywhere, Category="Physics Lab")
    TObjectPtr<UBoxComponent> Floor;
    UPROPERTY(VisibleAnywhere, Category="Physics Lab")
    TArray<TObjectPtr<UBoxComponent>> Bodies;
    TArray<FVector> InitialOffsets;
    TArray<FVector> RestSamples;
    double PeakOffsetError = 0.0;
    double PeakAngleError = 0.0;
    float Elapsed = 0.0f;
    bool bSampled = false;
};

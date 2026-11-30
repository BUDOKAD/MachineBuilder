#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsIndependentFixture.generated.h"

class UBoxComponent;

UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsIndependentFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsIndependentFixture();
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    UPROPERTY(VisibleAnywhere, Category="Physics Lab")
    TObjectPtr<UBoxComponent> Floor;
    UPROPERTY(VisibleAnywhere, Category="Physics Lab")
    TArray<TObjectPtr<UBoxComponent>> Bodies;
    TArray<FVector> RestSamples;
    float Elapsed = 0.0f;
    bool bSampled = false;
};

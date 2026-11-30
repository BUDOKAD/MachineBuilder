#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsMassBatchFixture.generated.h"

class UBoxComponent;

UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsMassBatchFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsMassBatchFixture();
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    struct FTrial
    {
        FString ID;
        TArray<UBoxComponent*> Parts;
        TArray<double> Masses;
        TArray<FVector> Extents;
        TArray<FVector> Offsets;
        bool bValid = true;
    };
    TArray<FTrial> Trials;
    UPROPERTY()
    TArray<TObjectPtr<UActorComponent>> OwnedComponents;
    void Setup(const TCHAR* ID, const TArray<double>& Masses, const TArray<FVector>& Extents, const TArray<FVector>& Offsets);
    bool Evaluate(const FTrial& Trial);
    float Elapsed = 0.0f;
};

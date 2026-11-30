#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsCollisionBatchFixture.generated.h"

class UBoxComponent;

UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsCollisionBatchFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsCollisionBatchFixture();
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    struct FTrial
    {
        FString ID;
        FVector Origin;
        FQuat Rotation = FQuat::Identity;
        TArray<UBoxComponent*> Parts;
        TArray<FGuid> IDs;
        bool bValid = true;
    };
    TArray<FTrial> Trials;
    UPROPERTY()
    TArray<TObjectPtr<UActorComponent>> OwnedComponents;
    void Setup(const TCHAR* ID, bool bWeld, double Yaw, const TArray<FVector>& Offsets);
    bool Probe(const FTrial& T, const FVector& LocalStart, const FVector& LocalEnd, int32 Expected, int32& NativeCorrect, int32& NativeTotal);
    float Elapsed = 0.0f;
};

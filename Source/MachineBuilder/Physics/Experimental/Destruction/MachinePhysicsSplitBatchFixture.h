#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsSplitBatchFixture.generated.h"

class UBoxComponent;
class UPhysicalMaterial;

// Laboratory fixture only: logical state is independent of component lifetime.
UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsSplitBatchFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsSplitBatchFixture();
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    struct FPart
    {
        UBoxComponent* Box = nullptr;
        FGuid ID;
        FGuid HitID;
        float Mass = 10.0f;
        int32 Health = 100;
        FVector LocalHit = FVector(0,0,25);
        FTransform Before;
    };
    struct FTrial
    {
        TArray<FPart> Parts;
        TArray<int32> Roots;
        FVector OldCOM = FVector::ZeroVector;
        FVector OldV = FVector::ZeroVector;
        FVector OldW = FVector::ZeroVector;
        double MassError = 0, PositionError = 0, AngleError = 0;
        double VelocityError = 0, AngularError = 0, MomentumError = 0;
        bool bSetup = false, bSplit = false, bState = false, bGroups = false;
        bool bMeasured = false;
        int32 PreHits = 0, PostHits = 0;
    };
    TArray<FTrial> Trials;
    UPROPERTY() TArray<TObjectPtr<UActorComponent>> OwnedComponents;
    UPROPERTY() TObjectPtr<UPhysicalMaterial> AwakeMaterial;
    UBoxComponent* MakeBox(const FTransform& Pose, float Mass);
    bool Weld(FTrial& T, const TArray<int32>& Roots);
    bool CheckGroups(const FTrial& T) const;
    int32 TraceParts(const FTrial& T) const;
    void Setup(int32 I);
    void Split(int32 I);
    void MeasureSplit(FTrial& T);
    void Report();
    double Elapsed = 0;
    bool bStarted = false, bSampled = false;
};

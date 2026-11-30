#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsPerformanceFixture.generated.h"
class UBoxComponent;
class UPhysicalMaterial;
UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsPerformanceFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsPerformanceFixture();
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(EditAnywhere, Category="Physics Lab", meta=(ClampMin="1",ClampMax="15")) int32 ExperimentGroup=1;
protected:
    virtual void BeginPlay() override;
private:
    UPROPERTY() TArray<TObjectPtr<UActorComponent>> OwnedComponents;
    UPROPERTY() TObjectPtr<UPhysicalMaterial> SurfaceMaterial;
    TArray<UBoxComponent*> Parts;
    TArray<UBoxComponent*> Roots;
    TArray<double> FrameMs;
    int32 PartTotal=0, Mode=0, JointTotal=0;
    double Elapsed=0, LastWall=0, SetupMs=0, AwakeSum=0, PeakGeometry=0;
    int32 AwakeSamples=0;
    bool bSetup=false;
    UBoxComponent* MakeBox(const FVector& Position,const FVector& Extent,bool bDynamic);
    void Report();
};

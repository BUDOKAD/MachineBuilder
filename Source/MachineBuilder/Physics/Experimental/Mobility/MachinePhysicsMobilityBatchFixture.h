#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsMobilityBatchFixture.generated.h"

class UBoxComponent;
class USphereComponent;
class UPhysicalMaterial;
class UPhysicsConstraintComponent;
class UPrimitiveComponent;

// Laboratory fixture: physical wheel proxies and a separate spring/damper rig.
UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsMobilityBatchFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsMobilityBatchFixture();
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    struct FTrial
    {
        UBoxComponent* Body = nullptr;
        UBoxComponent* Floor = nullptr;
        UBoxComponent* Support = nullptr;
        UPhysicsConstraintComponent* Slider = nullptr;
        TArray<USphereComponent*> Wheels;
        TArray<UPhysicsConstraintComponent*> Joints;
        TArray<FVector> Axles;
        FVector Start = FVector::ZeroVector;
        double DriveDistance = 0, DriveSpeed = 0, DriveSlip = 0;
        double PeakSlip = 0, PeakAnchor = 0, PeakTilt = 0, PeakSide = 0;
        double MinHeight = 1e9, PeakWheelRate = 0, PeakTorque = 0;
        double BeforeImpulseSag = 0, PeakAfterDeviation = 0;
        double PeakForce = 0;
        bool bSetup = false, bDriveSampled = false, bImpulse = false;
    };
    TArray<FTrial> Trials;
    UPROPERTY() TArray<TObjectPtr<UActorComponent>> OwnedComponents;
    UPROPERTY() TObjectPtr<UPhysicalMaterial> HighFriction;
    UPROPERTY() TObjectPtr<UPhysicalMaterial> LowFriction;
    UPhysicalMaterial* MakeMaterial(float Friction);
    UBoxComponent* MakeBox(const FVector& Position,const FVector& Extent,float Mass,UPhysicalMaterial* Material,bool bCollision);
    USphereComponent* MakeWheel(const FVector& Position,UPhysicalMaterial* Material);
    void InitBody(UPrimitiveComponent* C,const FVector& Position,float Mass,UPhysicalMaterial* Material,bool bCollision);
    UPhysicsConstraintComponent* MakeJoint(UPrimitiveComponent* A,UPrimitiveComponent* B,const FVector& Position,const FVector& Axis,bool bSlider);
    void Setup(int32 I);
    void UpdateWheel(FTrial& T,int32 I);
    void UpdateSpring(FTrial& T,int32 I);
    void Report();
    double Elapsed = 0, NextSample = 1;
};

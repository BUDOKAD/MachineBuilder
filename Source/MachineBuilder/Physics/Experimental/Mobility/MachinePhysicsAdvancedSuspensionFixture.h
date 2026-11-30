#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsAdvancedSuspensionFixture.generated.h"
class UBoxComponent;
class USphereComponent;
class UPhysicalMaterial;
class UPhysicsConstraintComponent;
class UPrimitiveComponent;
UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsAdvancedSuspensionFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsAdvancedSuspensionFixture();
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    struct FTrial
    {
        UBoxComponent* Body=nullptr;
        UBoxComponent* Floor=nullptr;
        UBoxComponent* Support=nullptr;
        UBoxComponent* Arm=nullptr;
        UPhysicsConstraintComponent* Slider=nullptr;
        TArray<USphereComponent*> Wheels;
        TArray<UPhysicsConstraintComponent*> Joints;
        TArray<FVector> Axles;
        TArray<double> Radii;
        FVector Start=FVector::ZeroVector;
        double Mass=20, K=4000, D=500, Travel=100, Target=0;
        double PeakSag=0, PeakForce=0, PeakTilt=0, PeakAnchor=0, PeakTorque=0, PeakSide=0;
        double Before=0, AfterPeak=0, Energy=0, PeakPower=0;
        bool bSetup=false, bEvent=false;
    };
    TArray<FTrial> Trials;
    UPROPERTY() TArray<TObjectPtr<UActorComponent>> OwnedComponents;
    UPROPERTY() TObjectPtr<UPhysicalMaterial> Material;
    UPhysicalMaterial* MakeMaterial(float Friction);
    UBoxComponent* MakeBox(const FVector& Position,const FVector& Extent,float Mass,UPhysicalMaterial* InMaterial,bool bCollision);
    void InitBody(UPrimitiveComponent* C,const FVector& Position,float Mass,UPhysicalMaterial* InMaterial,bool bCollision);
    UPhysicsConstraintComponent* MakeJoint(UPrimitiveComponent* A,UPrimitiveComponent* B,const FVector& Position,const FVector& Axis,bool bSlider);
    void Setup(int32 I);
    void Update(FTrial& T,int32 I,float Dt);
    void Report();
    double Elapsed=0, NextSample=1;
};

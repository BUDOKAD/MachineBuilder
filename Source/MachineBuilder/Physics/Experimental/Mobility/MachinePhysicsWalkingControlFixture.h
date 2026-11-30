#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsWalkingControlFixture.generated.h"
class UBoxComponent;
class USphereComponent;
class UPrimitiveComponent;
class UPhysicalMaterial;
class UPhysicsConstraintComponent;
UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsWalkingControlFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsWalkingControlFixture();
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(EditAnywhere, Category="Physics Lab", meta=(ClampMin="1",ClampMax="10")) int32 ExperimentGroup=1;
protected:
    virtual void BeginPlay() override;
private:
    struct FLeg
    {
        UBoxComponent* Upper=nullptr;
        UBoxComponent* Lower=nullptr;
        USphereComponent* Foot=nullptr;
        FVector HipLocal=FVector::ZeroVector;
        int32 Phase=0;
        double PeakError=0, PeakTorque=0, Impulse=0, PeakImpulse=0;
        int32 Hits=0;
    };
    UPROPERTY() TArray<TObjectPtr<UActorComponent>> OwnedComponents;
    UPROPERTY() TObjectPtr<UPhysicalMaterial> SurfaceMaterial;
    UBoxComponent* Floor=nullptr;
    UBoxComponent* Body=nullptr;
    TArray<FLeg> Legs;
    FVector Start=FVector::ZeroVector;
    int32 TrialId=1;
    double ControlTime=0, PeakControlDt=0;
    int32 SlowFrames=0;
    double Elapsed=0, NextSample=1, PeakDt=0, PeakTilt=0, PeakAnchor=0, PeakSpeed=0, PeakASM=0, ASMEnergy=0, InitialHeight=0, PeakHeight=0;
    bool bStopped=false, bNumeric=false, bSetup=false;
    UBoxComponent* MakeBox(const FVector& Pos,const FVector& Extent,const FQuat& Rot,float Mass,bool bContact);
    void InitBody(UPrimitiveComponent* C,const FVector& Pos,const FQuat& Rot,float Mass,bool bContact);
    UPhysicsConstraintComponent* MakeJoint(UPrimitiveComponent* A,UPrimitiveComponent* B,const FVector& Pos,const FVector& Axis,bool bFixed);
    double Drive(UPrimitiveComponent* A,UPrimitiveComponent* B,double Desired,double& Error);
    void Report();
    UFUNCTION() void OnFootHit(UPrimitiveComponent* HitComponent,AActor* OtherActor,UPrimitiveComponent* OtherComp,FVector NormalImpulse,const FHitResult& Hit);
};

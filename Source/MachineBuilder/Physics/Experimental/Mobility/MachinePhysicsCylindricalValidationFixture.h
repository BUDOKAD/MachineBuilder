#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsCylindricalValidationFixture.generated.h"
class UBoxComponent;
class UProceduralMeshComponent;
class USphereComponent;
class UPhysicalMaterial;
class UPhysicsConstraintComponent;
class UPrimitiveComponent;
UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsCylindricalValidationFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsCylindricalValidationFixture();
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(EditAnywhere, Category="Physics Lab", meta=(ClampMin="1",ClampMax="7")) int32 ExperimentGroup=1;
protected:
    virtual void BeginPlay() override;
private:
    struct FCorner
    {
        UBoxComponent* Hub=nullptr;
        UPrimitiveComponent* Wheel=nullptr;
        UPhysicsConstraintComponent* Slider=nullptr;
        UPhysicsConstraintComponent* Axle=nullptr;
        FVector Local=FVector::ZeroVector;
        FVector ContactPoint=FVector::ZeroVector, ContactNormal=FVector::ZeroVector;
        double PeakContactImpulse=0, PeakSideSlip=0, PeakLongSlip=0;
        int32 ContactHits=0;
        FVector SliderAxis=FVector::UpVector;
        double Radius=35, Rest=0, Inertia=0;
        double Spring=8000, Damper=800, MotorNm=150, LoadKg=25;
    };
    struct FTrial
    {
        int32 Id=0;
        UPrimitiveComponent* Support=nullptr;
        UBoxComponent* SupportHub=nullptr;
        UPhysicsConstraintComponent* SupportAxle=nullptr;
        UPhysicsConstraintComponent* SupportSlider=nullptr;
        double PeakSupportImpulse=0, PeakAccel=0, MinForward=0, PeakForward=0, LastForward=0, BrakeStartSpeed=0;
        bool bSupportContact=false, bNumericFault=false, bEnvelopeStop=false;
        UPrimitiveComponent* Rotor=nullptr;
        FVector RotorBefore=FVector::ZeroVector;
        UBoxComponent* Body=nullptr;
        FCorner Corners[4];
        FVector Start=FVector::ZeroVector;
        double PeakPitch=0, PeakRoll=0, PeakYaw=0;
        double PeakTilt=0, PeakTravel=0, PeakAnchor=0, Energy=0, PeakPower=0;
        double PeakASM=0, PeakActive=0, AfterActive=0, AfterASM=0, EventEnergy=0;
        double BeforeTilt=0, FinalWindowTilt=0, PeakHeightDelta=0, PeakBudgetOver=0;
        double PeakSliderSide=0, PeakSpeed=0, PeakHubSpeed=0, PeakRelativeSpeed=0, PeakSpringN=0, PeakDamperN=0, PeakDriveNm=0, PeakDt=0, StopTime=-1;
        double PeakDriveDt=0, PeakNativeLimitNm=0, PeakSpinError=0;
        int32 Samples=0;
        bool bStopped=false;
        bool bSetup=false, bEvent=false;
    };
    TArray<FTrial> Trials;
    UPROPERTY() TArray<TObjectPtr<UActorComponent>> OwnedComponents;
    UPROPERTY() TObjectPtr<UPhysicalMaterial> Material;
    UPhysicalMaterial* MakeMaterial(float Friction);
    UBoxComponent* MakeBox(const FVector& Position,const FVector& Extent,float Mass,UPhysicalMaterial* InMaterial,bool bCollision);
    void InitBody(UPrimitiveComponent* C,const FVector& Position,float Mass,UPhysicalMaterial* InMaterial,bool bCollision);
    UPhysicsConstraintComponent* MakeJoint(UPrimitiveComponent* A,UPrimitiveComponent* B,const FVector& Position,const FVector& Axis,bool bSlider);
    UPrimitiveComponent* MakeWheel(int32 Profile,double Radius,double WidthScale=1.0);
    UFUNCTION() void OnWheelHit(UPrimitiveComponent* HitComponent,AActor* OtherActor,UPrimitiveComponent* OtherComp,FVector NormalImpulse,const FHitResult& Hit);
    void Setup(int32 I);
    void Update(FTrial& T,int32 I,float Dt);
    void Report();
    double Elapsed=0, NextSample=1;
};

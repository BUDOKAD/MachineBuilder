#include "Physics/Experimental/Constraints/MachinePhysicsLinearBallDiagnosticFixture.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

namespace
{
    const TCHAR* D31Names[] = {TEXT("PRISM-001"),TEXT("PRISM-002"),TEXT("PRISM-003"),TEXT("PRISM-004"),TEXT("PRISM-005"),TEXT("PRISM-006"),TEXT("BALL-001"),TEXT("BALL-002"),TEXT("BALL-003"),TEXT("BALL-004"),TEXT("LEG-001"),TEXT("LEG-002")};
    double D31Angle(const FQuat& Q) { return FMath::RadiansToDegrees(2.0*FMath::Acos(FMath::Clamp(FMath::Abs(Q.W),0.0,1.0))); }
}
AMachinePhysicsLinearBallDiagnosticFixture::AMachinePhysicsLinearBallDiagnosticFixture()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
UBoxComponent* AMachinePhysicsLinearBallDiagnosticFixture::Box(const FVector& P, bool bDynamic, bool bGravity)
{
    UBoxComponent* C = NewObject<UBoxComponent>(this);
    AddInstanceComponent(C); OwnedComponents.Add(C);
    C->SetMobility(EComponentMobility::Movable);
    C->InitBoxExtent(FVector(25)); C->SetWorldLocation(P);
    C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    C->SetCollisionObjectType(ECC_PhysicsBody);
    C->SetCollisionResponseToAllChannels(ECR_Ignore);
    C->SetEnableGravity(bGravity); C->SetLinearDamping(0); C->SetAngularDamping(0);
    if (bDynamic) C->SetPhysMaterialOverride(AwakeMaterial);
    C->RegisterComponent(); C->SetSimulatePhysics(bDynamic);
    if (bDynamic) C->SetMassOverrideInKg(NAME_None,10,true);
    return C;
}
UPhysicsConstraintComponent* AMachinePhysicsLinearBallDiagnosticFixture::Joint(UBoxComponent* A,UBoxComponent* B,const FVector& P,int32 Kind,bool bLimited)
{
    UPhysicsConstraintComponent* J=NewObject<UPhysicsConstraintComponent>(this);
    AddInstanceComponent(J); OwnedComponents.Add(J);
    J->SetWorldLocation(P);
    J->SetLinearYLimit(LCM_Locked,0); J->SetLinearZLimit(LCM_Locked,0);
    J->SetLinearXLimit(Kind==0?(bLimited?LCM_Limited:LCM_Free):LCM_Locked,50);
    const auto Angular=Kind==0?ACM_Locked:(bLimited?ACM_Limited:ACM_Free);
    J->SetAngularSwing1Limit(Angular,30); J->SetAngularSwing2Limit(Angular,30); J->SetAngularTwistLimit(Angular,30);
    if (bLimited)
    {
        J->ConstraintInstance.ProfileInstance.LinearLimit.bSoftConstraint = false;
        J->ConstraintInstance.ProfileInstance.ConeLimit.bSoftConstraint = false;
        J->ConstraintInstance.ProfileInstance.TwistLimit.bSoftConstraint = false;
    }
    J->SetDisableCollision(true); J->RegisterComponent(); J->SetConstrainedComponents(A,NAME_None,B,NAME_None);
    return J;
}
void AMachinePhysicsLinearBallDiagnosticFixture::BeginPlay()
{
    Super::BeginPlay();
    AwakeMaterial=NewObject<UPhysicalMaterial>(this);
    AwakeMaterial->SleepLinearVelocityThreshold=0; AwakeMaterial->SleepAngularVelocityThreshold=0; AwakeMaterial->SleepCounterThreshold=100000;
    for(int32 I=0;I<12;++I)
    {
        FTrial& T=Trials.AddDefaulted_GetRef();
        T.Origin=GetActorLocation()+FVector(0,I*1500.0,500);
        UBoxComponent* Base=Box(T.Origin-FVector(0,0,100),false);
        T.Body=Box(T.Origin,true,I==8);
        T.Joint=Joint(Base,T.Body,T.Origin,I<6||I>=10?0:1,I==1||I==7);
        T.bValid=T.Body->IsSimulatingPhysics() && FMath::Abs(T.Body->GetMass()-10)<0.1;
        if(I==2||I==4||I>=10)
        {
            T.Joint->SetLinearPositionDrive(true,false,false);
            T.Joint->SetLinearVelocityDrive(true,false,false);
            T.Joint->SetLinearDriveParams(1000,200,100000);
            T.Joint->SetLinearPositionTarget(FVector(-40,0,0));
        }
        if(I==3)
        {
            T.Joint->SetLinearVelocityDrive(true,false,false);
            T.Joint->SetLinearDriveParams(0,200,100000);
            T.Joint->SetLinearVelocityTarget(FVector(-20,0,0));
        }
        if(I==0||I==1) T.Body->SetPhysicsLinearVelocity(FVector(30,0,0));
        if(I==6||I==7) T.Body->SetPhysicsAngularVelocityInDegrees(FVector(50,30,0));
        if(I==9)
        {
            T.Joint->SetAngularDriveMode(EAngularDriveMode::SLERP);
            T.Joint->SetOrientationDriveSLERP(true); T.Joint->SetAngularVelocityDriveSLERP(true);
            T.Joint->SetAngularDriveParams(100000,20000,1000000);
            T.Joint->SetAngularOrientationTarget(FRotator(20,0,25).Quaternion().Inverse().Rotator());
        }
        if(I>=10)
        {
            T.Foot=Box(T.Origin+FVector(0,0,-70),true);
            T.FootAnchor=FVector(0,0,-35);
            UPhysicsConstraintComponent* F=Joint(T.Body,T.Foot,T.Origin+T.FootAnchor,1,false);
            if(I==11)
            {
                F->SetAngularDriveMode(EAngularDriveMode::SLERP);
                F->SetOrientationDriveSLERP(true); F->SetAngularVelocityDriveSLERP(true);
                F->SetAngularDriveParams(100000,20000,1000000);
                F->SetAngularOrientationTarget(FRotator(25,0,0).Quaternion().Inverse().Rotator());
            }
            else T.Foot->SetPhysicsAngularVelocityInDegrees(FVector(25,0,0));
            T.bValid &= T.Foot->IsSimulatingPhysics();
        }
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD31 %s START valid=%d mass=%.3f"),D31Names[I],T.bValid,T.Body->GetMass());
    }
}
void AMachinePhysicsLinearBallDiagnosticFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    int32 Passed=0;
    for(int32 I=0;I<Trials.Num();++I)
    {
        FTrial& T=Trials[I];
        const FVector P=T.Body->GetComponentLocation()-T.Origin;
        const FVector V=T.Body->GetPhysicsLinearVelocity();
        const FQuat Q=T.Body->GetComponentQuat();
        const double Angle=D31Angle(Q);
        const double Swing=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Q.RotateVector(FVector::ForwardVector).X,-1.0,1.0)));
        const double Twist=FMath::RadiansToDegrees(2.0*FMath::Atan2(FMath::Abs(Q.X),FMath::Abs(Q.W)));
        T.PeakSwing=FMath::Max(T.PeakSwing,Swing); T.PeakTwist=FMath::Max(T.PeakTwist,Twist);
        T.PeakX=FMath::Max(T.PeakX,FMath::Abs(P.X));
        T.PeakSide=FMath::Max(T.PeakSide,FVector(0,P.Y,P.Z).Size());
        T.PeakAngle=FMath::Max(T.PeakAngle,Angle);
        T.PeakSpeed=FMath::Max(T.PeakSpeed,FMath::Abs(V.X));
        const FVector Up=Q.RotateVector(FVector::UpVector);
        T.PeakY=FMath::Max(T.PeakY,FMath::Abs(Up.Y)); T.PeakZ=FMath::Max(T.PeakZ,FMath::Abs(Up.X));
        if(I==4) T.Body->AddForce(FVector(-10000,0,0));
        if(I==5) T.Body->AddForce(FVector(100,0,0));
        if(T.Foot)
        {
            const FVector A=T.Body->GetComponentTransform().TransformPosition(T.FootAnchor);
            const FVector B=T.Foot->GetComponentTransform().TransformPosition(-T.FootAnchor);
            T.PeakAnchor=FMath::Max(T.PeakAnchor,FVector::Dist(A,B));
            T.PeakRotation=FMath::Max(T.PeakRotation,D31Angle(T.Body->GetComponentQuat().Inverse()*T.Foot->GetComponentQuat()));
        }
        if(Elapsed>=4.0)
        {
            bool bPass=T.bValid && !P.ContainsNaN() && !V.ContainsNaN() && FMath::IsFinite(Angle);
            if(I<6||I>=10) bPass &= T.PeakSide<=3 && T.PeakAngle<=3;
            else bPass &= T.PeakX<=3 && T.PeakSide<=3;
            const double TargetError=D31Angle(FRotator(20,0,25).Quaternion().Inverse()*Q);
            double FootError=0;
            if(T.Foot) FootError=D31Angle(FRotator(25,0,0).Quaternion().Inverse()*(Q.Inverse()*T.Foot->GetComponentQuat()));
            switch(I)
            {
                case 0: bPass &= P.X>=100 && P.X<=140; break;
                case 1: bPass &= T.PeakX<=53 && T.PeakX>=45; break;
                case 2: bPass &= FMath::Abs(P.X-40)<=3; break;
                case 3: bPass &= FMath::Abs(V.X-20)<=3; break;
                case 4: bPass &= FMath::Abs(P.X-40)<=15; break;
                case 5: bPass &= P.X>=50 && P.X<=100 && V.X>=30; break;
                case 6: bPass &= T.PeakY>0.2 && T.PeakZ>0.2; break;
                case 7: bPass &= T.PeakAngle>=20 && T.PeakSwing<=33 && T.PeakTwist<=33; break;
                case 8: bPass &= T.PeakSide<=3; break;
                case 9: bPass &= TargetError<=5; break;
                case 10: bPass &= FMath::Abs(P.X-40)<=5 && T.PeakAnchor<=3 && T.PeakRotation>=20; break;
                case 11: bPass &= FMath::Abs(P.X-40)<=5 && T.PeakAnchor<=3 && FootError<=5; break;
            }
            Passed+=bPass?1:0;
            UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD31 %s RESULT: %s x=%.3f vx=%.3f peakX=%.3f side=%.3f peakAngle=%.3f angle=%.3f targetError=%.3f footError=%.3f footAnchor=%.3f footTravel=%.3f upY=%.3f upX=%.3f peakSwing=%.3f peakTwist=%.3f"),D31Names[I],bPass?TEXT("PASS"):TEXT("FAIL"),P.X,V.X,T.PeakX,T.PeakSide,T.PeakAngle,Angle,TargetError,FootError,T.PeakAnchor,T.PeakRotation,T.PeakY,T.PeakZ,T.PeakSwing,T.PeakTwist);
        }
    }
    if(Elapsed>=4.0)
    {
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab BATCHD31 SUMMARY: passed=%d/12 t=%.3f"),Passed,Elapsed);
        SetActorTickEnabled(false);
    }
    Elapsed+=DeltaSeconds;
}

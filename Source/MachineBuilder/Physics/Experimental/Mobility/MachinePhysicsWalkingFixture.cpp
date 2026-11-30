#include "Physics/Experimental/Mobility/MachinePhysicsWalkingFixture.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "DrawDebugHelpers.h"
namespace
{
    constexpr double LinkLength=55.0;
    constexpr double FootRadius=12.0;
    constexpr double MotorLimit=1800000.0; // 180 Nm, kg cm^2/s^2
    FVector LegVector(double Angle) { return FVector(-FMath::Sin(Angle)*LinkLength,0,-FMath::Cos(Angle)*LinkLength); }
    double AngleOf(const FVector& V) { return FMath::Atan2(-V.X,-V.Z); }
}
AMachinePhysicsWalkingFixture::AMachinePhysicsWalkingFixture()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PrePhysics;
}
void AMachinePhysicsWalkingFixture::InitBody(UPrimitiveComponent* C,const FVector& Pos,const FQuat& Rot,float Mass,bool bContact)
{
    AddInstanceComponent(C); OwnedComponents.Add(C);
    C->SetMobility(EComponentMobility::Movable);
    C->SetWorldLocationAndRotation(Pos,Rot);
    C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    C->SetCollisionObjectType(Mass>0?ECC_PhysicsBody:ECC_WorldStatic);
    C->SetCollisionResponseToAllChannels(ECR_Ignore);
    if(bContact) C->SetCollisionResponseToChannel(Mass>0?ECC_WorldStatic:ECC_PhysicsBody,ECR_Block);
    C->SetPhysMaterialOverride(SurfaceMaterial);
    C->SetEnableGravity(Mass>0); C->SetLinearDamping(0.05); C->SetAngularDamping(0.05);
    C->RegisterComponent();
    if(Mass>0) { C->SetSimulatePhysics(true); C->SetMassOverrideInKg(NAME_None,Mass,true); }
}
UBoxComponent* AMachinePhysicsWalkingFixture::MakeBox(const FVector& Pos,const FVector& Extent,const FQuat& Rot,float Mass,bool bContact)
{
    UBoxComponent* C=NewObject<UBoxComponent>(this); C->InitBoxExtent(Extent); InitBody(C,Pos,Rot,Mass,bContact); return C;
}
UPhysicsConstraintComponent* AMachinePhysicsWalkingFixture::MakeJoint(UPrimitiveComponent* A,UPrimitiveComponent* B,const FVector& Pos,const FVector& Axis,bool bFixed)
{
    UPhysicsConstraintComponent* J=NewObject<UPhysicsConstraintComponent>(this); AddInstanceComponent(J); OwnedComponents.Add(J);
    J->SetWorldLocationAndRotation(Pos,FRotationMatrix::MakeFromX(Axis).Rotator());
    J->SetLinearXLimit(LCM_Locked,0); J->SetLinearYLimit(LCM_Locked,0); J->SetLinearZLimit(LCM_Locked,0);
    J->SetAngularSwing1Limit(ACM_Locked,0); J->SetAngularSwing2Limit(ACM_Locked,0); J->SetAngularTwistLimit(bFixed?ACM_Locked:ACM_Free,0);
    J->SetDisableCollision(true); J->RegisterComponent(); J->SetConstrainedComponents(A,NAME_None,B,NAME_None); return J;
}
void AMachinePhysicsWalkingFixture::BeginPlay()
{
    Super::BeginPlay(); TrialId=FMath::Clamp(ExperimentGroup,1,10);
    SurfaceMaterial=NewObject<UPhysicalMaterial>(this); SurfaceMaterial->Friction=1.2; SurfaceMaterial->StaticFriction=1.2; SurfaceMaterial->Restitution=0;
    SurfaceMaterial->SleepLinearVelocityThreshold=0; SurfaceMaterial->SleepAngularVelocityThreshold=0; SurfaceMaterial->SleepCounterThreshold=100000;
    const FVector Origin=GetActorLocation()+FVector(0,0,100);
    Floor=MakeBox(Origin-FVector(0,0,20),FVector(2500,1000,20),FQuat::Identity,0,true);
    const int32 LegTotal=TrialId==1?1:TrialId==5?6:(TrialId>=6&&TrialId<=9)?8:4;
    const double HipAngle=FMath::DegreesToRadians(35.0), KneeAngle=-2*HipAngle;
    const double Height=2*LinkLength*FMath::Cos(HipAngle)+FootRadius;
    Start=Origin+FVector(0,0,Height+(TrialId==1?35:1));
    Body=MakeBox(Start,FVector(95,65,12),FQuat::Identity,TrialId==1?0:TrialId==2?80:60,true);
    if(TrialId==7) Body->SetCenterOfMass(FVector(35,25,0));
    InitialHeight=Start.Z-Origin.Z; PeakHeight=InitialHeight;
    for(int32 I=0;I<LegTotal;++I)
    {
        FLeg& L=Legs.AddDefaulted_GetRef();
        const int32 Row=I/2; const int32 Rows=FMath::Max(2,LegTotal/2);
        L.HipLocal=FVector(FMath::Lerp(-80.0,80.0,double(Row)/double(Rows-1)),I%2?78:-78,0);
        L.Phase=(Row+I%2)%2;
        const FVector H=Start+L.HipLocal, K=H+LegVector(HipAngle), F=K+LegVector(HipAngle+KneeAngle);
        L.Upper=MakeBox((H+K)*0.5,FVector(6,6,LinkLength*0.5),FQuat(FVector::RightVector,HipAngle),3,false);
        L.Lower=MakeBox((K+F)*0.5,FVector(5,5,LinkLength*0.5),FQuat(FVector::RightVector,HipAngle+KneeAngle),2,false);
        L.Foot=NewObject<USphereComponent>(this); L.Foot->InitSphereRadius(FootRadius);
        InitBody(L.Foot,F,FQuat::Identity,1,true); L.Foot->SetNotifyRigidBodyCollision(true); L.Foot->OnComponentHit.AddDynamic(this,&AMachinePhysicsWalkingFixture::OnFootHit);
        MakeJoint(Body,L.Upper,H,FVector::RightVector,false); MakeJoint(L.Upper,L.Lower,K,FVector::RightVector,false); MakeJoint(L.Lower,L.Foot,F,FVector::RightVector,true);
    }
    bSetup=Body&&Floor&&Legs.Num()==LegTotal;
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1B1 WALK-%03d START setup=%d legs=%d chassisKg=%.1f motorLimitNm=180"),TrialId,bSetup,Legs.Num(),TrialId==1?0.0:TrialId==2?80.0:60.0);
}
void AMachinePhysicsWalkingFixture::OnFootHit(UPrimitiveComponent* HitComponent,AActor* OtherActor,UPrimitiveComponent* OtherComp,FVector NormalImpulse,const FHitResult& Hit)
{
    if(OtherComp!=Floor) return;
    for(FLeg& L:Legs) if(L.Foot==HitComponent) { const double J=FMath::Abs(NormalImpulse.Z)*0.01; L.Hits++; L.Impulse+=J; L.PeakImpulse=FMath::Max(L.PeakImpulse,J); break; }
}
double AMachinePhysicsWalkingFixture::Drive(UPrimitiveComponent* A,UPrimitiveComponent* B,double Desired,double& Error)
{
    const FVector Down=A->GetComponentQuat().UnrotateVector(-B->GetUpVector());
    const double Actual=AngleOf(Down);
    const FVector Axis=A->GetRightVector();
    const double Rate=FVector::DotProduct(B->GetPhysicsAngularVelocityInRadians()-A->GetPhysicsAngularVelocityInRadians(),Axis);
    const double E=FMath::UnwindRadians(Desired-Actual); Error=FMath::Abs(FMath::RadiansToDegrees(E));
    const double Torque=FMath::Clamp(2000000.0*E-180000.0*Rate,-MotorLimit,MotorLimit);
    B->AddTorqueInRadians(Axis*Torque,NAME_None,false);
    if(A->IsSimulatingPhysics()) A->AddTorqueInRadians(-Axis*Torque,NAME_None,false);
    return FMath::Abs(Torque)*0.0001;
}
void AMachinePhysicsWalkingFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds); if(!bSetup) { Report(); SetActorTickEnabled(false); return; }
    Elapsed+=DeltaSeconds; PeakDt=FMath::Max(PeakDt,double(DeltaSeconds));
    const FVector Pos=Body->GetComponentLocation();
    const double Tilt=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Body->GetUpVector().Z,-1.0,1.0)));
    PeakTilt=FMath::Max(PeakTilt,Tilt); PeakHeight=FMath::Max(PeakHeight,Pos.Z-(Start.Z-InitialHeight));
    PeakSpeed=FMath::Max(PeakSpeed,Body->GetPhysicsLinearVelocity().Size());
    if(Pos.ContainsNaN()||!FMath::IsFinite(Tilt)||!FMath::IsFinite(PeakSpeed)) { bNumeric=true; bStopped=true; }
    if(Tilt>70||PeakSpeed>1500||Pos.Z<Start.Z-150) bStopped=true;
    for(int32 I=0;I<Legs.Num()&&!bStopped;++I)
    {
        FLeg& L=Legs[I];
        const FVector Hip=Body->GetComponentTransform().TransformPosition(L.HipLocal);
        const FVector UpperTop=L.Upper->GetComponentLocation()+L.Upper->GetUpVector()*LinkLength*0.5;
        const FVector UpperBottom=L.Upper->GetComponentLocation()-L.Upper->GetUpVector()*LinkLength*0.5;
        const FVector LowerTop=L.Lower->GetComponentLocation()+L.Lower->GetUpVector()*LinkLength*0.5;
        const FVector LowerBottom=L.Lower->GetComponentLocation()-L.Lower->GetUpVector()*LinkLength*0.5;
        if(UpperTop.ContainsNaN()||LowerBottom.ContainsNaN()||L.Foot->GetComponentLocation().ContainsNaN()) { bNumeric=true; bStopped=true; break; }
        PeakAnchor=FMath::Max(PeakAnchor,FMath::Max3(FVector::Dist(Hip,UpperTop),FVector::Dist(UpperBottom,LowerTop),FVector::Dist(LowerBottom,L.Foot->GetComponentLocation())));
        if(PeakAnchor>15) { bStopped=true; break; }
        double X=0, Down=2*LinkLength*FMath::Cos(FMath::DegreesToRadians(35.0));
        if(TrialId==1) { X=20*FMath::Sin(Elapsed*2); Down-=12*FMath::Sin(Elapsed*2); }
        if(TrialId==2) Down+=10*FMath::Clamp((Elapsed-2)/3.0,0.0,1.0);
        if(TrialId>=4&&TrialId<=9&&Elapsed>2)
        {
            const double P=FMath::Fmod((Elapsed-2)*0.5+L.Phase*0.5,1.0);
            const double Blend=FMath::Clamp((Elapsed-2)/2.0,0.0,1.0);
            if(P<0.6) X=Blend*(18-36*P/0.6);
            else { const double S=(P-0.6)/0.4; X=Blend*(-18+36*S); Down-=Blend*18*FMath::Sin(PI*S); }
        }
        const double Knee=-2*FMath::Acos(FMath::Clamp(FMath::Sqrt(X*X+Down*Down)/(2*LinkLength),0.0,0.999));
        const double HipTarget=FMath::Atan2(-X,Down)-Knee*0.5;
        if(!(TrialId==9&&I==0&&Elapsed>5))
        {
            double E1=0,E2=0;
            const double T1=Drive(Body,L.Upper,HipTarget,E1), T2=Drive(L.Upper,L.Lower,Knee,E2);
            L.PeakError=FMath::Max(L.PeakError,FMath::Max(E1,E2)); L.PeakTorque=FMath::Max(L.PeakTorque,FMath::Max(T1,T2));
        }
        DrawDebugLine(GetWorld(),Hip,UpperBottom,FColor::Cyan,false,-1,0,3);
        DrawDebugLine(GetWorld(),LowerTop,LowerBottom,FColor::Orange,false,-1,0,3);
        DrawDebugSphere(GetWorld(),L.Foot->GetComponentLocation(),FootRadius,8,FColor::Green,false,-1);
    }
    if(TrialId==8&&!bStopped)
    {
        const FVector W=Body->GetPhysicsAngularVelocityInRadians();
        FVector T=FVector::CrossProduct(Body->GetUpVector(),FVector::UpVector)*3000000.0-FVector(W.X,W.Y,0)*400000.0;
        T=T.GetClampedToMaxSize(1500000.0); Body->AddTorqueInRadians(T,NAME_None,false);
        PeakASM=FMath::Max(PeakASM,T.Size()*0.0001); ASMEnergy+=FMath::Abs(FVector::DotProduct(T,W))*0.0001*DeltaSeconds;
    }
    DrawDebugBox(GetWorld(),Pos,FVector(95,65,12),Body->GetComponentQuat(),FColor::White,false,-1,0,2);
    if(Elapsed>=NextSample) { UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1B1 WALK-%03d SAMPLE t=%.3f delta=%s tilt=%.3f anchor=%.3f"),TrialId,Elapsed,*(Pos-Start).ToString(),Tilt,PeakAnchor); NextSample=Elapsed+1; }
    if(bStopped||Elapsed>=12) { Report(); SetActorTickEnabled(false); }
}
void AMachinePhysicsWalkingFixture::Report()
{
    const FVector Delta=Body?Body->GetComponentLocation()-Start:FVector::ZeroVector;
    int32 HitTotal=0, ContactLegs=0; double ImpulseTotal=0, ErrorMax=0;
    for(int32 I=0;I<Legs.Num();++I) { const FLeg& L=Legs[I]; HitTotal+=L.Hits; ContactLegs+=L.Hits>0?1:0; ImpulseTotal+=L.Impulse; ErrorMax=FMath::Max(ErrorMax,L.PeakError); UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1B1 WALK-%03d LEG j=%d hits=%d impulseNs=%.3f peakImpulseNs=%.3f peakErrorDeg=%.3f peakTorqueNm=%.3f"),TrialId,I,L.Hits,L.Impulse,L.PeakImpulse,L.PeakError,L.PeakTorque); }
    const bool Checks=bSetup&&!bNumeric&&PeakAnchor<5;
    bool Handling=Checks&&!bStopped;
    if(TrialId==1) Handling &= ErrorMax<35;
    else if(TrialId==2) Handling &= Delta.Z>3;
    else if(TrialId>=4&&TrialId<=9) Handling &= Delta.X>50&&FMath::Abs(Delta.Y)<100&&ContactLegs>=Legs.Num()-1;
    else Handling &= FMath::Abs(Delta.Z)<25&&ContactLegs==Legs.Num()&&PeakTilt<15;
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1B1 WALK-%03d RESULT physics=%s handling=%s setup=%d stopped=%d t=%.3f delta=%s peakTilt=%.3f peakAnchor=%.3f peakSpeed=%.3f peakDt=%.5f contacts=%d hits=%d impulseNs=%.3f peakHeight=%.3f asmNm=%.3f asmMechanicalJ=%.3f"),TrialId,!Checks?TEXT("CHECK_FAILED"):bStopped?TEXT("INCONCLUSIVE_STOP"):TEXT("CHECKS_PASS"),Handling?TEXT("PASS"):TEXT("FAIL"),bSetup,bStopped,Elapsed,*Delta.ToString(),PeakTilt,PeakAnchor,PeakSpeed,PeakDt,ContactLegs,HitTotal,ImpulseTotal,PeakHeight,PeakASM,ASMEnergy);
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1B1 SUMMARY group=%d setup=%d passed=%d/1"),TrialId,bSetup,Handling);
}

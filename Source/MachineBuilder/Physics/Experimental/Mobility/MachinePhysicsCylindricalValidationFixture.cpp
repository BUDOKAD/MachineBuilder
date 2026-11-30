#include "Physics/Experimental/Mobility/MachinePhysicsCylindricalValidationFixture.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "ProceduralMeshComponent.h"
#include "Components/SceneComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Math/RotationMatrix.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
namespace
{
    const TCHAR* Names[]={TEXT("CYL-001"),TEXT("CYL-002"),TEXT("CYL-003"),TEXT("CYL-004"),TEXT("CYL-005"),TEXT("CYL-006"),TEXT("CYL-007"),TEXT("CYL-008"),TEXT("CYL-009"),TEXT("CYL-010"),TEXT("CYL-011"),TEXT("CYL-012"),TEXT("CYL-013"),TEXT("CYL-014"),TEXT("CYL-015"),TEXT("CYL-016"),TEXT("CYL-017"),TEXT("CYL-018"),TEXT("CYL-019"),TEXT("CYL-020"),TEXT("CYL-021"),TEXT("CYL-022"),TEXT("CYL-023"),TEXT("CYL-024"),TEXT("CYL-025"),TEXT("CYL-026"),TEXT("CYL-027")};
    constexpr int32 GyroExperimentCount=UE_ARRAY_COUNT(Names);
    constexpr int32 Profiles[GyroExperimentCount]={1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1};
    constexpr int32 Gyros[GyroExperimentCount]={0,1};
    constexpr float Speeds[]={100,100,100,100,500,1000,100,100,100,100,100,100,500,500,500,500,500,500,500,500,500,500,500,500,100,100,100};
    constexpr float FrontWheelMass[GyroExperimentCount]={100,100,100,100,100,100,100,100,100,100,100,100,100,100,100,100,100,100,100,100,100,100,100,100,100,100,100};
    static_assert(UE_ARRAY_COUNT(Speeds)==GyroExperimentCount);
    constexpr double PowerBudget=1600.0;
    bool IsRotor(int32 I) { return false; }
    bool IsDriving(int32 I) { return true; }
    bool HasASM(int32 I) { return I==8 || I==22 || I==23; }
    bool NativeMotor(int32 I) { return true; }
    bool NativeSpring(int32 I) { return true; }
    bool Isolated(int32 I) { return true; }
    bool CapsuleWheel(int32 I) { return false; }
    bool Mixed(int32 I) { return true; }
    bool AdaptTorque(int32 I) { return false; }
    bool AdaptSpring(int32 I) { return I==10; }
    bool AdaptDamper(int32 I) { return I==11; }
    bool HasSupport(int32 I) { return I==17 || I==18 || I==19 || I==23; }
    double RampTime(int32 I) { return I==2||I==4||I==5?5.0:I==3?10.0:I==12||I==13||I==16||HasSupport(I)||I>=20&&I<=23?0.25:2.0; }

}
AMachinePhysicsCylindricalValidationFixture::AMachinePhysicsCylindricalValidationFixture()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
UPhysicalMaterial* AMachinePhysicsCylindricalValidationFixture::MakeMaterial(float Friction)
{
    UPhysicalMaterial* M=NewObject<UPhysicalMaterial>(this);
    M->Friction=Friction; M->StaticFriction=Friction; M->Restitution=0;
    M->SleepLinearVelocityThreshold=0; M->SleepAngularVelocityThreshold=0;
    M->SleepCounterThreshold=100000;
    return M;
}
void AMachinePhysicsCylindricalValidationFixture::InitBody(UPrimitiveComponent* C,const FVector& Position,float Mass,UPhysicalMaterial* InMaterial,bool bCollision)
{
    AddInstanceComponent(C); OwnedComponents.Add(C);
    C->SetMobility(EComponentMobility::Movable);
    C->SetWorldLocation(Position);
    C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    C->SetCollisionObjectType(Mass>0?ECC_PhysicsBody:ECC_WorldStatic);
    C->SetCollisionResponseToAllChannels(bCollision?ECR_Block:ECR_Ignore);
    C->SetPhysMaterialOverride(InMaterial);
    C->SetLinearDamping(0); C->SetAngularDamping(0);
    C->SetEnableGravity(Mass>0);
    C->RegisterComponent();
    if(Mass>0) { C->SetSimulatePhysics(true); C->SetMassOverrideInKg(NAME_None,Mass,true); }
}
UBoxComponent* AMachinePhysicsCylindricalValidationFixture::MakeBox(const FVector& Position,const FVector& Extent,float Mass,UPhysicalMaterial* InMaterial,bool bCollision)
{
    UBoxComponent* C=NewObject<UBoxComponent>(this); C->InitBoxExtent(Extent);
    InitBody(C,Position,Mass,InMaterial,bCollision); return C;
}
UPhysicsConstraintComponent* AMachinePhysicsCylindricalValidationFixture::MakeJoint(UPrimitiveComponent* A,UPrimitiveComponent* B,const FVector& Position,const FVector& Axis,bool bSlider)
{
    UPhysicsConstraintComponent* J=NewObject<UPhysicsConstraintComponent>(this);
    AddInstanceComponent(J); OwnedComponents.Add(J);
    J->SetWorldLocationAndRotation(Position,FRotationMatrix::MakeFromX(Axis).Rotator());
    J->SetLinearYLimit(LCM_Locked,0); J->SetLinearZLimit(LCM_Locked,0);
    J->SetLinearXLimit(bSlider?LCM_Free:LCM_Locked,0);
    J->SetAngularSwing1Limit(ACM_Locked,0); J->SetAngularSwing2Limit(ACM_Locked,0);
    J->SetAngularTwistLimit(bSlider?ACM_Locked:ACM_Free,0);
    J->SetDisableCollision(true); J->RegisterComponent(); J->SetConstrainedComponents(A,NAME_None,B,NAME_None);
    return J;
}
UPrimitiveComponent* AMachinePhysicsCylindricalValidationFixture::MakeWheel(int32 Profile,double Radius,double WidthScale)
{
    if(Profile==0)
    {
        USphereComponent* Shape=NewObject<USphereComponent>(this);
        Shape->InitSphereRadius(Radius); return Shape;
    }
    UProceduralMeshComponent* Shape=NewObject<UProceduralMeshComponent>(this);
    Shape->bUseComplexAsSimpleCollision=false;
    Shape->bUseAsyncCooking=false;
    TArray<FVector> Vertices; TArray<int32> Triangles;
    constexpr int32 Sides=48;
    const int32 Rings=Profile==1?2:17;
    const double HalfWidth=(Radius>100?30.0:10.0)*WidthScale;
    for(int32 J=0;J<Rings;++J)
    {
        const double U=2.0*J/(Rings-1)-1.0;
        const double RingRadius=Profile==1?Radius:Radius*FMath::Sqrt(FMath::Max(0.000001,1.0-U*U));
        for(int32 K=0;K<Sides;++K)
        {
            const double A=2.0*PI*K/Sides;
            Vertices.Add(FVector(RingRadius*FMath::Cos(A),HalfWidth*U,RingRadius*FMath::Sin(A)));
        }
    }
    for(int32 J=0;J<Rings-1;++J) for(int32 K=0;K<Sides;++K)
    {
        const int32 A=J*Sides+K, B=J*Sides+(K+1)%Sides, C=A+Sides, D=B+Sides;
        Triangles.Append({A,C,B,B,C,D});
    }
    for(int32 K=1;K<Sides-1;++K)
    {
        Triangles.Append({0,K,K+1});
        const int32 Last=(Rings-1)*Sides;
        Triangles.Append({Last,Last+K+1,Last+K});
    }
    Shape->CreateMeshSection(0,Vertices,Triangles,TArray<FVector>(),TArray<FVector2D>(),TArray<FColor>(),TArray<FProcMeshTangent>(),false);
    Shape->AddCollisionConvexMesh(Vertices);
    return Shape;
}
void AMachinePhysicsCylindricalValidationFixture::OnWheelHit(UPrimitiveComponent* HitComponent,AActor* OtherActor,UPrimitiveComponent* OtherComp,FVector NormalImpulse,const FHitResult& Hit)
{
    if(!OtherComp || OtherComp->GetCollisionObjectType()!=ECC_WorldStatic) return;
    for(FTrial& T:Trials) if(T.Support==HitComponent) { T.bSupportContact=true; T.PeakSupportImpulse=FMath::Max(T.PeakSupportImpulse,NormalImpulse.Size()/100.0); return; }
    for(FTrial& T:Trials) for(FCorner& C:T.Corners) if(C.Wheel==HitComponent)
    {
        ++C.ContactHits; C.ContactPoint=Hit.ImpactPoint; C.ContactNormal=Hit.ImpactNormal;
        const FVector CV=C.Wheel->GetPhysicsLinearVelocityAtPoint(Hit.ImpactPoint);
        C.PeakSideSlip=FMath::Max(C.PeakSideSlip,FMath::Abs(FVector::DotProduct(CV,T.Body->GetRightVector())));
        C.PeakLongSlip=FMath::Max(C.PeakLongSlip,FMath::Abs(FVector::DotProduct(CV,T.Body->GetForwardVector())));
        C.PeakContactImpulse=FMath::Max(C.PeakContactImpulse,NormalImpulse.Size()/100.0);
        return;
    }
}
void AMachinePhysicsCylindricalValidationFixture::Setup(int32 I)
{
    FTrial& T=Trials.AddDefaulted_GetRef();
    T.Id=I;
    const FVector O=GetActorLocation()+FVector(0,5000.0*Trials.Num(),0);
    if(IsRotor(I))
    {
        T.Rotor=MakeWheel(1,120);
        InitBody(T.Rotor,O+FVector(0,0,500),100,Material,false);
        T.Rotor->SetEnableGravity(false);
        T.Rotor->SetGyroscopicTorqueEnabled(Gyros[I]!=0);
        T.Rotor->SetPhysicsAngularVelocityInRadians(FVector(0,20,0));
        T.bSetup=T.Rotor->IsSimulatingPhysics() && T.Rotor->GetGyroscopicTorqueEnabled()==(Gyros[I]!=0);
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A36 %s ROTOR START setup=%d gyro=%d inertia=%s"),Names[I],T.bSetup,T.Rotor->GetGyroscopicTorqueEnabled(),*T.Rotor->GetInertiaTensor().ToString());
        return;
    }
    MakeBox(O+FVector(0,0,-10),FVector(40000,1200,10),0,Material,true);
    const bool bMixed=Mixed(I);
    T.Body=MakeBox(O+FVector(0,0,200),FVector(145,48,20),I==7?600:200,Material,true);
    if(Isolated(I)) T.Body->SetCollisionResponseToChannel(ECC_PhysicsBody,ECR_Ignore);
    if(I==14) T.Body->SetCenterOfMass(FVector(0,0,-40));
    T.Start=T.Body->GetComponentLocation();
    T.bSetup=T.Body->IsSimulatingPhysics();
    for(int32 J=0;J<4;++J)
    {
        FCorner& C=T.Corners[J];
        const bool bFront=J>=2;
        const bool bLarge=(I==16||HasSupport(I))?!bFront:bFront;
        C.Radius=bLarge?120:35;
        const double Y=(J%2?1.0:-1.0)*(bLarge?180:90);
        C.Local=FVector((bFront?210:-170)*(I==15?1.5:1.0),Y,C.Radius-180);
        const FVector P=T.Start+C.Local;
        C.Hub=MakeBox(P,FVector(10),5,Material,false);
        C.Wheel=MakeWheel(Profiles[I],C.Radius,I==6&&bLarge?1.5:1.0);
        InitBody(C.Wheel,P,bLarge?FrontWheelMass[I]:10,Material,true);
        C.Wheel->SetGyroscopicTorqueEnabled(Gyros[I]!=0);
        C.Wheel->SetNotifyRigidBodyCollision(true);
        C.Wheel->OnComponentHit.AddDynamic(this,&AMachinePhysicsCylindricalValidationFixture::OnWheelHit);
        if(Isolated(I)) C.Wheel->SetCollisionResponseToChannel(ECC_PhysicsBody,ECR_Ignore);
        T.bSetup &= C.Wheel->GetGyroscopicTorqueEnabled()==(Gyros[I]!=0);
        const FVector AxisLocal=C.Wheel->GetComponentQuat().UnrotateVector(FVector::RightVector);
        const FVector Inertia=C.Wheel->GetInertiaTensor();
        C.Inertia=FMath::Max(1.0, FVector::DotProduct(Inertia,AxisLocal*AxisLocal));
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A36 %s SHAPE j=%d profile=%d gyro=%d mass=%.3f inertiaKgCm2=%s"),Names[I],J,Profiles[I],C.Wheel->GetGyroscopicTorqueEnabled(),C.Wheel->GetMass(),*Inertia.ToString());
        C.SliderAxis=(I==20||I==21)?FVector((bFront?1.0:-1.0)*(I==20?0.25:-0.25),0,1).GetSafeNormal():FVector::UpVector;
        C.Slider=MakeJoint(T.Body,C.Hub,P,C.SliderAxis,true);
        C.Slider->SetLinearXLimit(LCM_Limited,60);
        C.Axle=MakeJoint(C.Hub,C.Wheel,P,FVector::RightVector,false);
        // Preload: nominal quarter of sprung chassis weight, in UE force units.
        // Static axle reaction estimate for centered chassis, with axle X=-170/+210.
        C.LoadKg=T.Body->GetMass()*(bFront?170.0:210.0)/380.0/2.0;
        if(AdaptSpring(I)) C.Spring=C.LoadKg*980.0/10.0;
        if(AdaptDamper(I)) C.Damper=2.0*0.85*FMath::Sqrt(C.Spring*C.LoadKg);
        C.Rest=T.Body->GetMass()*980.0/4.0/C.Spring;
        if(AdaptSpring(I)) C.Rest=C.LoadKg*980.0/C.Spring;
        if(AdaptTorque(I)) C.MotorNm=150.0*C.Radius/35.0;
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A36 %s CORNER j=%d radius=%.3f loadKg=%.3f spring=%.3f damper=%.3f limitNm=%.3f wheelKg=%.3f hubKg=%.3f inertiaAxisKgM2=%.6f"),Names[I],J,C.Radius,C.LoadKg,C.Spring,C.Damper,C.MotorNm,C.Wheel->GetMass(),C.Hub->GetMass(),C.Inertia/10000.0);
        if(NativeSpring(I))
        {
            C.Slider->SetLinearPositionDrive(true,false,false);
            C.Slider->SetLinearVelocityDrive(true,false,false);
            C.Slider->SetLinearDriveParams(C.Spring,C.Damper,350000);
            C.Slider->SetLinearPositionTarget(FVector(C.Rest,0,0));
            C.Slider->SetLinearVelocityTarget(FVector::ZeroVector);
        }
        if(NativeMotor(I))
        {
            C.Axle->SetAngularDriveMode(EAngularDriveMode::TwistAndSwing);
            C.Axle->SetAngularVelocityDriveTwistAndSwing(false,false);
            C.Axle->SetAngularDriveParams(0,20000,C.MotorNm*10000.0);
        }
        T.bSetup &= C.Hub->IsSimulatingPhysics() && C.Wheel->IsSimulatingPhysics()
            && C.Slider->ConstraintInstance.IsValidConstraintInstance() && C.Axle->ConstraintInstance.IsValidConstraintInstance();
    }
    if(HasSupport(I))
    {
        const FVector SP=T.Start+FVector(-370,0,-160+(I==19?35:0));
        T.SupportHub=MakeBox(SP,FVector(8),5,Material,false);
        T.Support=MakeWheel(1,25);
        InitBody(T.Support,SP,10,Material,true);
        T.Support->SetCollisionResponseToChannel(ECC_PhysicsBody,ECR_Ignore);
        T.Support->SetNotifyRigidBodyCollision(true);
        T.Support->OnComponentHit.AddDynamic(this,&AMachinePhysicsCylindricalValidationFixture::OnWheelHit);
        T.SupportAxle=MakeJoint(T.SupportHub,T.Support,SP,FVector::RightVector,false);
        T.SupportSlider=MakeJoint(T.Body,T.SupportHub,SP,FVector::UpVector,true);
        T.SupportSlider->SetLinearXLimit(I==17||I==23?LCM_Locked:LCM_Limited, I==17||I==23?0:45);
        if(I==18||I==19)
        {
            T.SupportSlider->SetLinearPositionDrive(true,false,false);
            T.SupportSlider->SetLinearVelocityDrive(true,false,false);
            T.SupportSlider->SetLinearDriveParams(8000,800,350000);
            T.SupportSlider->SetLinearPositionTarget(FVector::ZeroVector);
        }
        T.bSetup &= T.Support->IsSimulatingPhysics() && T.SupportHub->IsSimulatingPhysics() && T.SupportAxle->ConstraintInstance.IsValidConstraintInstance() && T.SupportSlider->ConstraintInstance.IsValidConstraintInstance();
    }



    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A36 %s START setup=%d mass=%.3f frontRadius=%.3f rearRadius=%.3f asm=%d nativeMotor=%d nativeSpring=%d isolated=%d capsule=%d"),Names[I],T.bSetup,T.Body->GetMass(),T.Corners[2].Radius,T.Corners[0].Radius,HasASM(I),NativeMotor(I),NativeSpring(I),Isolated(I),CapsuleWheel(I));
}
void AMachinePhysicsCylindricalValidationFixture::BeginPlay()
{
    Super::BeginPlay();
    if(!GetActorRotation().IsNearlyZero()||!GetActorScale3D().Equals(FVector::OneVector)) { SetActorTickEnabled(false); return; }
    Material=MakeMaterial(1);
    const int32 Starts[]={0,4,8,12,16,20,24};
    const int32 Ends[]={4,8,12,16,20,24,27};
    const int32 G=FMath::Clamp(ExperimentGroup,1,7)-1;
    for(int32 I=Starts[G];I<Ends[G];++I) Setup(I);
}
void AMachinePhysicsCylindricalValidationFixture::Update(FTrial& T,int32 I,float Dt)
{
    if(!T.bSetup || T.bStopped) return;
    if(T.Rotor)
    {
        if(Elapsed>=2 && !T.bEvent)
        {
            T.bEvent=true; T.RotorBefore=T.Rotor->GetPhysicsAngularVelocityInRadians();
            T.Rotor->AddAngularImpulseInRadians(FVector(2000000,0,0),NAME_None,false);
        }
        return;
    }
    T.PeakDt=FMath::Max(T.PeakDt,static_cast<double>(Dt));
    const FVector Up=T.Body->GetUpVector();
    const FVector P=T.Body->GetComponentLocation();
    const FVector W=T.Body->GetPhysicsAngularVelocityInRadians();
    const double Tilt=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Up.Z,-1.0,1.0)));
    T.PeakTilt=FMath::Max(T.PeakTilt,Tilt);
    const FRotator Attitude=T.Body->GetComponentRotation();
    T.PeakPitch=FMath::Max(T.PeakPitch,FMath::Abs(Attitude.Pitch));
    T.PeakRoll=FMath::Max(T.PeakRoll,FMath::Abs(Attitude.Roll));
    T.PeakYaw=FMath::Max(T.PeakYaw,FMath::Abs(Attitude.Yaw));
    T.PeakHeightDelta=FMath::Max(T.PeakHeightDelta,FMath::Abs(P.Z-T.Start.Z));
    const double Forward=T.Body->GetPhysicsLinearVelocity().X;
    if(Dt>SMALL_NUMBER) T.PeakAccel=FMath::Max(T.PeakAccel,FMath::Abs((Forward-T.LastForward)/Dt));
    T.LastForward=Forward; T.PeakForward=FMath::Max(T.PeakForward,Forward);
    T.PeakSpeed=FMath::Max(T.PeakSpeed,T.Body->GetPhysicsLinearVelocity().Size());
    T.bNumericFault=P.ContainsNaN()||W.ContainsNaN()||T.Body->GetPhysicsLinearVelocity().ContainsNaN();
    T.bEnvelopeStop=T.PeakSpeed>FMath::Max(900.0,2.0*Speeds[I]) || Tilt>70 || T.PeakTravel>65 || T.PeakHubSpeed>FMath::Max(1200.0,2.5*Speeds[I]) || T.PeakAnchor>10 || T.PeakSliderSide>10;
    if(T.bNumericFault||T.bEnvelopeStop)
    {
        T.bStopped=true; T.StopTime=Elapsed;
        UE_LOG(LogTemp,Warning,TEXT("MBPhysicsLab F1A36 %s STOP t=%.3f numeric=%d envelope=%d speed=%.3f tilt=%.3f travel=%.3f anchor=%.3f side=%.3f"),Names[I],Elapsed,T.bNumericFault,T.bEnvelopeStop,T.PeakSpeed,Tilt,T.PeakTravel,T.PeakAnchor,T.PeakSliderSide);
        if(T.SupportAxle) T.SupportAxle->BreakConstraint();
        if(T.SupportSlider) T.SupportSlider->BreakConstraint();
        if(T.Support) { T.Support->SetSimulatePhysics(false); T.Support->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
        if(T.SupportHub) { T.SupportHub->SetSimulatePhysics(false); T.SupportHub->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
        for(FCorner& C:T.Corners) { C.Axle->BreakConstraint(); C.Slider->BreakConstraint(); }
        T.Body->SetSimulatePhysics(false); T.Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        for(FCorner& C:T.Corners) { C.Hub->SetSimulatePhysics(false); C.Wheel->SetSimulatePhysics(false); C.Hub->SetCollisionEnabled(ECollisionEnabled::NoCollision); C.Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
        return;
    }
    if(!T.bEvent && Elapsed>=3 && I==8) { T.bEvent=true; T.Body->AddImpulse(FVector(0,4000,0),NAME_None,false); }
    if(!T.bEvent && Elapsed>=7 && (I==13||I==21)) { T.bEvent=true; T.BrakeStartSpeed=Forward; }
    if(I==19 && Elapsed>=1 && T.SupportSlider) T.SupportSlider->SetLinearPositionTarget(FVector(35,0,0));
    const bool bPowered=Elapsed>=1 && HasASM(I);
    const double Supply=bPowered?PowerBudget:0;
    // One coordinator: suspension counters tilt through vertical forces; ASM supplies a smaller residual torque.
    const FVector ErrorAxis=FVector::CrossProduct(Up,FVector::UpVector);
    const FVector HorizontalW(W.X,W.Y,0);
    const FVector Correction=ErrorAxis*1800000.0-HorizontalW*300000.0;
    double Active[4]={}; double Passive[4]={};
    FVector Points[4]; FVector RelV[4];
    double RequestedPower=bPowered?20.0:0.0;
    FVector ASM=FVector::ZeroVector;
    if(bPowered&&HasASM(I)) ASM=(Correction*0.25).GetClampedToMaxSize(2500000.0);
    if(bPowered&&HasASM(I)) RequestedPower+=10+0.4*ASM.Size()/10000.0+FMath::Abs(FVector::DotProduct(ASM,W))/8000.0;
    for(int32 J=0;J<4;++J)
    {
        FCorner& C=T.Corners[J];
        Points[J]=T.Body->GetComponentTransform().TransformPosition(C.Local);
        const FVector D=C.Hub->GetComponentLocation()-Points[J];
        const FVector SliderWorld=T.Body->GetComponentQuat().RotateVector(C.SliderAxis);
        const double Travel=FVector::DotProduct(D,SliderWorld);
        T.PeakSliderSide=FMath::Max(T.PeakSliderSide,(D-SliderWorld*Travel).Size());
        RelV[J]=C.Hub->GetPhysicsLinearVelocity()-T.Body->GetPhysicsLinearVelocityAtPoint(Points[J]);
        const double Speed=FVector::DotProduct(RelV[J],SliderWorld);
        const double Health=1.0;
        T.PeakHubSpeed=FMath::Max(T.PeakHubSpeed,C.Hub->GetPhysicsLinearVelocity().Size());
        T.PeakRelativeSpeed=FMath::Max(T.PeakRelativeSpeed,FMath::Abs(Speed));
        T.PeakSpringN=FMath::Max(T.PeakSpringN,FMath::Abs(C.Spring*(Travel+C.Rest))/100.0);
        T.PeakDamperN=FMath::Max(T.PeakDamperN,FMath::Abs(C.Damper*Speed)/100.0);
        Passive[J]=FMath::Clamp((C.Spring*(Travel+C.Rest)+C.Damper*Speed)*Health,-350000.0,350000.0);
        if(false)
        {
            const FVector Lever=Points[J]-T.Body->GetCenterOfMass();
            const FVector TorqueAxis=FVector::CrossProduct(Lever,Up);
            Active[J]=FMath::Clamp(FVector::DotProduct(Correction,TorqueAxis)/(4.0*FMath::Max(1.0,TorqueAxis.SizeSquared())),-100000.0,100000.0);
            RequestedPower+=0.02*FMath::Abs(Active[J])/100.0+FMath::Abs(Active[J]*Speed)/8000.0;
        }
        T.PeakTravel=FMath::Max(T.PeakTravel,FMath::Abs(Travel));
        T.PeakAnchor=FMath::Max(T.PeakAnchor,FVector::Dist(C.Hub->GetComponentLocation(),C.Wheel->GetComponentLocation()));
    }
    if(I==9)
    {
        for(int32 J=0;J<4;J+=2)
        {
            const double D0=FVector::DotProduct(T.Corners[J].Hub->GetComponentLocation()-Points[J],Up);
            const double D1=FVector::DotProduct(T.Corners[J+1].Hub->GetComponentLocation()-Points[J+1],Up);
            const double F=FMath::Clamp(4000.0*(D0-D1),-150000.0,150000.0);
            T.Body->AddForceAtLocation(Up*F,Points[J]); T.Corners[J].Hub->AddForce(-Up*F);
            T.Body->AddForceAtLocation(-Up*F,Points[J+1]); T.Corners[J+1].Hub->AddForce(Up*F);
        }
    }
    const double Scale=bPowered?FMath::Min(1.0,Supply/FMath::Max(1.0,RequestedPower)):0.0;
    const double Power=RequestedPower*Scale;
    T.PeakBudgetOver=FMath::Max(T.PeakBudgetOver,Power-Supply);
    T.Energy+=Power*Dt; T.PeakPower=FMath::Max(T.PeakPower,Power);
    ASM*=Scale;
    T.Body->AddTorqueInRadians(ASM,NAME_None,false);
    T.PeakASM=FMath::Max(T.PeakASM,ASM.Size()/10000.0);
    if(T.bEvent) T.AfterASM=FMath::Max(T.AfterASM,ASM.Size()/10000.0);
    for(int32 J=0;J<4;++J)
    {
        FCorner& C=T.Corners[J];
        const double Applied=Active[J]*Scale;
        const FVector Force=Up*((NativeSpring(I)?0.0:Passive[J])+Applied);
        T.Body->AddForceAtLocation(Force,Points[J]);
        C.Hub->AddForce(-Force,NAME_None,false);
        T.PeakActive=FMath::Max(T.PeakActive,FMath::Abs(Applied)/100.0);
        if(T.bEvent) T.AfterActive=FMath::Max(T.AfterActive,FMath::Abs(Applied)/100.0);
        if(IsDriving(I)&&Elapsed>1.5)
        {
            const FVector Axis=T.Body->GetRightVector();
            const double Spin=FVector::DotProduct(C.Wheel->GetPhysicsAngularVelocityInRadians()-C.Hub->GetPhysicsAngularVelocityInRadians(),Axis);
            const double Ramp=FMath::Clamp((Elapsed-1.5)/RampTime(I),0.0,1.0);
            const double Target=((I==13||I==21)&&Elapsed>=7?0.0:Speeds[I]*Ramp)/C.Radius;
            T.PeakDriveDt=FMath::Max(T.PeakDriveDt,static_cast<double>(Dt));
            T.PeakSpinError=FMath::Max(T.PeakSpinError,FMath::Abs(Target-Spin));
            if(NativeMotor(I))
            {
                C.Axle->SetAngularVelocityDriveTwistAndSwing(true,false);
                // D2 established opposite sign for this component order; target is rev/s.
                C.Axle->SetAngularVelocityTarget(FVector(-Target/(2.0*PI),0,0));
                T.PeakNativeLimitNm=FMath::Max(T.PeakNativeLimitNm,C.MotorNm); // Configured limit, not measured torque.
            }
            else
            {
                const double Gain=I==2?C.Inertia/0.25:250000.0;
                const double Torque=FMath::Clamp((Target-Spin)*Gain,-1500000.0,1500000.0);
                T.PeakDriveNm=FMath::Max(T.PeakDriveNm,FMath::Abs(Torque)/10000.0);
                C.Wheel->AddTorqueInRadians(Axis*Torque,NAME_None,false);
                C.Hub->AddTorqueInRadians(-Axis*Torque,NAME_None,false);
            }
        }
        if(Profiles[I]==0) DrawDebugSphere(GetWorld(),C.Wheel->GetComponentLocation(),C.Radius,16,FColor::Cyan,false,0,0,2);
    }
    if(Elapsed>=7) { T.FinalWindowTilt=FMath::Max(T.FinalWindowTilt,Tilt); ++T.Samples; }
    DrawDebugBox(GetWorld(),P,T.Body->GetUnscaledBoxExtent(),T.Body->GetComponentQuat(),FColor::Green,false,0,0,2);
}
void AMachinePhysicsCylindricalValidationFixture::Report()
{
    int32 SetupCount=0,Passed=0;
    for(FTrial& T:Trials)
    {
        const int32 I=T.Id;
        if(T.Rotor)
        {
            const FVector W=T.Rotor->GetPhysicsAngularVelocityInRadians();
            const bool Valid=T.bSetup && T.bEvent && !W.ContainsNaN();
            UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A36 %s ROTOR RESULT: %s gyro=%d before=%s after=%s orientation=%s"),Names[I],Valid?TEXT("PASS"):TEXT("FAIL"),T.Rotor->GetGyroscopicTorqueEnabled(),*T.RotorBefore.ToString(),*W.ToString(),*T.Rotor->GetComponentRotation().ToString());
            SetupCount+=T.bSetup?1:0; Passed+=Valid?1:0; continue;
        }
        const FVector P=T.Body->GetComponentLocation();
        const double Distance=P.X-T.Start.X;
        const double Tilt=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(T.Body->GetUpVector().Z,-1.0,1.0)));
        bool Pass=T.bSetup&&!T.bStopped&&T.Samples>0&&T.PeakTravel<=62&&T.PeakAnchor<5&&T.PeakSliderSide<5&&T.PeakTilt<35&&T.PeakBudgetOver<0.01;
        if(IsDriving(I)) Pass &= FVector::DotProduct(T.Body->GetPhysicsLinearVelocity(),T.Body->GetForwardVector())>=0.7*Speeds[I] && Distance>200 && FMath::Abs(P.Y-T.Start.Y)<150 && T.FinalWindowTilt<15;
        else Pass &= T.FinalWindowTilt<5;
        if(I==13||I==21) Pass=T.bSetup&&!T.bStopped&&T.bEvent&&T.BrakeStartSpeed>100&&FMath::Abs(T.LastForward)<50&&T.PeakAnchor<5&&T.PeakSliderSide<5&&T.PeakTravel<=62;
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A36 %s RESULT: %s setup=%d stopped=%d stopT=%.3f distance=%.3f peakSpeed=%.3f peakHubSpeed=%.3f peakRelSpeed=%.3f estimatedSpringN=%.3f estimatedDamperN=%.3f peakDriveNm=%.3f peakTilt=%.3f peakTravel=%.3f anchor=%.3f sliderSide=%.3f peakDt=%.5f peakDriveDt=%.5f nativeLimitNm=%.3f peakSpinError=%.3f activeN=%.3f asmNm=%.3f energyJ=%.3f budgetOverW=%.6f peakPitch=%.3f peakRoll=%.3f peakAbsYaw=%.3f"),Names[I],Pass?TEXT("PASS"):TEXT("FAIL"),T.bSetup,T.bStopped,T.StopTime,Distance,T.PeakSpeed,T.PeakHubSpeed,T.PeakRelativeSpeed,T.PeakSpringN,T.PeakDamperN,T.PeakDriveNm,T.PeakTilt,T.PeakTravel,T.PeakAnchor,T.PeakSliderSide,T.PeakDt,T.PeakDriveDt,T.PeakNativeLimitNm,T.PeakSpinError,T.PeakActive,T.PeakASM,T.Energy,T.PeakBudgetOver,T.PeakPitch,T.PeakRoll,T.PeakYaw);
        const bool ConstraintOK=T.bSetup && !T.bNumericFault && T.PeakAnchor<5 && T.PeakSliderSide<5 && T.PeakTravel<=62;
        const bool HandlingOK=Pass && !T.bEnvelopeStop;
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A36 %s CLASS physics=%s handling=%s supportContact=%d supportImpulseNs=%.3f peakForward=%.3f peakAccelCmS2=%.3f brakeStart=%.3f finalForward=%.3f"),Names[I],!ConstraintOK?TEXT("CHECK_FAILED"):T.bEnvelopeStop?TEXT("INCONCLUSIVE_STOP"):TEXT("CHECKS_PASS"),HandlingOK?TEXT("PASS"):TEXT("FAIL"),T.bSupportContact,T.PeakSupportImpulse,T.PeakForward,T.PeakAccel,T.BrakeStartSpeed,T.LastForward);
        UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A36 %s SPEED target=%.3f actualForward=%.3f lateral=%.3f"),Names[I],Speeds[I],FVector::DotProduct(T.Body->GetPhysicsLinearVelocity(),T.Body->GetForwardVector()),FVector::DotProduct(T.Body->GetPhysicsLinearVelocity(),T.Body->GetRightVector()));
        for(int32 J=0;J<4;++J)
        {
            FCorner& C=T.Corners[J];
            UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A36 %s CONTACT j=%d hits=%d point=%s normal=%s peakNormalImpulseNs=%.3f approxSideSlip=%.3f approxLongSlip=%.3f"),Names[I],J,C.ContactHits,*C.ContactPoint.ToString(),*C.ContactNormal.ToString(),C.PeakContactImpulse,C.PeakSideSlip,C.PeakLongSlip);
        }
        SetupCount+=T.bSetup?1:0; Passed+=Pass?1:0;
    }
    UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A36 SUMMARY: setup=%d/%d passed=%d/%d t=%.3f"),SetupCount,Trials.Num(),Passed,Trials.Num(),Elapsed);
}
void AMachinePhysicsCylindricalValidationFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds); Elapsed+=DeltaSeconds;
    if(Elapsed>=(ExperimentGroup==1||ExperimentGroup==2||ExperimentGroup==4?18.0:10.0)) { Report(); for(FTrial& T:Trials) if(!T.bStopped) for(FCorner& C:T.Corners) if(C.Axle) C.Axle->SetAngularVelocityDriveTwistAndSwing(false,false); SetActorTickEnabled(false); return; }
    for(int32 I=0;I<Trials.Num();++I) Update(Trials[I],Trials[I].Id,DeltaSeconds);
    if(Elapsed>=NextSample)
    {
        for(int32 I=0;I<Trials.Num();++I)
        {
            FTrial& T=Trials[I];
            if(T.Rotor)
            {
                UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A36 %s ROTOR SAMPLE t=%.3f omega=%s orientation=%s"),Names[T.Id],Elapsed,*T.Rotor->GetPhysicsAngularVelocityInRadians().ToString(),*T.Rotor->GetComponentRotation().ToString());
                continue;
            }
            for(int32 J=0;J<4;++J)
            {
                FCorner& C=T.Corners[J];
                const FVector W=C.Wheel->GetPhysicsAngularVelocityInRadians();
                const FQuat Q=C.Wheel->GetComponentQuat();
                const FVector L=Q.RotateVector(C.Wheel->GetInertiaTensor()*Q.UnrotateVector(W))/10000.0;
                UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A36 %s WHEEL t=%.3f j=%d omega=%s angularMomentumKgM2s=%s travel=%.3f gyro=%d"),Names[T.Id],Elapsed,J,*W.ToString(),*L.ToString(),FVector::DotProduct(C.Hub->GetComponentLocation()-T.Body->GetComponentTransform().TransformPosition(C.Local),T.Body->GetUpVector()),C.Wheel->GetGyroscopicTorqueEnabled());
            }
            UE_LOG(LogTemp,Display,TEXT("MBPhysicsLab F1A36 %s SAMPLE t=%.3f delta=%s tilt=%.3f energyJ=%.3f peakSpeed=%.3f peakRelSpeed=%.3f peakDriveNm=%.3f pitch=%.3f roll=%.3f yaw=%.3f"),Names[T.Id],Elapsed,*(T.Body->GetComponentLocation()-T.Start).ToString(),FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(T.Body->GetUpVector().Z,-1.0,1.0))),T.Energy,T.PeakSpeed,T.PeakRelativeSpeed,T.PeakDriveNm,T.Body->GetComponentRotation().Pitch,T.Body->GetComponentRotation().Roll,T.Body->GetComponentRotation().Yaw);
        }
        NextSample+=0.25;
    }
}

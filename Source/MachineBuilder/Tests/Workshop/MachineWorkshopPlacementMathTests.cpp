#include "Workshop/Placement/MachineWorkshopPlacementMath.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBWorkshopSocketMateTest, "MachineBuilder.Workshop.Placement.SocketMate", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBWorkshopSocketMateTest::RunTest(const FString& Parameters)
{
    const FTransform Source(FRotator(20,35,10), FVector(30,-15,8));
    const FQuat TargetRotation = FRotator(-45,70,25).Quaternion();
    const FVector Target(120,240,360);
    const FTransform Part = MachineWorkshopPlacementMath::MateSockets(Source, Target, TargetRotation, 0);
    const FQuat MatedRotation = (Part.GetRotation()*Source.GetRotation()).GetNormalized();
    TestTrue(TEXT("Coincident socket position"), Part.TransformPosition(Source.GetLocation()).Equals(Target,0.001));
    TestTrue(TEXT("Opposed X"), MatedRotation.GetForwardVector().Equals(-TargetRotation.GetForwardVector(),0.001));
    TestTrue(TEXT("Matching Z"), MatedRotation.GetUpVector().Equals(TargetRotation.GetUpVector(),0.001));
    const FTransform Twisted = MachineWorkshopPlacementMath::MateSockets(Source, Target, TargetRotation, 1);
    const FQuat TwistedRotation = (Twisted.GetRotation()*Source.GetRotation()).GetNormalized();
    TestTrue(TEXT("Twist retains position"), Twisted.TransformPosition(Source.GetLocation()).Equals(Target,0.001));
    TestTrue(TEXT("Twist retains normal"), TwistedRotation.GetForwardVector().Equals(-TargetRotation.GetForwardVector(),0.001));
    TestTrue(TEXT("Quarter turn"), FMath::IsNearlyZero(FVector::DotProduct(TwistedRotation.GetUpVector(),TargetRotation.GetUpVector()),0.001));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBWorkshopSupportOffsetTest, "MachineBuilder.Workshop.Placement.SupportOffset", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBWorkshopSupportOffsetTest::RunTest(const FString& Parameters)
{
    const FVector Center(5,10,20), Extent(30,40,50);
    const FQuat Rot = FRotator(30,60,25).Quaternion();
    const FVector Normal = FVector(1,2,3).GetSafeNormal();
    const double Offset = MachineWorkshopPlacementMath::SupportOffset(Center,Extent,Rot,Normal);
    double MinDistance = TNumericLimits<double>::Max();
    for (int32 X : {-1,1}) for (int32 Y : {-1,1}) for (int32 Z : {-1,1})
    {
        const FVector Corner = Center + FVector(X*Extent.X,Y*Extent.Y,Z*Extent.Z);
        MinDistance = FMath::Min(MinDistance,FVector::DotProduct(Rot.RotateVector(Corner)+Normal*Offset,Normal));
    }
    TestTrue(TEXT("Support touches plane"), FMath::IsNearlyZero(MinDistance,0.001));
    TestTrue(TEXT("Centered cube floor"), FMath::IsNearlyEqual(MachineWorkshopPlacementMath::SupportOffset(FVector::ZeroVector,FVector(50),FQuat::Identity,FVector::UpVector),50.0));
    return true;
}
#endif

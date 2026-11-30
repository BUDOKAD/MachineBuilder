#pragma once
#include "CoreMinimal.h"

namespace MachineWorkshopPlacementMath
{
    // +X faces out of the part; +Z defines the zero-twist reference.
    inline FTransform MateSockets(const FTransform& SourceSocket, const FVector& TargetPosition,
        const FQuat& TargetRotation, int32 TwistSteps)
    {
        const FQuat Flip(FVector::UpVector, UE_PI);
        const FQuat Twist(FVector::ForwardVector, FMath::DegreesToRadians(90.0 * TwistSteps));
        const FQuat Rotation = (TargetRotation * Flip * Twist * SourceSocket.GetRotation().Inverse()).GetNormalized();
        return FTransform(Rotation, TargetPosition - Rotation.RotateVector(SourceSocket.GetLocation()));
    }

    // Signed displacement of the part origin required to keep its local AABB on a plane.
    inline double SupportOffset(const FVector& Center, const FVector& Extent,
        const FQuat& Rotation, const FVector& UnitNormal)
    {
        const FVector LocalNormal = Rotation.UnrotateVector(UnitNormal);
        return FVector::DotProduct(LocalNormal.GetAbs(), Extent)
            - FVector::DotProduct(LocalNormal, Center);
    }
}

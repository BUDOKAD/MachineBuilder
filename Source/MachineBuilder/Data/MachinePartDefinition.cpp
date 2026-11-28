
#include "MachinePartDefinition.h"

bool UMachinePartDefinition::ValidateDefinition(FString& OutError) const
{
    OutError.Reset();

    if (PartID.IsNone())
    {
        OutError = TEXT("PartID cannot be None.");
        return false;
    }

    if (!FMath::IsFinite(MassKg) || MassKg <= 0.0f)
    {
        OutError = TEXT("MassKg must be greater than zero and finite.");
        return false;
    }

    TSet<FName> UniqueSocketNames;

    for (const FMachineAttachmentPoint& Point : AttachmentPoints)
    {
        if (Point.SocketName.IsNone())
        {
            OutError = TEXT("Attachment point has an empty socket name.");
            return false;
        }

        if (UniqueSocketNames.Contains(Point.SocketName))
        {
            OutError = FString::Printf(
                TEXT("Duplicate attachment point: %s"),
                *Point.SocketName.ToString()
            );
            return false;
        }

        if (!FMath::IsFinite(Point.SnapRadius) || Point.SnapRadius < 0.0f)
        {
            OutError = FString::Printf(
                TEXT("Invalid SnapRadius for socket: %s"),
                *Point.SocketName.ToString()
            );
            return false;
        }

        UniqueSocketNames.Add(Point.SocketName);
    }

    return true;
}

bool UMachinePartDefinition::FindAttachmentPoint(
    FName SocketName,
    FMachineAttachmentPoint& OutPoint
) const
{
    if (SocketName.IsNone())
    {
        return false;
    }

    const FMachineAttachmentPoint* Found =
        AttachmentPoints.FindByPredicate(
            [SocketName](const FMachineAttachmentPoint& Point)
            {
                return Point.SocketName == SocketName;
            }
        );

    if (Found == nullptr)
    {
        return false;
    }

    OutPoint = *Found;
    return true;
}

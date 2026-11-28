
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
    
    const FMachineDamageProfile& Profile = DamageProfile;

if (!FMath::IsFinite(Profile.MaxDurability) ||
    Profile.MaxDurability <= 0.0f)
{
    OutError = TEXT("MaxDurability must be greater than zero and finite.");
    return false;
}

auto IsValidResistance = [](float Value)
{
    return FMath::IsFinite(Value) &&
           Value >= 0.0f &&
           Value <= 1.0f;
};

if (!IsValidResistance(Profile.PenetrationResistance) ||
    !IsValidResistance(Profile.FragmentationResistance) ||
    !IsValidResistance(Profile.ElectricalResistance))
{
    OutError = TEXT("Damage resistances must be between 0 and 1.");
    return false;
}

if (!FMath::IsFinite(Profile.LightDamageThreshold) ||
    !FMath::IsFinite(Profile.HeavyDamageThreshold) ||
    Profile.LightDamageThreshold > 1.0f ||
    Profile.LightDamageThreshold <= Profile.HeavyDamageThreshold ||
    Profile.HeavyDamageThreshold < 0.0f)
{
    OutError = TEXT("Damage thresholds are invalid.");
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

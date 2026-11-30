
#include "MachinePartDefinition.h"
#if WITH_EDITOR
#include "Engine/StaticMeshSocket.h"
#endif

namespace
{
    bool IsValidPartCategory(EMachinePartCategory Category)
    {
        switch (Category)
        {
            case EMachinePartCategory::Structural:
            case EMachinePartCategory::Mechanical:
            case EMachinePartCategory::Electrical:
            case EMachinePartCategory::Control:
            case EMachinePartCategory::Propulsion:
                return true;

            default:
                return false;
        }
    }

    bool IsValidAttachmentConnectionType(
        EConnectionType ConnectionType
    )
    {
        switch (ConnectionType)
        {
            case EConnectionType::Structural:
            case EConnectionType::Fixed:
            case EConnectionType::Revolute:
            case EConnectionType::Prismatic:
            case EConnectionType::BallSocket:
            case EConnectionType::Electrical:
            case EConnectionType::Data:
                return true;

            default:
                return false;
        }
    }

    bool IsFiniteValueInRange(
        float Value,
        float Minimum,
        float Maximum
    )
    {
        return FMath::IsFinite(Value) &&
               Value >= Minimum &&
               Value <= Maximum;
    }

    bool IsValidAttachmentTransform(
        const FTransform& Transform
    )
    {
        if (Transform.ContainsNaN() ||
            !Transform.IsRotationNormalized())
        {
            return false;
        }

        const FVector Scale = Transform.GetScale3D();

        return Scale.X > 0.0 &&
               Scale.Y > 0.0 &&
               Scale.Z > 0.0;
    }
}

FMachinePartDefinitionIdentity
UMachinePartDefinition::GetDefinitionIdentity() const
{
    FMachinePartDefinitionIdentity Identity;

    Identity.PartDefinitionID = PartDefinitionID;
    Identity.DefinitionVersion = DefinitionVersion;

    return Identity;
}

bool UMachinePartDefinition::HasValidDefinitionIdentity() const
{
    return GetDefinitionIdentity().IsValid();
}

bool UMachinePartDefinition::ValidateIdentity(
    FString& OutError
) const
{
    OutError.Reset();

    if (!PartDefinitionID.IsValid())
    {
        OutError = TEXT("PartDefinitionID is invalid.");
        return false;
    }

    if (DefinitionVersion <= 0)
    {
        OutError = TEXT(
            "DefinitionVersion must be greater than zero."
        );

        return false;
    }

    return true;
}

#if WITH_EDITOR

void UMachinePartDefinition::InitializeDefinitionIdentity()
{
    if (IsTemplate())
    {
        return;
    }

    // Never replace an existing definition identity.
    if (PartDefinitionID.IsValid())
    {
        return;
    }

    Modify();

    PartDefinitionID = FGuid::NewGuid();
    DefinitionVersion = 1;

    MarkPackageDirty();
}

void UMachinePartDefinition::CreateIndependentDefinitionIdentity()
{
    if (IsTemplate())
    {
        return;
    }

    Modify();

    PartDefinitionID = FGuid::NewGuid();
    DefinitionVersion = 1;

    MarkPackageDirty();
}

void UMachinePartDefinition::AdvanceDefinitionVersion()
{
    if (IsTemplate())
    {
        return;
    }

    if (!HasValidDefinitionIdentity())
    {
        return;
    }

    // Prevent integer overflow.
    if (DefinitionVersion >= MAX_int32)
    {
        return;
    }

    Modify();

    ++DefinitionVersion;

    MarkPackageDirty();
}

#endif

bool UMachinePartDefinition::ValidateDefinition(
    FString& OutError
) const
{
    OutError.Reset();

    // -------------------------------------------------
    // BASIC PART PROPERTIES
    // -------------------------------------------------

    if (PartID.IsNone())
    {
        OutError = TEXT("PartID cannot be None.");
        return false;
    }

    if (!IsValidPartCategory(Category))
    {
        OutError = TEXT("Machine part category is invalid.");
        return false;
    }

    if (!FMath::IsFinite(MassKg) || MassKg <= 0.0f)
    {
        OutError = TEXT(
            "MassKg must be greater than zero and finite."
        );

        return false;
    }

    // -------------------------------------------------
    // DAMAGE PROFILE
    // -------------------------------------------------

    const FMachineDamageProfile& Profile = DamageProfile;

    if (!FMath::IsFinite(Profile.MaxDurability) ||
        Profile.MaxDurability <= 0.0f)
    {
        OutError = TEXT(
            "MaxDurability must be greater than zero and finite."
        );

        return false;
    }

    if (!IsFiniteValueInRange(
            Profile.PenetrationResistance, 0.0f, 1.0f) ||
        !IsFiniteValueInRange(
            Profile.FragmentationResistance, 0.0f, 1.0f) ||
        !IsFiniteValueInRange(
            Profile.ElectricalResistance, 0.0f, 1.0f))
    {
        OutError = TEXT(
            "Damage resistances must be between 0 and 1."
        );

        return false;
    }

    if (!FMath::IsFinite(Profile.LightDamageThreshold) ||
        !FMath::IsFinite(Profile.HeavyDamageThreshold) ||
        Profile.LightDamageThreshold > 1.0f ||
        Profile.LightDamageThreshold <=
            Profile.HeavyDamageThreshold ||
        Profile.HeavyDamageThreshold < 0.0f)
    {
        OutError = TEXT("Damage thresholds are invalid.");
        return false;
    }

    // -------------------------------------------------
    // IMPACT ANGLE AND RICOCHET
    // -------------------------------------------------

    if (!IsFiniteValueInRange(
        Profile.RicochetAngleDegrees,
        0.0f,
        90.0f))
    {
        OutError = TEXT(
            "RicochetAngleDegrees must be between 0 and 90."
        );

        return false;
    }

    if (!IsFiniteValueInRange(
        Profile.RicochetDamageMultiplier,
        0.0f,
        1.0f))
    {
        OutError = TEXT(
            "RicochetDamageMultiplier must be between 0 and 1."
        );

        return false;
    }

    if (!IsFiniteValueInRange(
        Profile.MinimumAngleDamageMultiplier,
        0.0f,
        1.0f))
    {
        OutError = TEXT(
            "MinimumAngleDamageMultiplier must be between 0 and 1."
        );

        return false;
    }

    if (!FMath::IsFinite(Profile.AngleDamageExponent) ||
        Profile.AngleDamageExponent <= 0.0f)
    {
        OutError = TEXT(
            "AngleDamageExponent must be greater than zero and finite."
        );

        return false;
    }

    // -------------------------------------------------
    // ATTACHMENT POINTS
    // -------------------------------------------------

    TSet<FName> UniqueSocketNames;

    for (const FMachineAttachmentPoint& Point :
         AttachmentPoints)
    {
        if (Point.SocketName.IsNone())
        {
            OutError = TEXT(
                "Attachment point has an empty socket name."
            );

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

        if (!IsValidAttachmentConnectionType(
            Point.ConnectionType))
        {
            OutError = FString::Printf(
                TEXT("Invalid connection type for socket: %s"),
                *Point.SocketName.ToString()
            );

            return false;
        }

        if (!IsValidAttachmentTransform(
            Point.LocalTransform))
        {
            OutError = FString::Printf(
                TEXT("Invalid local transform for socket: %s"),
                *Point.SocketName.ToString()
            );

            return false;
        }

        if (!FMath::IsFinite(Point.SnapRadius) ||
            Point.SnapRadius < 0.0f)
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

#if WITH_EDITOR
void UMachinePartDefinition::ImportMachineSocketsFromMesh()
{

    if (!IsValid(Mesh))
    {
        UE_LOG(LogTemp, Warning, TEXT("Machine socket import: no mesh"));
        return;
    }
    TArray<FMachineAttachmentPoint> Candidate = AttachmentPoints;
    TSet<FName> ExistingNames;
    for (const auto& P : Candidate)
    {
        if (P.SocketName.IsNone() || ExistingNames.Contains(P.SocketName))
        {
            UE_LOG(LogTemp, Warning, TEXT("Machine socket import: existing names must be nonempty and unique"));
            return;
        }
        ExistingNames.Add(P.SocketName);
    }
    TSet<FName> Seen;
    int32 Added=0, Updated=0;
    for (const UStaticMeshSocket* Socket : Mesh->Sockets)
    {
        if (!IsValid(Socket) || !Socket->SocketName.ToString().StartsWith(TEXT("MB_"))) { continue; }
        if (Seen.Contains(Socket->SocketName) || Socket->RelativeLocation.ContainsNaN() || Socket->RelativeRotation.ContainsNaN())
        {
            UE_LOG(LogTemp, Warning, TEXT("Machine socket import: invalid or duplicate source socket %s"), *Socket->SocketName.ToString());
            return;
        }
        Seen.Add(Socket->SocketName);
        const FTransform Local(Socket->RelativeRotation, Socket->RelativeLocation, FVector::OneVector);
        if (!Local.IsValid()) { return; }
        auto* Existing = Candidate.FindByPredicate([Socket](const FMachineAttachmentPoint& P){ return P.SocketName == Socket->SocketName; });
        if (Existing)
        {
            Existing->LocalTransform = Local;
            ++Updated;
        }
        else
        {
            FMachineAttachmentPoint P;
            P.SocketName = Socket->SocketName;
            P.LocalTransform = Local;
            Candidate.Add(P);
            ++Added;
        }
    }
    if (Seen.IsEmpty())
    {
        UE_LOG(LogTemp, Warning, TEXT("Machine socket import: no MB_ sockets found"));
        return;
    }
    // Explicit editor action: preserve all existing non-imported sockets and their metadata.
    Modify();
    AttachmentPoints = MoveTemp(Candidate);
    PostEditChange();
    MarkPackageDirty();
    UE_LOG(LogTemp, Display, TEXT("Machine socket import: added=%d updated=%d total=%d; save the definition asset"), Added, Updated, AttachmentPoints.Num());
}
#endif

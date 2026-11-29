
#include "Damage/MachineDamageComponent.h"

UMachineDamageComponent::UMachineDamageComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

bool UMachineDamageComponent::RegisterPart(
    const FGuid& NodeID,
    const FMachineDamageProfile& DamageProfile,
    FString& OutError
)
{
    OutError.Reset();

    if (!NodeID.IsValid())
    {
        OutError = TEXT("Node ID is invalid.");
        return false;
    }

    if (PartDamageStates.Contains(NodeID))
    {
        OutError = TEXT("Machine part is already registered.");
        return false;
    }

    if (!ValidateDamageProfile(DamageProfile, OutError))
    {
        return false;
    }

    FMachinePartDamageState State;

    State.NodeID = NodeID;
    State.MaxDurability = DamageProfile.MaxDurability;
    State.CurrentDurability = DamageProfile.MaxDurability;
    State.DamageStage = EMachineDamageStage::Pristine;

    PartDamageStates.Add(NodeID, State);
    PartDamageProfiles.Add(NodeID, DamageProfile);

    return true;
}

bool UMachineDamageComponent::UnregisterPart(
    const FGuid& NodeID,
    FString& OutError
)
{
    OutError.Reset();

    if (!NodeID.IsValid())
    {
        OutError = TEXT("Node ID is invalid.");
        return false;
    }

    if (!PartDamageStates.Contains(NodeID))
    {
        OutError = TEXT("Machine part is not registered.");
        return false;
    }

    PartDamageStates.Remove(NodeID);
    PartDamageProfiles.Remove(NodeID);

    return true;
}

bool UMachineDamageComponent::GetPartDamageState(
    const FGuid& NodeID,
    FMachinePartDamageState& OutState
) const
{
    OutState = FMachinePartDamageState();

    const FMachinePartDamageState* State =
        PartDamageStates.Find(NodeID);

    if (State == nullptr)
    {
        return false;
    }

    OutState = *State;

    return true;
}

bool UMachineDamageComponent::IsPartRegistered(
    const FGuid& NodeID
) const
{
    return PartDamageStates.Contains(NodeID);
}

int32 UMachineDamageComponent::GetRegisteredPartCount() const
{
    return PartDamageStates.Num();
}

bool UMachineDamageComponent::ValidateDamageProfile(
    const FMachineDamageProfile& DamageProfile,
    FString& OutError
) const
{
    OutError.Reset();

    if (!FMath::IsFinite(DamageProfile.MaxDurability) ||
        DamageProfile.MaxDurability <= 0.0f)
    {
        OutError = TEXT("Maximum durability must be finite and positive.");
        return false;
    }

    const auto IsValidResistance = [](float Resistance)
    {
        return FMath::IsFinite(Resistance) &&
            Resistance >= 0.0f &&
            Resistance <= 1.0f;
    };

    if (!IsValidResistance(DamageProfile.PenetrationResistance) ||
        !IsValidResistance(DamageProfile.FragmentationResistance) ||
        !IsValidResistance(DamageProfile.ElectricalResistance))
    {
        OutError = TEXT("Damage resistances must be between 0 and 1.");
        return false;
    }

    const float LightThreshold =
        DamageProfile.LightDamageThreshold;

    const float HeavyThreshold =
        DamageProfile.HeavyDamageThreshold;

    if (!FMath::IsFinite(LightThreshold) ||
        !FMath::IsFinite(HeavyThreshold) ||
        LightThreshold > 1.0f ||
        HeavyThreshold < 0.0f ||
        LightThreshold <= HeavyThreshold)
    {
        OutError = TEXT("Damage stage thresholds are invalid.");
        return false;
    }
    if (!FMath::IsFinite(DamageProfile.RicochetAngleDegrees) ||
        DamageProfile.RicochetAngleDegrees < 0.0f ||
        DamageProfile.RicochetAngleDegrees > 90.0f)
   {
    OutError = TEXT("Ricochet angle must be between 0 and 90 degrees.");
    return false;
   }

    if (!IsValidResistance(DamageProfile.RicochetDamageMultiplier))
   {
        OutError = TEXT("Ricochet damage multiplier must be between 0 and 1.");
        return false;
   }

    if (!IsValidResistance(DamageProfile.MinimumAngleDamageMultiplier))
   {
       OutError = TEXT("Minimum angle damage multiplier must be between 0 and 1.");
        return false;
   }

    if (!FMath::IsFinite(DamageProfile.AngleDamageExponent) ||
        DamageProfile.AngleDamageExponent < 0.01f)
    {
        OutError = TEXT("Angle damage exponent must be at least 0.01.");
        return false;
    }

    if (DamageProfile.bCanRicochet &&
        !DamageProfile.bUseImpactAngle)
    {
        OutError = TEXT("Ricochet requires impact angle calculation.");
       return false;
    }
    return true;
}

bool UMachineDamageComponent::ResolveDamageResistance(
    const FMachineDamageProfile& Profile,
    EMachineDamageType DamageType,
    float& OutResistance
) const
{
    OutResistance = 0.0f;

    switch (DamageType)
    {
        case EMachineDamageType::Penetration:
            OutResistance = Profile.PenetrationResistance;
            return true;

        case EMachineDamageType::Fragmentation:
            OutResistance = Profile.FragmentationResistance;
            return true;

        case EMachineDamageType::Electrical:
            OutResistance = Profile.ElectricalResistance;
            return true;

        default:
            return false;
    }
}

EMachineDamageStage UMachineDamageComponent::CalculateDamageStage(
    const FMachinePartDamageState& State,
    const FMachineDamageProfile& Profile
) const
{
    if (State.CurrentDurability <= 0.0f)
    {
        return EMachineDamageStage::Destroyed;
    }

    if (State.CurrentDurability >= State.MaxDurability)
    {
        return EMachineDamageStage::Pristine;
    }

    const float DurabilityFraction =
        State.GetDurabilityFraction();

    if (DurabilityFraction <= Profile.HeavyDamageThreshold)
    {
        return EMachineDamageStage::Heavy;
    }

    if (DurabilityFraction <= Profile.LightDamageThreshold)
    {
        return EMachineDamageStage::Light;
    }

    return EMachineDamageStage::Pristine;
}

bool UMachineDamageComponent::ApplyDamage(
    const FMachineDamageRequest& Request,
    FMachineDamageResult& OutResult,
    FString& OutError
)
{
    OutResult = FMachineDamageResult();
    OutError.Reset();

    if (!Request.NodeID.IsValid())
    {
        OutError = TEXT("Node ID is invalid.");
        return false;
    }

    if (!FMath::IsFinite(Request.RawDamage) ||
        Request.RawDamage <= 0.0f)
    {
        OutError = TEXT("Raw damage must be finite and positive.");
        return false;
    }

    FMachinePartDamageState* State =
        PartDamageStates.Find(Request.NodeID);

    if (State == nullptr)
    {
        OutError = TEXT("Machine part is not registered.");
        return false;
    }

    const FMachineDamageProfile* Profile =
        PartDamageProfiles.Find(Request.NodeID);

    if (Profile == nullptr)
    {
        OutError = TEXT("Damage profile was not found.");
        return false;
    }

    float Resistance = 0.0f;

    if (!ResolveDamageResistance(
        *Profile,
        Request.DamageType,
        Resistance))
    {
        OutError = TEXT("Damage type is invalid.");
        return false;
    }

    // Store the state before applying damage.
    OutResult.NodeID = Request.NodeID;
    OutResult.DamageType = Request.DamageType;
    OutResult.RawDamage = Request.RawDamage;
    OutResult.AppliedResistance = Resistance;
    OutResult.PreviousDurability = State->CurrentDurability;
    OutResult.PreviousStage = State->DamageStage;

    // Evaluate directional impact before changing durability.
    if (!EvaluateImpact(
        Request,
        *Profile,
        OutResult,
        OutError))
   {
    OutResult = FMachineDamageResult();
    return false;
   }

// Calculate damage after resistance and impact angle.
OutResult.EffectiveDamage =
    Request.RawDamage *
    (1.0f - Resistance) *
    OutResult.AngleDamageMultiplier;

    // Prevent durability from dropping below zero.
    State->CurrentDurability = FMath::Clamp(
        State->CurrentDurability -
            OutResult.EffectiveDamage,
        0.0f,
        State->MaxDurability
    );

    // Determine the new damage stage.
    State->DamageStage = CalculateDamageStage(
        *State,
        *Profile
    );

    // Store the final damage result.
    OutResult.NewDurability = State->CurrentDurability;
    OutResult.NewStage = State->DamageStage;

    OutResult.AppliedDamage =
        OutResult.PreviousDurability -
        OutResult.NewDurability;

    OutResult.bStageChanged =
        OutResult.PreviousStage != OutResult.NewStage;

    OutResult.bPartDestroyed =
        State->IsDestroyed();

    return true;
}

bool UMachineDamageComponent::EvaluateImpact(
    const FMachineDamageRequest& Request,
    const FMachineDamageProfile& Profile,
    FMachineDamageResult& OutResult,
    FString& OutError
) const
{
    OutResult.bImpactAngleEvaluated = false;
    OutResult.ImpactAngleDegrees = 0.0f;
    OutResult.AngleDamageMultiplier = 1.0f;
    OutResult.bRicochet = false;

    // Electrical damage ignores directional impact.
    if (Request.DamageType == EMachineDamageType::Electrical)
    {
        return true;
    }

    // Preserve standard damage behavior when angle data is unavailable.
    if (!Profile.bUseImpactAngle || !Request.bHasImpactData)
    {
        return true;
    }

    if (Request.ImpactDirection.ContainsNaN() ||
        Request.ImpactNormal.ContainsNaN())
    {
        OutError = TEXT("Impact vectors must be finite.");
        return false;
    }

    const FVector Direction =
        Request.ImpactDirection.GetSafeNormal();

    const FVector Normal =
        Request.ImpactNormal.GetSafeNormal();

    if (Direction.IsNearlyZero() ||
        Normal.IsNearlyZero())
    {
        OutError = TEXT("Impact vectors must be non-zero.");
        return false;
    }

    const double Alignment =
        FVector::DotProduct(-Direction, Normal);

    // Reject directions pointing away from the surface.
    if (Alignment < -KINDA_SMALL_NUMBER)
    {
        OutError = TEXT("Impact direction points away from the surface.");
        return false;
    }

    const double ClampedAlignment =
        FMath::Clamp(Alignment, 0.0, 1.0);

    OutResult.ImpactAngleDegrees =
        static_cast<float>(
            FMath::RadiansToDegrees(
                FMath::Acos(ClampedAlignment)
            )
        );

    OutResult.bImpactAngleEvaluated = true;

    // Configurable gameplay ricochet rule.
    if (Profile.bCanRicochet &&
        OutResult.ImpactAngleDegrees >= Profile.RicochetAngleDegrees)
    {
        OutResult.bRicochet = true;

        OutResult.AngleDamageMultiplier =
            Profile.RicochetDamageMultiplier;

        return true;
    }

    const float AngleMultiplier = FMath::Pow(
        static_cast<float>(ClampedAlignment),
        Profile.AngleDamageExponent
    );

    OutResult.AngleDamageMultiplier = FMath::Clamp(
        AngleMultiplier,
        Profile.MinimumAngleDamageMultiplier,
        1.0f
    );

    return true;
}

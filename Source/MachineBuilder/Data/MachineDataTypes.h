
#pragma once

#include "CoreMinimal.h"
#include "UObject/PrimaryAssetId.h"
#include "Identity/MachineIdentityTypes.h"
#include "MachineDataTypes.generated.h"

UENUM(BlueprintType)
enum class EMachinePartCategory : uint8
{
    Structural,
    Mechanical,
    Electrical,
    Control,
    Propulsion
};

UENUM(BlueprintType)
enum class EConnectionType : uint8
{
    Structural,
    Fixed,
    Revolute,
    Prismatic,
    BallSocket,
    Electrical,
    Data
};
UENUM(BlueprintType)
enum class EMachineDamageType : uint8
{
    Penetration,
    Fragmentation,
    Electrical
};

UENUM(BlueprintType)
enum class EMachineDamageStage : uint8
{
    Pristine,
    Light,
    Heavy,
    Destroyed
};

USTRUCT(BlueprintType)
struct FMachineDamageProfile
{
    GENERATED_BODY()

    // Maximum durability of this part.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
    float MaxDurability = 100.0f;

    // Resistance values: 0 = no resistance, 1 = immune.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
    float PenetrationResistance = 0.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
    float FragmentationResistance = 0.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
    float ElectricalResistance = 0.0f;

    // Thresholds based on remaining durability fraction.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
    float LightDamageThreshold = 0.75f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
    float HeavyDamageThreshold = 0.50f;


    // Enables angle-dependent damage calculation.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage|Impact")
    bool bUseImpactAngle = false;

    // Enables ricochet behavior.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage|Ricochet")
    bool bCanRicochet = false;

    // Minimum impact angle required for ricochet.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage|Ricochet",
    meta = (ClampMin = "0.0", ClampMax = "90.0"))
    float RicochetAngleDegrees = 70.0f;

    // Fraction of damage retained after ricochet.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage|Ricochet",
    meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float RicochetDamageMultiplier = 0.05f;

    // Minimum damage multiplier for angled impacts.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage|Impact",
    meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float MinimumAngleDamageMultiplier = 0.25f;

    // Controls the angle damage response curve.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage|Impact",
    meta = (ClampMin = "0.01"))
    float AngleDamageExponent = 1.0f;

};

USTRUCT(BlueprintType)
struct FMachineAttachmentPoint
{
    GENERATED_BODY()

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Connections")
    FName SocketName = NAME_None;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Connections")
    FTransform LocalTransform = FTransform::Identity;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Connections")
    EConnectionType ConnectionType = EConnectionType::Structural;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Connections")
    float SnapRadius = 25.0f;
};

USTRUCT(BlueprintType)
struct FMachineSocketSnapshot
{
    GENERATED_BODY()

    UPROPERTY()
    FName SocketName = NAME_None;

    UPROPERTY()
    EConnectionType ConnectionType = EConnectionType::Structural;

    UPROPERTY()
    FTransform LocalTransform = FTransform::Identity;

    UPROPERTY()
    float SnapRadius = 25.0f;
};

USTRUCT(BlueprintType)
struct FMachineNode
{
    GENERATED_BODY()

    UPROPERTY()
    FGuid NodeID;

    UPROPERTY()
    FPrimaryAssetId PartDefinitionID;

    // Persistent catalogue identity.
    UPROPERTY()
    FMachinePartDefinitionIdentity DefinitionIdentity;

    UPROPERTY()
    FTransform RelativeTransform = FTransform::Identity;

    UPROPERTY()
    TArray<FMachineSocketSnapshot> Sockets;
};

USTRUCT(BlueprintType)
struct FMachineEdge
{
    GENERATED_BODY()

    UPROPERTY()
    FGuid ConnectionID;

    UPROPERTY()
    FGuid NodeA;

    UPROPERTY()
    FGuid NodeB;

    UPROPERTY()
    FName SocketA = NAME_None;

    UPROPERTY()
    FName SocketB = NAME_None;

    UPROPERTY()
    EConnectionType ConnectionType = EConnectionType::Structural;
};

USTRUCT(BlueprintType)
struct FMachineHitRecord
{
    GENERATED_BODY()

    // Unique identifier of this impact record.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage|Impact")
    FGuid HitID;

    // Graph node identifying the damaged machine part.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage|Impact")
    FGuid NodeID;

    // Impact position relative to the machine part.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage|Impact")
    FVector LocalPosition = FVector::ZeroVector;

    // Impact surface normal in local space.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage|Impact")
    FVector LocalNormal = FVector::UpVector;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage|Impact")
    EMachineDamageType DamageType = EMachineDamageType::Penetration;

    // Gameplay-defined impact strength.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage|Impact")
    float HitStrength = 1.0f;

    // Impact radius in Unreal units (centimeters).
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage|Impact")
    float HitRadius = 10.0f;
};
// Runtime durability state of an individual machine part.
USTRUCT(BlueprintType)
struct FMachinePartDamageState
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
    FGuid NodeID;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
    float MaxDurability = 0.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
    float CurrentDurability = 0.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
    EMachineDamageStage DamageStage = EMachineDamageStage::Pristine;

    float GetDurabilityFraction() const
    {
        return MaxDurability > 0.0f
            ? FMath::Clamp(CurrentDurability / MaxDurability, 0.0f, 1.0f)
            : 0.0f;
    }

    bool IsDestroyed() const
    {
        return DamageStage == EMachineDamageStage::Destroyed;
    }
};
// Request to apply gameplay damage to a machine part.
USTRUCT(BlueprintType)
struct FMachineDamageRequest
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
    FGuid NodeID;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
    EMachineDamageType DamageType = EMachineDamageType::Penetration;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
    float RawDamage = 0.0f;


// Whether directional impact data is available.
UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Impact")
bool bHasImpactData = false;

// Incoming impact direction in world space.
UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Impact")
FVector ImpactDirection = FVector::ZeroVector;

// Surface normal at the impact location in world space.
UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Impact")
FVector ImpactNormal = FVector::ZeroVector;

};
// Result of applying damage to a machine part.
USTRUCT(BlueprintType)
struct FMachineDamageResult
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
    FGuid NodeID;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
    EMachineDamageType DamageType = EMachineDamageType::Penetration;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
    float RawDamage = 0.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
    float AppliedResistance = 0.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
    float EffectiveDamage = 0.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
    float AppliedDamage = 0.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
    float PreviousDurability = 0.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
    float NewDurability = 0.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
    EMachineDamageStage PreviousStage = EMachineDamageStage::Pristine;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
    EMachineDamageStage NewStage = EMachineDamageStage::Pristine;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
    bool bStageChanged = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
    bool bPartDestroyed = false;

    // Whether impact angle calculation was performed.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage|Impact")
    bool bImpactAngleEvaluated = false;

    // Calculated impact angle relative to the surface normal.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage|Impact")
    float ImpactAngleDegrees = 0.0f;

    // Damage multiplier resulting from the impact angle.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage|Impact")
    float AngleDamageMultiplier = 1.0f;

    // Whether the impact resulted in a ricochet.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage|Ricochet")
    bool bRicochet = false;

};

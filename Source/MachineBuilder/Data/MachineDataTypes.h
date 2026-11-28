
#pragma once

#include "CoreMinimal.h"
#include "UObject/PrimaryAssetId.h"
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

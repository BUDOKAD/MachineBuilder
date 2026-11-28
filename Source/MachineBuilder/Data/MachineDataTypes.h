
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

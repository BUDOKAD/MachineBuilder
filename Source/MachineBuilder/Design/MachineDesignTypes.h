
#pragma once

#include "CoreMinimal.h"
#include "Identity/MachineIdentityTypes.h"
#include "Data/MachineDataTypes.h"
#include "MachineDesignTypes.generated.h"

/**
 * A part placed within a machine design.
 *
 * This structure contains design-time data only.
 * It does not represent a physical runtime part.
 */
USTRUCT(BlueprintType)
struct MACHINEBUILDER_API FMachineDesignNode
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Design")
    FGuid DesignNodeID;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Design")
    FMachinePartDefinitionIdentity DefinitionIdentity;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Design")
    FTransform RelativeTransform = FTransform::Identity;
};

/**
 * A connection between two attachment points
 * within a machine design.
 */
USTRUCT(BlueprintType)
struct MACHINEBUILDER_API FMachineDesignConnection
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Design")
    FGuid DesignConnectionID;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Design")
    FGuid NodeA;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Design")
    FGuid NodeB;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Design")
    FName SocketA = NAME_None;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Design")
    FName SocketB = NAME_None;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Design")
    EConnectionType ConnectionType =
        EConnectionType::Structural;
};

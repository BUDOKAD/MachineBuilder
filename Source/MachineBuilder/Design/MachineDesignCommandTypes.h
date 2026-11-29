
#pragma once

#include "CoreMinimal.h"
#include "Design/MachineDesignTypes.h"
#include "MachineDesignCommandTypes.generated.h"

/**
 * Supported design-time editing operations.
 */
UENUM(BlueprintType)
enum class EMachineDesignCommandType : uint8
{
    AddNode,
    RemoveNode,
    UpdateNodeTransform,
    AddConnection,
    RemoveConnection,
    SetDisplayName,
    SetDescription
};

/**
 * Describes a requested modification of a machine design.
 *
 * A command contains data only and does not modify
 * a design until executed by the design operations API.
 */
USTRUCT(BlueprintType)
struct MACHINEBUILDER_API FMachineDesignCommand
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Design|Command")
    EMachineDesignCommandType CommandType =
        EMachineDesignCommandType::AddNode;

    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Design|Command")
    FGuid TargetID;

    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Design|Command")
    FMachineDesignNode Node;

    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Design|Command")
    FMachineDesignConnection Connection;

    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Design|Command")
    FTransform Transform = FTransform::Identity;

    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Design|Command")
    FString TextValue;

    static FMachineDesignCommand MakeAddNode(
        const FMachinePartDefinitionIdentity& Definition,
        const FTransform& RelativeTransform =
            FTransform::Identity
    )
    {
        FMachineDesignCommand Command;

        Command.CommandType =
            EMachineDesignCommandType::AddNode;

        Command.Node.DesignNodeID = FGuid::NewGuid();

        Command.Node.DefinitionIdentity = Definition;

        Command.Node.RelativeTransform = RelativeTransform;

        return Command;
    }

    static FMachineDesignCommand MakeRemoveNode(
        const FGuid& DesignNodeID
    )
    {
        FMachineDesignCommand Command;

        Command.CommandType =
            EMachineDesignCommandType::RemoveNode;

        Command.TargetID = DesignNodeID;

        return Command;
    }

    static FMachineDesignCommand MakeUpdateNodeTransform(
        const FGuid& DesignNodeID,
        const FTransform& NewTransform
    )
    {
        FMachineDesignCommand Command;

        Command.CommandType =
            EMachineDesignCommandType::UpdateNodeTransform;

        Command.TargetID = DesignNodeID;
        Command.Transform = NewTransform;

        return Command;
    }

    static FMachineDesignCommand MakeAddConnection(
        const FGuid& NodeA,
        FName SocketA,
        const FGuid& NodeB,
        FName SocketB,
        EConnectionType ConnectionType
    )
    {
        FMachineDesignCommand Command;

        Command.CommandType =
            EMachineDesignCommandType::AddConnection;

        Command.Connection.DesignConnectionID =
            FGuid::NewGuid();

        Command.Connection.NodeA = NodeA;
        Command.Connection.NodeB = NodeB;

        Command.Connection.SocketA = SocketA;
        Command.Connection.SocketB = SocketB;

        Command.Connection.ConnectionType =
            ConnectionType;

        return Command;
    }

    static FMachineDesignCommand MakeRemoveConnection(
        const FGuid& DesignConnectionID
    )
    {
        FMachineDesignCommand Command;

        Command.CommandType =
            EMachineDesignCommandType::RemoveConnection;

        Command.TargetID = DesignConnectionID;

        return Command;
    }

    static FMachineDesignCommand MakeSetDisplayName(
        const FString& NewName
    )
    {
        FMachineDesignCommand Command;

        Command.CommandType =
            EMachineDesignCommandType::SetDisplayName;

        Command.TextValue = NewName;

        return Command;
    }

    static FMachineDesignCommand MakeSetDescription(
        const FString& NewDescription
    )
    {
        FMachineDesignCommand Command;

        Command.CommandType =
            EMachineDesignCommandType::SetDescription;

        Command.TextValue = NewDescription;

        return Command;
    }
};

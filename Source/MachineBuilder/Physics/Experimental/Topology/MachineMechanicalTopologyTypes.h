#pragma once

#include "CoreMinimal.h"
#include "Design/MachineDesignTypes.h"
#include "Design/MachineDesignValidationTypes.h"

// Experimental, non-persistent C++ contract. No Chaos objects or runtime state.
namespace MachinePhysicsExperimental
{
    enum class EMechanicalConnectionClass : uint8
    {
        Invalid,
        Rigid,
        Articulated,
        NonMechanical
    };

    inline EMechanicalConnectionClass ClassifyConnection(EConnectionType Type)
    {
        switch (Type)
        {
            case EConnectionType::Structural:
            case EConnectionType::Fixed:
                return EMechanicalConnectionClass::Rigid;
            case EConnectionType::Revolute:
            case EConnectionType::Prismatic:
            case EConnectionType::BallSocket:
                return EMechanicalConnectionClass::Articulated;
            case EConnectionType::Electrical:
            case EConnectionType::Data:
                return EMechanicalConnectionClass::NonMechanical;
            default:
                return EMechanicalConnectionClass::Invalid;
        }
    }

    struct FMechanicalRigidGroup
    {
        // Snapshot-local key: smallest member GUID (lexicographic A/B/C/D).
        // Not a persistent group ID; may change when membership changes.
        FGuid GroupKey;
        TArray<FGuid> NodeIDs;
        TArray<FGuid> RigidConnectionIDs;
    };

    struct FMechanicalArticulation
    {
        // Retain authored connection identity, endpoints, sockets and type.
        FMachineDesignConnection Connection;
        FGuid GroupA;
        FGuid GroupB;
    };

    struct FMechanicalTopology
    {
        FMachineDesignIdentity SourceIdentity;
        TArray<FMechanicalRigidGroup> RigidGroups;
        TMap<FGuid, FGuid> NodeToGroup;
        TArray<FMechanicalArticulation> Articulations;
        TArray<FMachineDesignConnection> NonMechanicalConnections;
        // Arrays sorted by GUID; map iteration order is not contractual.
    };

    enum class EMechanicalTopologyStatus : uint8
    {
        NotExecuted,
        Success,
        SuccessWithWarnings,
        InvalidExecutionThread,
        InvalidDesign,
        ArticulationInsideRigidGroup
    };

    struct FMechanicalTopologyResult
    {
        EMechanicalTopologyStatus Status = EMechanicalTopologyStatus::NotExecuted;
        FText Message;
        FMachineDesignValidationReport ValidationReport;
        FGuid ConflictConnectionID;

        bool IsSuccess() const
        {
            return Status == EMechanicalTopologyStatus::Success ||
                Status == EMechanicalTopologyStatus::SuccessWithWarnings;
        }
    };
}

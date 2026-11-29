
#pragma once

#include "CoreMinimal.h"
#include "Design/MachineDesignTypes.h"
#include "MachineDesign.generated.h"

class FMachineDesignOperations;

/**
 * Independent design-time representation of a machine.
 *
 * Contains no actors, components, physics bodies
 * or runtime damage state.
 */
USTRUCT(BlueprintType)
struct MACHINEBUILDER_API FMachineDesign
{
    GENERATED_BODY()

public:

    static constexpr int32 CurrentSchemaVersion = 1;

    /**
     * Creates a new empty machine design.
     */
    static FMachineDesign CreateNew(
        const FString& InDisplayName = TEXT("Untitled Machine")
    );

    bool HasValidIdentity() const;

    bool IsEmpty() const;

    int32 GetSchemaVersion() const;

    const FMachineDesignIdentity& GetIdentity() const;

    const FGuid& GetParentRevisionID() const;

    const FString& GetDisplayName() const;

    const FString& GetDescription() const;

    const TArray<FMachineDesignNode>& GetNodes() const;

    const TArray<FMachineDesignConnection>& GetConnections() const;

    int32 GetNodeCount() const;

    int32 GetConnectionCount() const;

    bool HasNode(const FGuid& DesignNodeID) const;

    bool HasConnection(const FGuid& DesignConnectionID) const;

    const FMachineDesignNode* FindNode(
        const FGuid& DesignNodeID
    ) const;

    const FMachineDesignConnection* FindConnection(
        const FGuid& DesignConnectionID
    ) const;

    TArray<FMachineDesignConnection> GetConnectionsForNode(
        const FGuid& DesignNodeID
    ) const;

private:

    friend class FMachineDesignOperations;
    friend class FMachineDesignRestoration;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Design",
        meta = (AllowPrivateAccess = "true")
    )
    int32 SchemaVersion = CurrentSchemaVersion;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Design|Identity",
        meta = (AllowPrivateAccess = "true")
    )
    FMachineDesignIdentity Identity;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Design|Identity",
        meta = (AllowPrivateAccess = "true")
    )
    FGuid ParentRevisionID;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Design|Metadata",
        meta = (AllowPrivateAccess = "true")
    )
    FString DisplayName;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Design|Metadata",
        meta = (AllowPrivateAccess = "true")
    )
    FString Description;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Design|Topology",
        meta = (AllowPrivateAccess = "true")
    )
    TArray<FMachineDesignNode> Nodes;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Design|Topology",
        meta = (AllowPrivateAccess = "true")
    )
    TArray<FMachineDesignConnection> Connections;
};

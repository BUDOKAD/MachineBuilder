
#include "Design/MachineDesign.h"

FMachineDesign FMachineDesign::CreateNew(
    const FString& InDisplayName
)
{
    FMachineDesign Design;

    Design.SchemaVersion = CurrentSchemaVersion;

    Design.Identity.MachineDesignID = FGuid::NewGuid();
    Design.Identity.RevisionID = FGuid::NewGuid();

    Design.ParentRevisionID.Invalidate();

    Design.DisplayName = InDisplayName.TrimStartAndEnd();

    if (Design.DisplayName.IsEmpty())
    {
        Design.DisplayName = TEXT("Untitled Machine");
    }

    return Design;
}

bool FMachineDesign::HasValidIdentity() const
{
    return Identity.IsValid();
}

bool FMachineDesign::IsEmpty() const
{
    return Nodes.IsEmpty() && Connections.IsEmpty();
}

int32 FMachineDesign::GetSchemaVersion() const
{
    return SchemaVersion;
}

const FMachineDesignIdentity&
FMachineDesign::GetIdentity() const
{
    return Identity;
}

const FGuid& FMachineDesign::GetParentRevisionID() const
{
    return ParentRevisionID;
}

const FString& FMachineDesign::GetDisplayName() const
{
    return DisplayName;
}

const FString& FMachineDesign::GetDescription() const
{
    return Description;
}

const TArray<FMachineDesignNode>&
FMachineDesign::GetNodes() const
{
    return Nodes;
}

const TArray<FMachineDesignConnection>&
FMachineDesign::GetConnections() const
{
    return Connections;
}

int32 FMachineDesign::GetNodeCount() const
{
    return Nodes.Num();
}

int32 FMachineDesign::GetConnectionCount() const
{
    return Connections.Num();
}

bool FMachineDesign::HasNode(
    const FGuid& DesignNodeID
) const
{
    return FindNode(DesignNodeID) != nullptr;
}

bool FMachineDesign::HasConnection(
    const FGuid& DesignConnectionID
) const
{
    return FindConnection(DesignConnectionID) != nullptr;
}

const FMachineDesignNode* FMachineDesign::FindNode(
    const FGuid& DesignNodeID
) const
{
    if (!DesignNodeID.IsValid())
    {
        return nullptr;
    }

    return Nodes.FindByPredicate(
        [&DesignNodeID](const FMachineDesignNode& Node)
        {
            return Node.DesignNodeID == DesignNodeID;
        }
    );
}

const FMachineDesignConnection*
FMachineDesign::FindConnection(
    const FGuid& DesignConnectionID
) const
{
    if (!DesignConnectionID.IsValid())
    {
        return nullptr;
    }

    return Connections.FindByPredicate(
        [&DesignConnectionID](
            const FMachineDesignConnection& Connection)
        {
            return Connection.DesignConnectionID ==
                   DesignConnectionID;
        }
    );
}

TArray<FMachineDesignConnection>
FMachineDesign::GetConnectionsForNode(
    const FGuid& DesignNodeID
) const
{
    TArray<FMachineDesignConnection> Result;

    if (!HasNode(DesignNodeID))
    {
        return Result;
    }

    for (const FMachineDesignConnection& Connection : Connections)
    {
        if (Connection.NodeA == DesignNodeID ||
            Connection.NodeB == DesignNodeID)
        {
            Result.Add(Connection);
        }
    }

    return Result;
}

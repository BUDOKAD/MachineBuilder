
#include "Graph/MachineDesignGraphAdapter.h"

#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"
#include "Design/MachineDesignOperations.h"
#include "Design/MachineDesignValidator.h"
#include "UObject/UObjectGlobals.h"

bool FMachineDesignGraphAdapter::BuildGraphFromDesign(
    const FMachineDesign& Design,
    const FMachinePartRegistry& Registry,
    TStrongObjectPtr<UMachineGraphComponent>& OutGraph,
    FString& OutError
)
{
    OutError.Reset();

    if (!IsInGameThread())
    {
        OutError =
            TEXT("Graph conversion requires the game thread.");

        return false;
    }

    // Validate the source design before creating any graph.
    const FMachineDesignValidationReport Report =
        FMachineDesignValidator::Validate(
            Design,
            Registry
        );

    if (Report.HasErrors())
    {
        for (const FMachineDesignValidationIssue& Issue :
             Report.GetIssues())
        {
            if (Issue.Severity ==
                EMachineDesignValidationSeverity::Error)
            {
                if (!OutError.IsEmpty())
                {
                    OutError += TEXT("\n");
                }

                OutError += Issue.Message.ToString();
            }
        }

        return false;
    }

    // Missing definitions are acceptable in design data,
    // but prevent complete graph reconstruction.

    if (Report.HasIssue(
        EMachineDesignValidationCode::MissingPartDefinition))
    {
        OutError =
            TEXT("Graph conversion requires all part definitions to be available.");

        for (const FMachineDesignValidationIssue& Issue :
             Report.GetIssues())
        {
            if (Issue.Code ==
                EMachineDesignValidationCode::MissingPartDefinition)
            {
                OutError += FString::Printf(
                    TEXT("\nMissing definition for node %s."),
                    *Issue.DesignNodeID.ToString()
                );
            }
        }

        return false;
    }

    // Create an independent candidate.
    // Never modify the caller's existing graph.
    TStrongObjectPtr<UMachineGraphComponent> Candidate(
        NewObject<UMachineGraphComponent>(
            GetTransientPackage(),
            NAME_None,
            RF_Transient
        )
    );

    if (!IsValid(Candidate.Get()))
    {
        OutError =
            TEXT("Failed to create graph candidate.");

        return false;
    }

    // Reconstruct every design node.
    for (const FMachineDesignNode& Node :
         Design.GetNodes())
    {
        UMachinePartDefinition* Definition =
            Registry.FindDefinition(
                Node.DefinitionIdentity
            );

        if (!IsValid(Definition))
        {
            OutError = FString::Printf(
                TEXT("Missing definition for node %s."),
                *Node.DesignNodeID.ToString()
            );

            return false;
        }

        if (!Candidate->AddNodeWithID(
            Definition,
            Node.RelativeTransform,
            Node.DesignNodeID,
            OutError))
        {
            OutError = FString::Printf(
                TEXT("Failed to reconstruct node %s: %s"),
                *Node.DesignNodeID.ToString(),
                *OutError
            );

            return false;
        }
    }

    // All nodes must exist before reconstructing edges.
    for (const FMachineDesignConnection& Connection :
         Design.GetConnections())
    {
        if (!Candidate->AddEdgeWithID(
            Connection.NodeA,
            Connection.SocketA,
            Connection.NodeB,
            Connection.SocketB,
            Connection.ConnectionType,
            Connection.DesignConnectionID,
            OutError))
        {
            OutError = FString::Printf(
                TEXT("Failed to reconstruct connection %s: %s"),
                *Connection.DesignConnectionID.ToString(),
                *OutError
            );

            return false;
        }
    }

    // Validate the reconstructed graph.
    TArray<FString> GraphErrors;

    if (!Candidate->ValidateGraph(GraphErrors))
    {
        OutError =
            FormatValidationErrors(GraphErrors);

        return false;
    }

    if (Candidate->GetNodeCount() != Design.GetNodeCount() ||
        Candidate->GetEdgeCount() != Design.GetConnectionCount())
    {
        OutError =
            TEXT("Reconstructed graph topology count mismatch.");

        return false;
    }

    // Publish only after successful reconstruction.
    OutGraph = MoveTemp(Candidate);

    return true;
}

bool FMachineDesignGraphAdapter::BuildDesignFromGraph(
    const UMachineGraphComponent& Graph,
    const FMachinePartRegistry& Registry,
    const FString& DisplayName,
    FMachineDesign& OutDesign,
    FString& OutError
)
{
    OutError.Reset();

    if (!IsInGameThread())
    {
        OutError =
            TEXT("Design conversion requires the game thread.");

        return false;
    }

    if (!IsValid(&Graph))
    {
        OutError =
            TEXT("Source graph is invalid.");

        return false;
    }

    TArray<FString> GraphErrors;

    if (!Graph.ValidateGraph(GraphErrors))
    {
        OutError =
            FormatValidationErrors(GraphErrors);

        return false;
    }

    // The graph does not store a design family
    // or revision identity.
    FMachineDesign Candidate =
        FMachineDesign::CreateNew(DisplayName);

    TArray<FMachineDesignCommand> Commands;

    Commands.Reserve(
        Graph.GetNodeCount() +
        Graph.GetEdgeCount()
    );

    // Convert graph nodes into design commands.
    for (const FMachineNode& Node :
         Graph.GetNodes())
    {
        if (!Node.DefinitionIdentity.IsValid())
        {
            OutError = FString::Printf(
                TEXT("Node %s has no persistent definition identity."),
                *Node.NodeID.ToString()
            );

            return false;
        }

        const UMachinePartDefinition* Definition =
            Registry.FindDefinition(
                Node.DefinitionIdentity
            );

        if (!IsValid(Definition))
        {
            OutError = FString::Printf(
                TEXT("Definition for node %s is unavailable."),
                *Node.NodeID.ToString()
            );

            return false;
        }

        // Ensure that the existing socket snapshot still
        // matches the requested catalogue definition.
        if (Node.Sockets.Num() !=
            Definition->AttachmentPoints.Num())
        {
            OutError = FString::Printf(
                TEXT("Socket snapshot mismatch for node %s."),
                *Node.NodeID.ToString()
            );

            return false;
        }

        for (const FMachineSocketSnapshot& Socket :
             Node.Sockets)
        {
            FMachineAttachmentPoint Point;

            if (!Definition->FindAttachmentPoint(
                    Socket.SocketName,
                    Point) ||
                Socket.ConnectionType != Point.ConnectionType ||
                !Socket.LocalTransform.Equals(
                    Point.LocalTransform) ||
                !FMath::IsNearlyEqual(
                    Socket.SnapRadius,
                    Point.SnapRadius))
            {
                OutError = FString::Printf(
                    TEXT("Socket snapshot mismatch for node %s, socket %s."),
                    *Node.NodeID.ToString(),
                    *Socket.SocketName.ToString()
                );

                return false;
            }
        }

        // Construct the command directly to preserve IDs.
        FMachineDesignCommand Command;

        Command.CommandType =
            EMachineDesignCommandType::AddNode;

        Command.Node.DesignNodeID =
            Node.NodeID;

        Command.Node.DefinitionIdentity =
            Node.DefinitionIdentity;

        Command.Node.RelativeTransform =
            Node.RelativeTransform;

        Commands.Add(MoveTemp(Command));
    }

    // Convert graph edges into design commands.
    for (const FMachineEdge& Edge :
         Graph.GetEdges())
    {
        FMachineDesignCommand Command;

        Command.CommandType =
            EMachineDesignCommandType::AddConnection;

        Command.Connection.DesignConnectionID =
            Edge.ConnectionID;

        Command.Connection.NodeA =
            Edge.NodeA;

        Command.Connection.NodeB =
            Edge.NodeB;

        Command.Connection.SocketA =
            Edge.SocketA;

        Command.Connection.SocketB =
            Edge.SocketB;

        Command.Connection.ConnectionType =
            Edge.ConnectionType;

        Commands.Add(MoveTemp(Command));
    }

    // Empty graphs are valid design drafts.
    if (!Commands.IsEmpty())
    {
        const FMachineDesignOperationResult Result =
            FMachineDesignOperations::ExecuteTransaction(
                Candidate,
                Commands,
                Registry
            );

        if (!Result.IsSuccess())
        {
            OutError = Result.Message.ToString();

            for (const FMachineDesignValidationIssue& Issue :
                 Result.ValidationReport.GetIssues())
            {
                if (Issue.Severity ==
                    EMachineDesignValidationSeverity::Error)
                {
                    OutError += TEXT("\n");
                    OutError += Issue.Message.ToString();
                }
            }

            return false;
        }
    }

    const FMachineDesignValidationReport Report =
        FMachineDesignValidator::Validate(
            Candidate,
            Registry
        );

    if (Report.HasErrors() ||
        Report.HasIssue(
            EMachineDesignValidationCode::MissingPartDefinition))
    {
        OutError =
            TEXT("Converted design failed final validation.");

        return false;
    }

    if (Candidate.GetNodeCount() != Graph.GetNodeCount() ||
        Candidate.GetConnectionCount() != Graph.GetEdgeCount())
    {
        OutError =
            TEXT("Converted design topology count mismatch.");

        return false;
    }

    // Publish only after successful conversion.
    OutDesign = MoveTemp(Candidate);

    return true;
}

FString FMachineDesignGraphAdapter::FormatValidationErrors(
    const TArray<FString>& Errors
)
{
    if (Errors.IsEmpty())
    {
        return TEXT("Graph validation failed.");
    }

    return FString::Join(Errors, TEXT("\n"));
}

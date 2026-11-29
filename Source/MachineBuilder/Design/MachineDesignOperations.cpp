
#include "Design/MachineDesignOperations.h"
#include "Design/MachineDesignValidator.h"
#include "Catalogue/MachinePartRegistry.h"

#define LOCTEXT_NAMESPACE "MachineDesignOperations"

FMachineDesignOperationResult
FMachineDesignOperations::ExecuteCommand(
    FMachineDesign& Design,
    const FMachineDesignCommand& Command,
    const FMachinePartRegistry& Registry
)
{
    TArray<FMachineDesignCommand> Commands;

    Commands.Add(Command);

    return ExecuteTransaction(
        Design,
        Commands,
        Registry
    );
}

FMachineDesignOperationResult
FMachineDesignOperations::ExecuteTransaction(
    FMachineDesign& Design,
    const TArray<FMachineDesignCommand>& Commands,
    const FMachinePartRegistry& Registry
)
{
    FMachineDesignOperationResult Result;

    using Status = EMachineDesignOperationStatus;

    if (!IsInGameThread())
    {
        Fail(
            Result,
            Status::InvalidCommand,
            LOCTEXT(
                "InvalidExecutionThread",
                "Design operations must execute on the game thread."
            )
        );

        return Result;
    }

    if (Commands.IsEmpty())
    {
        Fail(
            Result,
            Status::EmptyTransaction,
            LOCTEXT(
                "EmptyTransaction",
                "The transaction contains no commands."
            )
        );

        return Result;
    }

    Result.ValidationReport =
        FMachineDesignValidator::ValidateMetadata(
            Design
        );

    if (Result.ValidationReport.HasErrors())
    {
        Fail(
            Result,
            Status::InvalidDesign,
            LOCTEXT(
                "InvalidDesign",
                "The original design metadata is invalid."
            )
        );

        return Result;
    }

    // Create an independent candidate.
    // The original design remains untouched.
    FMachineDesign Candidate = Design;

    for (int32 Index = 0;
         Index < Commands.Num();
         ++Index)
    {
        if (!ApplyCommand(
            Candidate,
            Commands[Index],
            Registry,
            Result))
        {
            Result.FailedCommandIndex = Index;

            return Result;
        }
    }

    // Validate the final state of the entire transaction.
    Result.ValidationReport =
        FMachineDesignValidator::Validate(
            Candidate,
            Registry
        );

    if (Result.ValidationReport.HasErrors())
    {
        Fail(
            Result,
            Status::ValidationFailed,
            LOCTEXT(
                "ValidationFailed",
                "The resulting design failed validation."
            )
        );

        return Result;
    }

    // Commit only after every command and validation succeeds.
    Design = MoveTemp(Candidate);

    Result.Status = Status::Success;

    Result.Message = LOCTEXT(
        "TransactionSucceeded",
        "The design transaction completed successfully."
    );

    Result.FailedCommandIndex = INDEX_NONE;

    Result.AppliedCommandCount = Commands.Num();

    return Result;
}

bool FMachineDesignOperations::ApplyCommand(
    FMachineDesign& Candidate,
    const FMachineDesignCommand& Command,
    const FMachinePartRegistry& Registry,
    FMachineDesignOperationResult& OutResult
)
{
    using Type = EMachineDesignCommandType;
    using Status = EMachineDesignOperationStatus;

    switch (Command.CommandType)
    {
        // -------------------------------------------------
        // ADD NODE
        // -------------------------------------------------

        case Type::AddNode:
        {
            const FMachineDesignNode& Node =
                Command.Node;

            if (!Node.DesignNodeID.IsValid())
            {
                return Fail(
                    OutResult,
                    Status::InvalidCommand,
                    LOCTEXT(
                        "InvalidNewNodeID",
                        "The new node identifier is invalid."
                    )
                );
            }

            if (Candidate.HasNode(Node.DesignNodeID))
            {
                return Fail(
                    OutResult,
                    Status::DuplicateIdentifier,
                    LOCTEXT(
                        "DuplicateNodeID",
                        "A node with this identifier already exists."
                    )
                );
            }

            if (!Node.DefinitionIdentity.IsValid())
            {
                return Fail(
                    OutResult,
                    Status::InvalidCommand,
                    LOCTEXT(
                        "InvalidDefinitionIdentity",
                        "The part definition identity is invalid."
                    )
                );
            }

            if (!Registry.ContainsDefinition(
                Node.DefinitionIdentity))
            {
                return Fail(
                    OutResult,
                    Status::MissingDefinition,
                    LOCTEXT(
                        "MissingDefinition",
                        "The requested part definition is unavailable."
                    )
                );
            }

            Candidate.Nodes.Add(Node);

            return true;
        }

        // -------------------------------------------------
        // REMOVE NODE
        // -------------------------------------------------

        case Type::RemoveNode:
        {
            if (!Candidate.HasNode(Command.TargetID))
            {
                return Fail(
                    OutResult,
                    Status::InvalidTarget,
                    LOCTEXT(
                        "RemoveMissingNode",
                        "The requested node does not exist."
                    )
                );
            }

            // Remove every connection associated with the node.
            Candidate.Connections.RemoveAll(
                [&Command](
                    const FMachineDesignConnection& Connection)
                {
                    return
                        Connection.NodeA == Command.TargetID ||
                        Connection.NodeB == Command.TargetID;
                }
            );

            Candidate.Nodes.RemoveAll(
                [&Command](const FMachineDesignNode& Node)
                {
                    return Node.DesignNodeID ==
                           Command.TargetID;
                }
            );

            return true;
        }

        // -------------------------------------------------
        // UPDATE NODE TRANSFORM
        // -------------------------------------------------

        case Type::UpdateNodeTransform:
        {
            FMachineDesignNode* Node =
                Candidate.Nodes.FindByPredicate(
                    [&Command](const FMachineDesignNode& Item)
                    {
                        return Item.DesignNodeID ==
                               Command.TargetID;
                    }
                );

            if (Node == nullptr ||
                !Command.TargetID.IsValid())
            {
                return Fail(
                    OutResult,
                    Status::InvalidTarget,
                    LOCTEXT(
                        "TransformMissingNode",
                        "The requested node does not exist."
                    )
                );
            }

            Node->RelativeTransform = Command.Transform;

            return true;
        }

        // -------------------------------------------------
        // ADD CONNECTION
        // -------------------------------------------------

        case Type::AddConnection:
        {
            const FMachineDesignConnection& Connection =
                Command.Connection;

            if (!Connection.DesignConnectionID.IsValid())
            {
                return Fail(
                    OutResult,
                    Status::InvalidCommand,
                    LOCTEXT(
                        "InvalidNewConnectionID",
                        "The new connection identifier is invalid."
                    )
                );
            }

            if (Candidate.HasConnection(
                Connection.DesignConnectionID))
            {
                return Fail(
                    OutResult,
                    Status::DuplicateIdentifier,
                    LOCTEXT(
                        "DuplicateConnectionID",
                        "A connection with this identifier already exists."
                    )
                );
            }

            const FMachineDesignNode* NodeA =
                Candidate.FindNode(Connection.NodeA);

            const FMachineDesignNode* NodeB =
                Candidate.FindNode(Connection.NodeB);

            if (NodeA == nullptr || NodeB == nullptr)
            {
                return Fail(
                    OutResult,
                    Status::InvalidTarget,
                    LOCTEXT(
                        "ConnectionMissingNode",
                        "One or both connection nodes do not exist."
                    )
                );
            }

            // Do not create new connections to unresolved
            // part definitions.
            if (!Registry.ContainsDefinition(
                    NodeA->DefinitionIdentity) ||
                !Registry.ContainsDefinition(
                    NodeB->DefinitionIdentity))
            {
                return Fail(
                    OutResult,
                    Status::MissingDefinition,
                    LOCTEXT(
                        "ConnectionMissingDefinition",
                        "A connection endpoint has an unavailable part definition."
                    )
                );
            }

            Candidate.Connections.Add(Connection);

            return true;
        }

        // -------------------------------------------------
        // REMOVE CONNECTION
        // -------------------------------------------------

        case Type::RemoveConnection:
        {
            if (!Candidate.HasConnection(
                Command.TargetID))
            {
                return Fail(
                    OutResult,
                    Status::InvalidTarget,
                    LOCTEXT(
                        "RemoveMissingConnection",
                        "The requested connection does not exist."
                    )
                );
            }

            Candidate.Connections.RemoveAll(
                [&Command](
                    const FMachineDesignConnection& Connection)
                {
                    return Connection.DesignConnectionID ==
                           Command.TargetID;
                }
            );

            return true;
        }

        // -------------------------------------------------
        // SET DISPLAY NAME
        // -------------------------------------------------

        case Type::SetDisplayName:
        {
            const FString NewName =
                Command.TextValue.TrimStartAndEnd();

            if (NewName.IsEmpty())
            {
                return Fail(
                    OutResult,
                    Status::InvalidCommand,
                    LOCTEXT(
                        "EmptyDisplayName",
                        "The design name cannot be empty."
                    )
                );
            }

            Candidate.DisplayName = NewName;

            return true;
        }

        // -------------------------------------------------
        // SET DESCRIPTION
        // -------------------------------------------------

        case Type::SetDescription:
        {
            Candidate.Description = Command.TextValue;

            return true;
        }

        // -------------------------------------------------
        // UNKNOWN COMMAND
        // -------------------------------------------------

        default:
        {
            return Fail(
                OutResult,
                Status::InvalidCommand,
                LOCTEXT(
                    "UnknownCommand",
                    "The design command type is unsupported."
                )
            );
        }
    }
}

bool FMachineDesignOperations::Fail(
    FMachineDesignOperationResult& OutResult,
    EMachineDesignOperationStatus Status,
    const FText& Message
)
{
    OutResult.Status = Status;

    OutResult.Message = Message;

    OutResult.AppliedCommandCount = 0;

    return false;
}

#undef LOCTEXT_NAMESPACE

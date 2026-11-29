
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Design/MachineDesignOperations.h"
#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/StrongObjectPtr.h"

namespace MachineDesignOperationsTests
{
    using FCommand = FMachineDesignCommand;
    using FResult = FMachineDesignOperationResult;
    using FOperations = FMachineDesignOperations;
    using Status = EMachineDesignOperationStatus;
    using Code = EMachineDesignValidationCode;

    struct FFixture
    {
        TStrongObjectPtr<UMachinePartDefinition> Definition;

        FMachinePartRegistry Registry;

        FMachineDesign Design =
            FMachineDesign::CreateNew(TEXT("Test Machine"));

        FString SetupError;

        bool bReady = false;

        FFixture()
            : Definition(
                NewObject<UMachinePartDefinition>(
                    GetTransientPackage(),
                    NAME_None,
                    RF_Transient
                )
            )
        {
            Definition->PartID =
                FName(TEXT("OperationsTestPart"));

            Definition->MassKg = 10.0f;

            FMachineAttachmentPoint SocketA;

            SocketA.SocketName = FName(TEXT("Socket_A"));

            SocketA.ConnectionType =
                EConnectionType::Structural;

            FMachineAttachmentPoint SocketB = SocketA;

            SocketB.SocketName = FName(TEXT("Socket_B"));

            Definition->AttachmentPoints.Add(SocketA);
            Definition->AttachmentPoints.Add(SocketB);

            Definition->InitializeDefinitionIdentity();

            bReady = Registry.RegisterDefinition(
                Definition.Get(),
                SetupError
            );
        }

        FCommand MakeNode(
            const FVector& Location = FVector::ZeroVector
        ) const
        {
            return FCommand::MakeAddNode(
                Definition->GetDefinitionIdentity(),
                FTransform(Location)
            );
        }

        FCommand MakeConnection(
            const FGuid& NodeA,
            const FGuid& NodeB,
            FName SocketA = FName(TEXT("Socket_A")),
            FName SocketB = FName(TEXT("Socket_B"))
        ) const
        {
            return FCommand::MakeAddConnection(
                NodeA,
                SocketA,
                NodeB,
                SocketB,
                EConnectionType::Structural
            );
        }

        FResult Execute(const FCommand& Command)
        {
            return FOperations::ExecuteCommand(
                Design,
                Command,
                Registry
            );
        }

        FResult ExecuteBatch(
            const TArray<FCommand>& Commands
        )
        {
            return FOperations::ExecuteTransaction(
                Design,
                Commands,
                Registry
            );
        }

        bool AddTwoNodes(FGuid& OutA, FGuid& OutB)
        {
            const FCommand A = MakeNode();

            const FCommand B = MakeNode(
                FVector(100.0, 0.0, 0.0)
            );

            OutA = A.Node.DesignNodeID;
            OutB = B.Node.DesignNodeID;

            TArray<FCommand> Commands;
            Commands.Add(A);
            Commands.Add(B);

            return ExecuteBatch(Commands).IsSuccess();
        }
    };

    static bool DesignsMatch(
        const FMachineDesign& A,
        const FMachineDesign& B
    )
    {
        if (A.GetIdentity() != B.GetIdentity() ||
            A.GetSchemaVersion() != B.GetSchemaVersion() ||
            A.GetParentRevisionID() != B.GetParentRevisionID() ||
            A.GetDisplayName() != B.GetDisplayName() ||
            A.GetDescription() != B.GetDescription() ||
            A.GetNodeCount() != B.GetNodeCount() ||
            A.GetConnectionCount() != B.GetConnectionCount())
        {
            return false;
        }

        for (int32 Index = 0;
             Index < A.GetNodeCount();
             ++Index)
        {
            const FMachineDesignNode& NA =
                A.GetNodes()[Index];

            const FMachineDesignNode& NB =
                B.GetNodes()[Index];

            if (NA.DesignNodeID != NB.DesignNodeID ||
                NA.DefinitionIdentity != NB.DefinitionIdentity ||
                !NA.RelativeTransform.Equals(
                    NB.RelativeTransform))
            {
                return false;
            }
        }

        for (int32 Index = 0;
             Index < A.GetConnectionCount();
             ++Index)
        {
            const FMachineDesignConnection& CA =
                A.GetConnections()[Index];

            const FMachineDesignConnection& CB =
                B.GetConnections()[Index];

            if (CA.DesignConnectionID != CB.DesignConnectionID ||
                CA.NodeA != CB.NodeA ||
                CA.NodeB != CB.NodeB ||
                CA.SocketA != CB.SocketA ||
                CA.SocketB != CB.SocketB ||
                CA.ConnectionType != CB.ConnectionType)
            {
                return false;
            }
        }

        return true;
    }
}

// Common declaration for independent fixture-based tests.

#define MB_DESIGN_OPERATION_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineOperation##TestName##Test, \
        "MachineBuilder.Operations." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineOperation##TestName##Test::RunTest( \
        const FString& Parameters \
    )

#define MB_CREATE_FIXTURE() \
    using namespace MachineDesignOperationsTests; \
    FFixture Fixture; \
    if (!Fixture.bReady) \
    { \
        AddError(Fixture.SetupError); \
        return false; \
    }

// =========================================================
// NODES
// =========================================================

MB_DESIGN_OPERATION_TEST(AddValidNode)
{
    MB_CREATE_FIXTURE();

    const FCommand Command = Fixture.MakeNode();

    const FResult Result = Fixture.Execute(Command);

    TestTrue(TEXT("Add node succeeds"), Result.IsSuccess());

    TestEqual(
        TEXT("One command committed"),
        Result.AppliedCommandCount,
        1
    );

    TestEqual(
        TEXT("Design contains one node"),
        Fixture.Design.GetNodeCount(),
        1
    );

    const FMachineDesignNode* Node =
        Fixture.Design.FindNode(
            Command.Node.DesignNodeID
        );

    if (!TestNotNull(TEXT("Node exists"), Node))
    {
        return false;
    }

    TestTrue(
        TEXT("Node retains command identity"),
        Node->DesignNodeID == Command.Node.DesignNodeID
    );

    TestTrue(
        TEXT("Definition identity is preserved"),
        Node->DefinitionIdentity ==
        Command.Node.DefinitionIdentity
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RejectDuplicateNode)
{
    MB_CREATE_FIXTURE();

    const FCommand Command = Fixture.MakeNode();

    if (!TestTrue(
        TEXT("Initial add succeeds"),
        Fixture.Execute(Command).IsSuccess()))
    {
        return false;
    }

    const FMachineDesign Before = Fixture.Design;

    const FResult Result = Fixture.Execute(Command);

    TestTrue(
        TEXT("Duplicate identifier rejected"),
        Result.Status == Status::DuplicateIdentifier
    );

    TestEqual(
        TEXT("No commands committed"),
        Result.AppliedCommandCount,
        0
    );

    TestTrue(
        TEXT("Design is unchanged"),
        DesignsMatch(Before, Fixture.Design)
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RejectMissingDefinition)
{
    MB_CREATE_FIXTURE();

    FCommand Command = Fixture.MakeNode();

    Command.Node.DefinitionIdentity.PartDefinitionID =
        FGuid::NewGuid();

    const FResult Result = Fixture.Execute(Command);

    TestTrue(
        TEXT("Unavailable definition rejected"),
        Result.Status == Status::MissingDefinition
    );

    TestTrue(
        TEXT("Design remains empty"),
        Fixture.Design.IsEmpty()
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RejectInvalidNodeID)
{
    MB_CREATE_FIXTURE();

    FCommand Command = Fixture.MakeNode();

    Command.Node.DesignNodeID.Invalidate();

    const FResult Result = Fixture.Execute(Command);

    TestTrue(
        TEXT("Invalid node ID rejected"),
        Result.Status == Status::InvalidCommand
    );

    TestTrue(
        TEXT("Design remains empty"),
        Fixture.Design.IsEmpty()
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RemoveNodeCascade)
{
    MB_CREATE_FIXTURE();

    const FCommand A = Fixture.MakeNode();
    const FCommand B = Fixture.MakeNode();
    const FCommand C = Fixture.MakeNode();

    const FCommand AB = Fixture.MakeConnection(
        A.Node.DesignNodeID,
        B.Node.DesignNodeID
    );

    const FCommand BC = Fixture.MakeConnection(
        B.Node.DesignNodeID,
        C.Node.DesignNodeID
    );

    const FCommand AC = Fixture.MakeConnection(
        A.Node.DesignNodeID,
        C.Node.DesignNodeID,
        FName(TEXT("Socket_B")),
        FName(TEXT("Socket_A"))
    );

    TArray<FCommand> Commands = { A, B, C, AB, BC, AC };

    if (!TestTrue(
        TEXT("Initial topology is valid"),
        Fixture.ExecuteBatch(Commands).IsSuccess()))
    {
        return false;
    }

    const FResult Result = Fixture.Execute(
        FCommand::MakeRemoveNode(B.Node.DesignNodeID)
    );

    TestTrue(TEXT("Removal succeeds"), Result.IsSuccess());

    TestEqual(
        TEXT("Two nodes remain"),
        Fixture.Design.GetNodeCount(),
        2
    );

    TestEqual(
        TEXT("One unrelated connection remains"),
        Fixture.Design.GetConnectionCount(),
        1
    );

    TestFalse(
        TEXT("Removed node no longer exists"),
        Fixture.Design.HasNode(B.Node.DesignNodeID)
    );

    TestFalse(
        TEXT("AB connection was removed"),
        Fixture.Design.HasConnection(
            AB.Connection.DesignConnectionID
        )
    );

    TestFalse(
        TEXT("BC connection was removed"),
        Fixture.Design.HasConnection(
            BC.Connection.DesignConnectionID
        )
    );

    TestTrue(
        TEXT("AC connection is preserved"),
        Fixture.Design.HasConnection(
            AC.Connection.DesignConnectionID
        )
    );

    return true;
}

// =========================================================
// TRANSFORMS
// =========================================================

MB_DESIGN_OPERATION_TEST(UpdateNodeTransform)
{
    MB_CREATE_FIXTURE();

    const FCommand Add = Fixture.MakeNode();

    if (!Fixture.Execute(Add).IsSuccess())
    {
        AddError(TEXT("Initial add failed."));
        return false;
    }

    const FTransform NewTransform(
        FRotator(0.0, 90.0, 0.0),
        FVector(150.0, 200.0, 50.0),
        FVector(2.0, 1.0, 1.0)
    );

    const FResult Result = Fixture.Execute(
        FCommand::MakeUpdateNodeTransform(
            Add.Node.DesignNodeID,
            NewTransform
        )
    );

    TestTrue(TEXT("Transform update succeeds"), Result.IsSuccess());

    const FMachineDesignNode* Node =
        Fixture.Design.FindNode(Add.Node.DesignNodeID);

    if (!TestNotNull(TEXT("Node exists"), Node))
    {
        return false;
    }

    TestTrue(
        TEXT("New transform is applied"),
        Node->RelativeTransform.Equals(NewTransform)
    );

    TestTrue(
        TEXT("Node identity remains unchanged"),
        Node->DesignNodeID == Add.Node.DesignNodeID
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RejectInvalidTransform)
{
    MB_CREATE_FIXTURE();

    const FCommand Add = Fixture.MakeNode();

    if (!Fixture.Execute(Add).IsSuccess())
    {
        AddError(TEXT("Initial add failed."));
        return false;
    }

    const FMachineDesign Before = Fixture.Design;

    FTransform InvalidTransform = FTransform::Identity;

    InvalidTransform.SetScale3D(
        FVector(0.0, 1.0, 1.0)
    );

    const FResult Result = Fixture.Execute(
        FCommand::MakeUpdateNodeTransform(
            Add.Node.DesignNodeID,
            InvalidTransform
        )
    );

    TestTrue(
        TEXT("Validation rejects invalid transform"),
        Result.Status == Status::ValidationFailed
    );

    TestTrue(
        TEXT("Transform diagnostic exists"),
        Result.ValidationReport.HasIssue(
            Code::InvalidNodeTransform
        )
    );

    TestTrue(
        TEXT("Original transform is preserved"),
        DesignsMatch(Before, Fixture.Design)
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RejectMissingTransformTarget)
{
    MB_CREATE_FIXTURE();

    const FResult Result = Fixture.Execute(
        FCommand::MakeUpdateNodeTransform(
            FGuid::NewGuid(),
            FTransform::Identity
        )
    );

    TestTrue(
        TEXT("Missing node rejected"),
        Result.Status == Status::InvalidTarget
    );

    TestEqual(
        TEXT("Failed command index is zero"),
        Result.FailedCommandIndex,
        0
    );

    return true;
}

// =========================================================
// CONNECTIONS
// =========================================================

MB_DESIGN_OPERATION_TEST(AddValidConnection)
{
    MB_CREATE_FIXTURE();

    FGuid A;
    FGuid B;

    if (!Fixture.AddTwoNodes(A, B))
    {
        AddError(TEXT("Node setup failed."));
        return false;
    }

    const FCommand Connection = Fixture.MakeConnection(A, B);

    const FResult Result = Fixture.Execute(Connection);

    TestTrue(TEXT("Connection succeeds"), Result.IsSuccess());

    TestEqual(
        TEXT("One connection exists"),
        Fixture.Design.GetConnectionCount(),
        1
    );

    TestTrue(
        TEXT("Connection ID is preserved"),
        Fixture.Design.HasConnection(
            Connection.Connection.DesignConnectionID
        )
    );

    TestEqual(
        TEXT("Node A has one connection"),
        Fixture.Design.GetConnectionsForNode(A).Num(),
        1
    );

    TestEqual(
        TEXT("Node B has one connection"),
        Fixture.Design.GetConnectionsForNode(B).Num(),
        1
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RejectDuplicateConnection)
{
    MB_CREATE_FIXTURE();

    FGuid A;
    FGuid B;

    if (!Fixture.AddTwoNodes(A, B))
    {
        AddError(TEXT("Node setup failed."));
        return false;
    }

    const FCommand Connection = Fixture.MakeConnection(A, B);

    if (!Fixture.Execute(Connection).IsSuccess())
    {
        AddError(TEXT("Initial connection failed."));
        return false;
    }

    const FMachineDesign Before = Fixture.Design;

    const FResult Result = Fixture.Execute(Connection);

    TestTrue(
        TEXT("Duplicate connection ID rejected"),
        Result.Status == Status::DuplicateIdentifier
    );

    TestTrue(
        TEXT("Original topology preserved"),
        DesignsMatch(Before, Fixture.Design)
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RejectMissingConnectionEndpoint)
{
    MB_CREATE_FIXTURE();

    const FCommand Add = Fixture.MakeNode();

    if (!Fixture.Execute(Add).IsSuccess())
    {
        AddError(TEXT("Initial add failed."));
        return false;
    }

    const FResult Result = Fixture.Execute(
        Fixture.MakeConnection(
            Add.Node.DesignNodeID,
            FGuid::NewGuid()
        )
    );

    TestTrue(
        TEXT("Missing endpoint rejected"),
        Result.Status == Status::InvalidTarget
    );

    TestEqual(
        TEXT("No connections created"),
        Fixture.Design.GetConnectionCount(),
        0
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RejectInvalidSocket)
{
    MB_CREATE_FIXTURE();

    FGuid A;
    FGuid B;

    if (!Fixture.AddTwoNodes(A, B))
    {
        AddError(TEXT("Node setup failed."));
        return false;
    }

    const FResult Result = Fixture.Execute(
        Fixture.MakeConnection(
            A,
            B,
            FName(TEXT("MissingSocket"))
        )
    );

    TestTrue(
        TEXT("Invalid socket rejected"),
        Result.Status == Status::ValidationFailed
    );

    TestTrue(
        TEXT("Missing attachment point diagnostic exists"),
        Result.ValidationReport.HasIssue(
            Code::MissingAttachmentPoint
        )
    );

    TestEqual(
        TEXT("No connection committed"),
        Fixture.Design.GetConnectionCount(),
        0
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RejectOccupiedSocket)
{
    MB_CREATE_FIXTURE();

    FGuid A;
    FGuid B;

    if (!Fixture.AddTwoNodes(A, B))
    {
        AddError(TEXT("Node setup failed."));
        return false;
    }

    if (!Fixture.Execute(
        Fixture.MakeConnection(A, B)).IsSuccess())
    {
        AddError(TEXT("Initial connection failed."));
        return false;
    }

    const FMachineDesign Before = Fixture.Design;

    const FResult Result = Fixture.Execute(
        Fixture.MakeConnection(A, B)
    );

    TestTrue(
        TEXT("Occupied socket rejected"),
        Result.Status == Status::ValidationFailed
    );

    TestTrue(
        TEXT("Occupied socket diagnostic exists"),
        Result.ValidationReport.HasIssue(
            Code::OccupiedAttachmentPoint
        )
    );

    TestTrue(
        TEXT("Existing connection is preserved"),
        DesignsMatch(Before, Fixture.Design)
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RemoveConnection)
{
    MB_CREATE_FIXTURE();

    FGuid A;
    FGuid B;

    if (!Fixture.AddTwoNodes(A, B))
    {
        AddError(TEXT("Node setup failed."));
        return false;
    }

    const FCommand Connection = Fixture.MakeConnection(A, B);

    if (!Fixture.Execute(Connection).IsSuccess())
    {
        AddError(TEXT("Initial connection failed."));
        return false;
    }

    const FGuid ConnectionID =
        Connection.Connection.DesignConnectionID;

    const FResult Result = Fixture.Execute(
        FCommand::MakeRemoveConnection(ConnectionID)
    );

    TestTrue(TEXT("Connection removal succeeds"), Result.IsSuccess());

    TestEqual(
        TEXT("Both nodes remain"),
        Fixture.Design.GetNodeCount(),
        2
    );

    TestEqual(
        TEXT("No connections remain"),
        Fixture.Design.GetConnectionCount(),
        0
    );

    TestFalse(
        TEXT("Removed connection cannot be found"),
        Fixture.Design.HasConnection(ConnectionID)
    );

    const FResult SecondResult = Fixture.Execute(
        FCommand::MakeRemoveConnection(ConnectionID)
    );

    TestTrue(
        TEXT("Repeated removal is rejected"),
        SecondResult.Status == Status::InvalidTarget
    );

    return true;
}

// =========================================================
// METADATA
// =========================================================

MB_DESIGN_OPERATION_TEST(SetDisplayName)
{
    MB_CREATE_FIXTURE();

    const FResult Result = Fixture.Execute(
        FCommand::MakeSetDisplayName(
            TEXT("   Heavy Transport   ")
        )
    );

    TestTrue(TEXT("Rename succeeds"), Result.IsSuccess());

    TestEqual(
        TEXT("Display name is normalized"),
        Fixture.Design.GetDisplayName(),
        FString(TEXT("Heavy Transport"))
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RejectEmptyDisplayName)
{
    MB_CREATE_FIXTURE();

    const FMachineDesign Before = Fixture.Design;

    const FResult Result = Fixture.Execute(
        FCommand::MakeSetDisplayName(TEXT("   "))
    );

    TestTrue(
        TEXT("Empty name rejected"),
        Result.Status == Status::InvalidCommand
    );

    TestTrue(
        TEXT("Original name preserved"),
        DesignsMatch(Before, Fixture.Design)
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(SetDescription)
{
    MB_CREATE_FIXTURE();

    const FString Description =
        TEXT("Experimental modular transport machine.");

    const FResult Result = Fixture.Execute(
        FCommand::MakeSetDescription(Description)
    );

    TestTrue(
        TEXT("Description update succeeds"),
        Result.IsSuccess()
    );

    TestEqual(
        TEXT("Description is stored"),
        Fixture.Design.GetDescription(),
        Description
    );

    const FResult ClearResult = Fixture.Execute(
        FCommand::MakeSetDescription(TEXT(""))
    );

    TestTrue(
        TEXT("Description can be cleared"),
        ClearResult.IsSuccess()
    );

    TestTrue(
        TEXT("Description is empty"),
        Fixture.Design.GetDescription().IsEmpty()
    );

    return true;
}

// =========================================================
// TRANSACTIONS AND ATOMICITY
// =========================================================

MB_DESIGN_OPERATION_TEST(SuccessfulTransaction)
{
    MB_CREATE_FIXTURE();

    const FCommand A = Fixture.MakeNode();

    const FCommand B = Fixture.MakeNode(
        FVector(100.0, 0.0, 0.0)
    );

    const FCommand Connect = Fixture.MakeConnection(
        A.Node.DesignNodeID,
        B.Node.DesignNodeID
    );

    TArray<FCommand> Commands = { A, B, Connect };

    const FResult Result = Fixture.ExecuteBatch(Commands);

    TestTrue(TEXT("Transaction succeeds"), Result.IsSuccess());

    TestEqual(
        TEXT("Three commands committed"),
        Result.AppliedCommandCount,
        3
    );

    TestEqual(
        TEXT("No failed command"),
        Result.FailedCommandIndex,
        INDEX_NONE
    );

    TestEqual(TEXT("Two nodes"), Fixture.Design.GetNodeCount(), 2);

    TestEqual(
        TEXT("One connection"),
        Fixture.Design.GetConnectionCount(),
        1
    );

    TestFalse(
        TEXT("No validation errors"),
        Result.ValidationReport.HasErrors()
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RollbackOnCommandFailure)
{
    MB_CREATE_FIXTURE();

    FGuid A;
    FGuid B;

    if (!Fixture.AddTwoNodes(A, B))
    {
        AddError(TEXT("Node setup failed."));
        return false;
    }

    if (!Fixture.Execute(
        Fixture.MakeConnection(A, B)).IsSuccess())
    {
        AddError(TEXT("Connection setup failed."));
        return false;
    }

    const FMachineDesign Before = Fixture.Design;

    TArray<FCommand> Commands;

    Commands.Add(
        FCommand::MakeSetDisplayName(TEXT("Changed Name"))
    );

    Commands.Add(FCommand::MakeRemoveNode(A));

    Commands.Add(Fixture.MakeNode());

    Commands.Add(
        FCommand::MakeRemoveNode(FGuid::NewGuid())
    );

    const FResult Result = Fixture.ExecuteBatch(Commands);

    TestTrue(
        TEXT("Transaction failed on missing target"),
        Result.Status == Status::InvalidTarget
    );

    TestEqual(
        TEXT("Fourth command failed"),
        Result.FailedCommandIndex,
        3
    );

    TestEqual(
        TEXT("Zero commands committed"),
        Result.AppliedCommandCount,
        0
    );

    TestTrue(
        TEXT("Entire original design is preserved"),
        DesignsMatch(Before, Fixture.Design)
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RollbackOnValidationFailure)
{
    MB_CREATE_FIXTURE();

    FGuid A;
    FGuid B;

    if (!Fixture.AddTwoNodes(A, B))
    {
        AddError(TEXT("Node setup failed."));
        return false;
    }

    if (!Fixture.Execute(
        Fixture.MakeConnection(A, B)).IsSuccess())
    {
        AddError(TEXT("Connection setup failed."));
        return false;
    }

    const FMachineDesign Before = Fixture.Design;

    TArray<FCommand> Commands;

    Commands.Add(
        FCommand::MakeSetDescription(
            TEXT("Modified description")
        )
    );

    Commands.Add(
        FCommand::MakeUpdateNodeTransform(
            A,
            FTransform(FVector(500.0, 0.0, 0.0))
        )
    );

    Commands.Add(Fixture.MakeNode());

    // A new connection attempts to reuse occupied sockets.
    Commands.Add(Fixture.MakeConnection(A, B));

    const FResult Result = Fixture.ExecuteBatch(Commands);

    TestTrue(
        TEXT("Final validation rejects transaction"),
        Result.Status == Status::ValidationFailed
    );

    TestTrue(
        TEXT("Expected topology error exists"),
        Result.ValidationReport.HasIssue(
            Code::OccupiedAttachmentPoint
        )
    );

    TestEqual(
        TEXT("No individual failed command"),
        Result.FailedCommandIndex,
        INDEX_NONE
    );

    TestEqual(
        TEXT("Zero commands committed"),
        Result.AppliedCommandCount,
        0
    );

    TestTrue(
        TEXT("All candidate changes are discarded"),
        DesignsMatch(Before, Fixture.Design)
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(PreserveDesignIdentity)
{
    MB_CREATE_FIXTURE();

    const FMachineDesignIdentity Before =
        Fixture.Design.GetIdentity();

    const FGuid ParentBefore =
        Fixture.Design.GetParentRevisionID();

    TArray<FCommand> Commands;

    Commands.Add(Fixture.MakeNode());

    Commands.Add(
        FCommand::MakeSetDisplayName(TEXT("Updated Design"))
    );

    Commands.Add(
        FCommand::MakeSetDescription(TEXT("Updated metadata"))
    );

    const FResult Result = Fixture.ExecuteBatch(Commands);

    TestTrue(TEXT("Transaction succeeds"), Result.IsSuccess());

    TestTrue(
        TEXT("Design and revision IDs are preserved"),
        Fixture.Design.GetIdentity() == Before
    );

    TestTrue(
        TEXT("Parent revision remains unchanged"),
        Fixture.Design.GetParentRevisionID() == ParentBefore
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RejectEmptyTransaction)
{
    MB_CREATE_FIXTURE();

    const FMachineDesign Before = Fixture.Design;

    const TArray<FCommand> Commands;

    const FResult Result = Fixture.ExecuteBatch(Commands);

    TestTrue(
        TEXT("Empty transaction rejected"),
        Result.Status == Status::EmptyTransaction
    );

    TestEqual(
        TEXT("Zero commands committed"),
        Result.AppliedCommandCount,
        0
    );

    TestTrue(
        TEXT("Design remains unchanged"),
        DesignsMatch(Before, Fixture.Design)
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RecoveryRemoveMissingDefinition)
{
    MB_CREATE_FIXTURE();

    const FCommand Add = Fixture.MakeNode();

    if (!Fixture.Execute(Add).IsSuccess())
    {
        AddError(TEXT("Initial add failed."));
        return false;
    }

    // Simulate a previously available definition
    // becoming unavailable.
    Fixture.Registry.Clear();

    const FResult RenameResult = Fixture.Execute(
        FCommand::MakeSetDisplayName(TEXT("Recovery Design"))
    );

    TestTrue(
        TEXT("Recoverable design can still be edited"),
        RenameResult.IsSuccess()
    );

    TestTrue(
        TEXT("Missing definition produces a warning"),
        RenameResult.ValidationReport.HasIssue(
            Code::MissingPartDefinition
        ) &&
        RenameResult.ValidationReport.HasWarnings()
    );

    const FResult RemoveResult = Fixture.Execute(
        FCommand::MakeRemoveNode(Add.Node.DesignNodeID)
    );

    TestTrue(
        TEXT("Unresolved node can be removed"),
        RemoveResult.IsSuccess()
    );

    TestTrue(
        TEXT("Recovered design is empty"),
        Fixture.Design.IsEmpty()
    );

    TestFalse(
        TEXT("Missing definition warning is resolved"),
        RemoveResult.ValidationReport.HasIssue(
            Code::MissingPartDefinition
        )
    );

    return true;
}

// =========================================================
// INVALID COMMANDS
// =========================================================

MB_DESIGN_OPERATION_TEST(RejectInvalidDesign)
{
    MB_CREATE_FIXTURE();

    // Default construction does not initialize identity.
    Fixture.Design = FMachineDesign();

    const FMachineDesign Before = Fixture.Design;

    const FResult Result = Fixture.Execute(
        Fixture.MakeNode()
    );

    TestTrue(
        TEXT("Uninitialized design rejected"),
        Result.Status == Status::InvalidDesign
    );

    TestTrue(
        TEXT("Invalid identity diagnostic exists"),
        Result.ValidationReport.HasIssue(
            Code::InvalidDesignIdentity
        )
    );

    TestTrue(
        TEXT("Invalid design was not modified"),
        DesignsMatch(Before, Fixture.Design)
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RejectUnknownCommand)
{
    MB_CREATE_FIXTURE();

    FCommand Command;

    Command.CommandType =
        static_cast<EMachineDesignCommandType>(255);

    const FMachineDesign Before = Fixture.Design;

    const FResult Result = Fixture.Execute(Command);

    TestTrue(
        TEXT("Unknown command rejected"),
        Result.Status == Status::InvalidCommand
    );

    TestEqual(
        TEXT("Failed command index is zero"),
        Result.FailedCommandIndex,
        0
    );

    TestTrue(
        TEXT("Design remains unchanged"),
        DesignsMatch(Before, Fixture.Design)
    );

    return true;
}

MB_DESIGN_OPERATION_TEST(RejectInvalidDefinitionIdentity)
{
    MB_CREATE_FIXTURE();

    FCommand Command = Fixture.MakeNode();

    Command.Node.DefinitionIdentity.DefinitionVersion = 0;

    const FResult Result = Fixture.Execute(Command);

    TestTrue(
        TEXT("Invalid definition identity rejected"),
        Result.Status == Status::InvalidCommand
    );

    TestEqual(
        TEXT("No commands committed"),
        Result.AppliedCommandCount,
        0
    );

    TestTrue(
        TEXT("Design remains empty"),
        Fixture.Design.IsEmpty()
    );

    return true;
}

#undef MB_CREATE_FIXTURE
#undef MB_DESIGN_OPERATION_TEST

#endif

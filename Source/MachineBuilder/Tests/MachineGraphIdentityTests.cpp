
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Graph/MachineGraphComponent.h"
#include "Data/MachinePartDefinition.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/StrongObjectPtr.h"

namespace MachineGraphIdentityTests
{
    struct FFixture
    {
        TStrongObjectPtr<UMachineGraphComponent> Graph;

        TStrongObjectPtr<UMachinePartDefinition> Definition;

        FString Error;

        FFixture()
            : Graph(
                NewObject<UMachineGraphComponent>(
                    GetTransientPackage(),
                    NAME_None,
                    RF_Transient
                )
            )
            , Definition(
                NewObject<UMachinePartDefinition>(
                    GetTransientPackage(),
                    NAME_None,
                    RF_Transient
                )
            )
        {
            Definition->PartID =
                FName(TEXT("GraphIdentityTestPart"));

            Definition->MassKg = 10.0f;

            FMachineAttachmentPoint SocketA;

            SocketA.SocketName =
                FName(TEXT("MountA"));

            SocketA.ConnectionType =
                EConnectionType::Structural;

            FMachineAttachmentPoint SocketB = SocketA;

            SocketB.SocketName =
                FName(TEXT("MountB"));

            Definition->AttachmentPoints.Add(SocketA);
            Definition->AttachmentPoints.Add(SocketB);

            Definition->InitializeDefinitionIdentity();
        }

        bool AddNode(
            const FGuid& NodeID,
            const FTransform& Transform =
                FTransform::Identity
        )
        {
            return Graph->AddNodeWithID(
                Definition.Get(),
                Transform,
                NodeID,
                Error
            );
        }

        bool AddConnection(
            const FGuid& A,
            const FGuid& B,
            const FGuid& ConnectionID
        )
        {
            return Graph->AddEdgeWithID(
                A,
                FName(TEXT("MountA")),
                B,
                FName(TEXT("MountB")),
                EConnectionType::Structural,
                ConnectionID,
                Error
            );
        }

        bool AddTwoNodes(FGuid& A, FGuid& B)
        {
            A = FGuid::NewGuid();
            B = FGuid::NewGuid();

            return AddNode(A) &&
                AddNode(
                    B,
                    FTransform(FVector(100.0, 0.0, 0.0))
                );
        }
    };
}

#define MB_GRAPH_IDENTITY_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineGraphIdentity##TestName##Test, \
        "MachineBuilder.GraphIdentity." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineGraphIdentity##TestName##Test::RunTest( \
        const FString& Parameters \
    )

#define MB_GRAPH_IDENTITY_FIXTURE() \
    MachineGraphIdentityTests::FFixture Fixture

// =========================================================
// NODE IDENTITY
// =========================================================

MB_GRAPH_IDENTITY_TEST(PreserveNodeID)
{
    MB_GRAPH_IDENTITY_FIXTURE();

    const FGuid RequestedID = FGuid::NewGuid();

    if (!TestTrue(
        TEXT("Explicit node creation succeeds"),
        Fixture.AddNode(RequestedID)))
    {
        return false;
    }

    TestEqual(
        TEXT("Graph contains one node"),
        Fixture.Graph->GetNodeCount(),
        1
    );

    const FMachineNode* Node =
        Fixture.Graph->FindNode(RequestedID);

    if (!TestNotNull(TEXT("Requested node exists"), Node))
    {
        return false;
    }

    TestTrue(
        TEXT("Requested GUID is preserved"),
        Node->NodeID == RequestedID
    );

    return true;
}

MB_GRAPH_IDENTITY_TEST(RejectInvalidNodeID)
{
    MB_GRAPH_IDENTITY_FIXTURE();

    const FGuid InvalidID;

    TestFalse(
        TEXT("Invalid node GUID is rejected"),
        Fixture.AddNode(InvalidID)
    );

    TestFalse(
        TEXT("Error is provided"),
        Fixture.Error.IsEmpty()
    );

    TestEqual(
        TEXT("Graph remains empty"),
        Fixture.Graph->GetNodeCount(),
        0
    );

    return true;
}

MB_GRAPH_IDENTITY_TEST(RejectDuplicateNodeID)
{
    MB_GRAPH_IDENTITY_FIXTURE();

    const FGuid NodeID = FGuid::NewGuid();

    if (!TestTrue(
        TEXT("Initial node creation succeeds"),
        Fixture.AddNode(NodeID)))
    {
        return false;
    }

    const FTransform DifferentTransform(
        FVector(500.0, 0.0, 0.0)
    );

    TestFalse(
        TEXT("Duplicate node GUID is rejected"),
        Fixture.AddNode(NodeID, DifferentTransform)
    );

    TestFalse(
        TEXT("Error is provided"),
        Fixture.Error.IsEmpty()
    );

    TestEqual(
        TEXT("Only the original node remains"),
        Fixture.Graph->GetNodeCount(),
        1
    );

    const FMachineNode* Node =
        Fixture.Graph->FindNode(NodeID);

    if (!TestNotNull(TEXT("Original node exists"), Node))
    {
        return false;
    }

    TestTrue(
        TEXT("Original transform is unchanged"),
        Node->RelativeTransform.Equals(
            FTransform::Identity
        )
    );

    return true;
}

// =========================================================
// PART DEFINITION IDENTITY
// =========================================================

MB_GRAPH_IDENTITY_TEST(PreserveDefinitionIdentity)
{
    MB_GRAPH_IDENTITY_FIXTURE();

    Fixture.Definition->AdvanceDefinitionVersion();

    const FMachinePartDefinitionIdentity Expected =
        Fixture.Definition->GetDefinitionIdentity();

    const FGuid NodeID = FGuid::NewGuid();

    if (!TestTrue(
        TEXT("Node creation succeeds"),
        Fixture.AddNode(NodeID)))
    {
        return false;
    }

    const FMachineNode* Node =
        Fixture.Graph->FindNode(NodeID);

    if (!TestNotNull(TEXT("Node exists"), Node))
    {
        return false;
    }

    TestTrue(
        TEXT("Persistent definition identity is preserved"),
        Node->DefinitionIdentity == Expected
    );

    TestEqual(
        TEXT("Definition version is preserved"),
        Node->DefinitionIdentity.DefinitionVersion,
        2
    );

    TestTrue(
        TEXT("Legacy Primary Asset ID is preserved"),
        Node->PartDefinitionID ==
        Fixture.Definition->GetPrimaryAssetId()
    );

    TestEqual(
        TEXT("Socket snapshots are preserved"),
        Node->Sockets.Num(),
        Fixture.Definition->AttachmentPoints.Num()
    );

    return true;
}

MB_GRAPH_IDENTITY_TEST(RejectMissingDefinitionIdentity)
{
    MB_GRAPH_IDENTITY_FIXTURE();

    TStrongObjectPtr<UMachinePartDefinition> LegacyDefinition(
        NewObject<UMachinePartDefinition>(
            GetTransientPackage(),
            NAME_None,
            RF_Transient
        )
    );

    LegacyDefinition->PartID =
        FName(TEXT("UninitializedPart"));

    LegacyDefinition->MassKg = 10.0f;

    TestFalse(
        TEXT("Definition has no persistent identity"),
        LegacyDefinition->HasValidDefinitionIdentity()
    );

    TestFalse(
        TEXT("Explicit reconstruction rejects missing identity"),
        Fixture.Graph->AddNodeWithID(
            LegacyDefinition.Get(),
            FTransform::Identity,
            FGuid::NewGuid(),
            Fixture.Error
        )
    );

    TestFalse(
        TEXT("Error is provided"),
        Fixture.Error.IsEmpty()
    );

    TestEqual(
        TEXT("Graph remains empty"),
        Fixture.Graph->GetNodeCount(),
        0
    );

    return true;
}

// =========================================================
// CONNECTION IDENTITY
// =========================================================

MB_GRAPH_IDENTITY_TEST(PreserveConnectionID)
{
    MB_GRAPH_IDENTITY_FIXTURE();

    FGuid A;
    FGuid B;

    if (!TestTrue(
        TEXT("Node setup succeeds"),
        Fixture.AddTwoNodes(A, B)))
    {
        return false;
    }

    const FGuid ConnectionID = FGuid::NewGuid();

    if (!TestTrue(
        TEXT("Explicit connection succeeds"),
        Fixture.AddConnection(A, B, ConnectionID)))
    {
        return false;
    }

    const FMachineEdge* Edge =
        Fixture.Graph->FindEdge(ConnectionID);

    if (!TestNotNull(TEXT("Connection exists"), Edge))
    {
        return false;
    }

    TestTrue(
        TEXT("Connection GUID is preserved"),
        Edge->ConnectionID == ConnectionID
    );

    TestTrue(
        TEXT("First endpoint is preserved"),
        Edge->NodeA == A
    );

    TestTrue(
        TEXT("Second endpoint is preserved"),
        Edge->NodeB == B
    );

    TestEqual(
        TEXT("Graph contains one connection"),
        Fixture.Graph->GetEdgeCount(),
        1
    );

    return true;
}

MB_GRAPH_IDENTITY_TEST(RejectInvalidConnectionID)
{
    MB_GRAPH_IDENTITY_FIXTURE();

    FGuid A;
    FGuid B;

    if (!TestTrue(
        TEXT("Node setup succeeds"),
        Fixture.AddTwoNodes(A, B)))
    {
        return false;
    }

    const FGuid InvalidID;

    TestFalse(
        TEXT("Invalid connection ID is rejected"),
        Fixture.AddConnection(A, B, InvalidID)
    );

    TestFalse(
        TEXT("Error is provided"),
        Fixture.Error.IsEmpty()
    );

    TestEqual(
        TEXT("No connections are created"),
        Fixture.Graph->GetEdgeCount(),
        0
    );

    return true;
}

MB_GRAPH_IDENTITY_TEST(RejectDuplicateConnectionID)
{
    MB_GRAPH_IDENTITY_FIXTURE();

    FGuid A;
    FGuid B;

    if (!TestTrue(
        TEXT("Node setup succeeds"),
        Fixture.AddTwoNodes(A, B)))
    {
        return false;
    }

    const FGuid ConnectionID = FGuid::NewGuid();

    if (!TestTrue(
        TEXT("Initial connection succeeds"),
        Fixture.AddConnection(A, B, ConnectionID)))
    {
        return false;
    }

    // Use different, currently unoccupied sockets.
    // The duplicate GUID alone must cause rejection.
    TestFalse(
        TEXT("Duplicate connection ID is rejected"),
        Fixture.Graph->AddEdgeWithID(
            A,
            FName(TEXT("MountB")),
            B,
            FName(TEXT("MountA")),
            EConnectionType::Structural,
            ConnectionID,
            Fixture.Error
        )
    );

    TestFalse(
        TEXT("Error is provided"),
        Fixture.Error.IsEmpty()
    );

    TestEqual(
        TEXT("Only original connection remains"),
        Fixture.Graph->GetEdgeCount(),
        1
    );

    const FMachineEdge* Edge =
        Fixture.Graph->FindEdge(ConnectionID);

    if (!TestNotNull(TEXT("Original connection exists"), Edge))
    {
        return false;
    }

    TestEqual(
        TEXT("Original socket is unchanged"),
        Edge->SocketA,
        FName(TEXT("MountA"))
    );

    return true;
}

MB_GRAPH_IDENTITY_TEST(RejectOccupiedSocket)
{
    MB_GRAPH_IDENTITY_FIXTURE();

    FGuid A;
    FGuid B;

    if (!TestTrue(
        TEXT("Node setup succeeds"),
        Fixture.AddTwoNodes(A, B)))
    {
        return false;
    }

    const FGuid OriginalID = FGuid::NewGuid();

    if (!TestTrue(
        TEXT("Initial connection succeeds"),
        Fixture.AddConnection(A, B, OriginalID)))
    {
        return false;
    }

    const FGuid NewID = FGuid::NewGuid();

    TestFalse(
        TEXT("Occupied sockets reject another connection"),
        Fixture.AddConnection(A, B, NewID)
    );

    TestEqual(
        TEXT("Graph still contains one connection"),
        Fixture.Graph->GetEdgeCount(),
        1
    );

    TestNotNull(
        TEXT("Original connection remains"),
        Fixture.Graph->FindEdge(OriginalID)
    );

    TestNull(
        TEXT("Rejected connection does not exist"),
        Fixture.Graph->FindEdge(NewID)
    );

    return true;
}

// =========================================================
// TOPOLOGY RECONSTRUCTION
// =========================================================

MB_GRAPH_IDENTITY_TEST(ReconstructTopology)
{
    MB_GRAPH_IDENTITY_FIXTURE();

    FGuid A;
    FGuid B;

    if (!TestTrue(
        TEXT("Node setup succeeds"),
        Fixture.AddTwoNodes(A, B)))
    {
        return false;
    }

    const FGuid ConnectionID = FGuid::NewGuid();

    if (!TestTrue(
        TEXT("Connection setup succeeds"),
        Fixture.AddConnection(A, B, ConnectionID)))
    {
        return false;
    }

    const TArray<FMachineNode> SavedNodes =
        Fixture.Graph->GetNodes();

    const TArray<FMachineEdge> SavedEdges =
        Fixture.Graph->GetEdges();

    TStrongObjectPtr<UMachineGraphComponent> Reconstructed(
        NewObject<UMachineGraphComponent>(
            GetTransientPackage(),
            NAME_None,
            RF_Transient
        )
    );

    for (const FMachineNode& Node : SavedNodes)
    {
        if (!TestTrue(
            TEXT("Node reconstruction succeeds"),
            Reconstructed->AddNodeWithID(
                Fixture.Definition.Get(),
                Node.RelativeTransform,
                Node.NodeID,
                Fixture.Error
            )))
        {
            return false;
        }
    }

    for (const FMachineEdge& Edge : SavedEdges)
    {
        if (!TestTrue(
            TEXT("Edge reconstruction succeeds"),
            Reconstructed->AddEdgeWithID(
                Edge.NodeA,
                Edge.SocketA,
                Edge.NodeB,
                Edge.SocketB,
                Edge.ConnectionType,
                Edge.ConnectionID,
                Fixture.Error
            )))
        {
            return false;
        }
    }

    TestEqual(
        TEXT("Node count is preserved"),
        Reconstructed->GetNodeCount(),
        SavedNodes.Num()
    );

    TestEqual(
        TEXT("Edge count is preserved"),
        Reconstructed->GetEdgeCount(),
        SavedEdges.Num()
    );

    for (const FMachineNode& Original : SavedNodes)
    {
        const FMachineNode* Restored =
            Reconstructed->FindNode(Original.NodeID);

        if (!TestNotNull(
            TEXT("Original node GUID is preserved"),
            Restored))
        {
            return false;
        }

        TestTrue(
            TEXT("Transform is preserved"),
            Restored->RelativeTransform.Equals(
                Original.RelativeTransform
            )
        );

        TestTrue(
            TEXT("Definition identity is preserved"),
            Restored->DefinitionIdentity ==
            Original.DefinitionIdentity
        );

        TestTrue(
            TEXT("Primary Asset ID is preserved"),
            Restored->PartDefinitionID ==
            Original.PartDefinitionID
        );

        if (!TestEqual(
            TEXT("Socket count is preserved"),
            Restored->Sockets.Num(),
            Original.Sockets.Num()))
        {
            return false;
        }

        for (int32 Index = 0;
             Index < Original.Sockets.Num();
             ++Index)
        {
            const FMachineSocketSnapshot& X =
                Original.Sockets[Index];

            const FMachineSocketSnapshot& Y =
                Restored->Sockets[Index];

            TestTrue(
                TEXT("Socket snapshot is preserved"),
                X.SocketName == Y.SocketName &&
                X.ConnectionType == Y.ConnectionType &&
                X.LocalTransform.Equals(Y.LocalTransform) &&
                FMath::IsNearlyEqual(
                    X.SnapRadius,
                    Y.SnapRadius
                )
            );
        }
    }

    const FMachineEdge* RestoredEdge =
        Reconstructed->FindEdge(ConnectionID);

    if (!TestNotNull(
        TEXT("Original connection GUID is preserved"),
        RestoredEdge))
    {
        return false;
    }

    const FMachineEdge& OriginalEdge = SavedEdges[0];

    TestTrue(
        TEXT("Connection data is preserved"),
        RestoredEdge->NodeA == OriginalEdge.NodeA &&
        RestoredEdge->NodeB == OriginalEdge.NodeB &&
        RestoredEdge->SocketA == OriginalEdge.SocketA &&
        RestoredEdge->SocketB == OriginalEdge.SocketB &&
        RestoredEdge->ConnectionType ==
            OriginalEdge.ConnectionType
    );

    TArray<FString> ValidationErrors;

    TestTrue(
        TEXT("Reconstructed graph is valid"),
        Reconstructed->ValidateGraph(ValidationErrors)
    );

    TestEqual(
        TEXT("No validation errors"),
        ValidationErrors.Num(),
        0
    );

    // Reconstructed topology must be independent.
    Reconstructed->ClearGraph();

    TestEqual(
        TEXT("Original graph still contains two nodes"),
        Fixture.Graph->GetNodeCount(),
        2
    );

    TestEqual(
        TEXT("Original graph still contains its connection"),
        Fixture.Graph->GetEdgeCount(),
        1
    );

    return true;
}

// =========================================================
// LEGACY COMPATIBILITY
// =========================================================

MB_GRAPH_IDENTITY_TEST(LegacyCompatibility)
{
    MB_GRAPH_IDENTITY_FIXTURE();

    TStrongObjectPtr<UMachinePartDefinition> LegacyDefinition(
        NewObject<UMachinePartDefinition>(
            GetTransientPackage(),
            NAME_None,
            RF_Transient
        )
    );

    LegacyDefinition->PartID =
        FName(TEXT("LegacyPart"));

    LegacyDefinition->MassKg = 10.0f;

    LegacyDefinition->AttachmentPoints =
        Fixture.Definition->AttachmentPoints;

    FGuid A;
    FGuid B;

    if (!TestTrue(
        TEXT("Legacy API accepts uninitialized definition"),
        Fixture.Graph->AddNode(
            LegacyDefinition.Get(),
            FTransform::Identity,
            A,
            Fixture.Error
        )))
    {
        return false;
    }

    if (!TestTrue(
        TEXT("Legacy API accepts initialized definition"),
        Fixture.Graph->AddNode(
            Fixture.Definition.Get(),
            FTransform::Identity,
            B,
            Fixture.Error
        )))
    {
        return false;
    }

    TestTrue(
        TEXT("Legacy API generates valid identifiers"),
        A.IsValid() && B.IsValid() && A != B
    );

    const FMachineNode* NodeA =
        Fixture.Graph->FindNode(A);

    const FMachineNode* NodeB =
        Fixture.Graph->FindNode(B);

    if (!TestNotNull(TEXT("Legacy node exists"), NodeA) ||
        !TestNotNull(TEXT("Initialized node exists"), NodeB))
    {
        return false;
    }

    TestFalse(
        TEXT("Legacy node has no persistent identity"),
        NodeA->DefinitionIdentity.IsValid()
    );

    TestTrue(
        TEXT("Initialized identity is captured by legacy API"),
        NodeB->DefinitionIdentity ==
        Fixture.Definition->GetDefinitionIdentity()
    );

    FGuid ConnectionID;

    TestTrue(
        TEXT("Legacy edge API still succeeds"),
        Fixture.Graph->AddEdge(
            A,
            FName(TEXT("MountA")),
            B,
            FName(TEXT("MountB")),
            EConnectionType::Structural,
            ConnectionID,
            Fixture.Error
        )
    );

    TestTrue(
        TEXT("Legacy edge API generates a valid GUID"),
        ConnectionID.IsValid()
    );

    TArray<FString> ValidationErrors;

    TestTrue(
        TEXT("Mixed legacy graph remains valid"),
        Fixture.Graph->ValidateGraph(ValidationErrors)
    );

    return true;
}

// =========================================================
// TRANSFORM VALIDATION
// =========================================================

MB_GRAPH_IDENTITY_TEST(RejectInvalidTransform)
{
    MB_GRAPH_IDENTITY_FIXTURE();

    const FGuid NodeID = FGuid::NewGuid();

    FTransform InvalidTransform = FTransform::Identity;

    InvalidTransform.SetScale3D(
        FVector(0.0, 1.0, 1.0)
    );

    TestFalse(
        TEXT("Zero scale is rejected"),
        Fixture.AddNode(NodeID, InvalidTransform)
    );

    InvalidTransform.SetScale3D(
        FVector(-1.0, 1.0, 1.0)
    );

    TestFalse(
        TEXT("Negative scale is rejected"),
        Fixture.AddNode(NodeID, InvalidTransform)
    );

    TestEqual(
        TEXT("Rejected transforms do not create nodes"),
        Fixture.Graph->GetNodeCount(),
        0
    );

    TestTrue(
        TEXT("Corrected transform can use the same GUID"),
        Fixture.AddNode(NodeID, FTransform::Identity)
    );

    TestEqual(
        TEXT("One valid node exists"),
        Fixture.Graph->GetNodeCount(),
        1
    );

    return true;
}

#undef MB_GRAPH_IDENTITY_FIXTURE
#undef MB_GRAPH_IDENTITY_TEST

#endif

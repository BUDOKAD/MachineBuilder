
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Graph/MachineGraphComponent.h"
#include "Data/MachinePartDefinition.h"

namespace MachineGraphTestHelpers
{
    static UMachinePartDefinition* CreateTestDefinition(
        UObject* Outer,
        FName PartID,
        bool bAddSecondSocket = false)
    {
        UMachinePartDefinition* Definition =
            NewObject<UMachinePartDefinition>(Outer);

        Definition->PartID = PartID;
        Definition->MassKg = 10.0f;

        FMachineAttachmentPoint SocketA;
        SocketA.SocketName = FName(TEXT("MountA"));
        SocketA.ConnectionType = EConnectionType::Structural;

        Definition->AttachmentPoints.Add(SocketA);

        if (bAddSecondSocket)
        {
            FMachineAttachmentPoint SocketB;
            SocketB.SocketName = FName(TEXT("MountB"));
            SocketB.ConnectionType = EConnectionType::Structural;

            Definition->AttachmentPoints.Add(SocketB);
        }

        return Definition;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineGraphAddNodeTest,
    "MachineBuilder.Graph.AddRemoveNodes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FMachineGraphAddNodeTest::RunTest(const FString& Parameters)
{
    UMachineGraphComponent* Graph =
        NewObject<UMachineGraphComponent>(GetTransientPackage());

    UMachinePartDefinition* Definition =
        MachineGraphTestHelpers::CreateTestDefinition(
            GetTransientPackage(),
            FName(TEXT("TestBeam"))
        );

    FGuid NodeID;
    FString Error;

    TestTrue(
        TEXT("AddNode should succeed"),
        Graph->AddNode(
            Definition,
            FTransform::Identity,
            NodeID,
            Error
        )
    );

    TestTrue(TEXT("Node GUID should be valid"), NodeID.IsValid());

    TestEqual(TEXT("Graph should contain one node"), Graph->GetNodeCount(), 1);

    TestTrue(
        TEXT("Node should be findable"),
        Graph->FindNode(NodeID) != nullptr
    );

    TestTrue(
        TEXT("RemoveNode should succeed"),
        Graph->RemoveNode(NodeID, Error)
    );

    TestEqual(TEXT("Graph should be empty"), Graph->GetNodeCount(), 0);

    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineGraphConnectionsTest,
    "MachineBuilder.Graph.Connections",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FMachineGraphConnectionsTest::RunTest(const FString& Parameters)
{
    UMachineGraphComponent* Graph =
        NewObject<UMachineGraphComponent>(GetTransientPackage());

    UMachinePartDefinition* PartA =
        MachineGraphTestHelpers::CreateTestDefinition(
            GetTransientPackage(),
            FName(TEXT("PartA"))
        );

    UMachinePartDefinition* PartB =
        MachineGraphTestHelpers::CreateTestDefinition(
            GetTransientPackage(),
            FName(TEXT("PartB"))
        );

    FGuid NodeA;
    FGuid NodeB;
    FGuid ConnectionID;

    FString Error;

    TestTrue(
        TEXT("Add first node"),
        Graph->AddNode(PartA, FTransform::Identity, NodeA, Error)
    );

    TestTrue(
        TEXT("Add second node"),
        Graph->AddNode(PartB, FTransform::Identity, NodeB, Error)
    );

    TestTrue(
        TEXT("Connect two nodes"),
        Graph->AddEdge(
            NodeA,
            FName(TEXT("MountA")),
            NodeB,
            FName(TEXT("MountA")),
            EConnectionType::Structural,
            ConnectionID,
            Error
        )
    );

    TestEqual(TEXT("Graph should contain one edge"), Graph->GetEdgeCount(), 1);

    TestTrue(
        TEXT("Connection should be findable"),
        Graph->FindEdge(ConnectionID) != nullptr
    );

    FGuid DuplicateConnectionID;

    TestFalse(
        TEXT("Occupied sockets should reject another connection"),
        Graph->AddEdge(
            NodeA,
            FName(TEXT("MountA")),
            NodeB,
            FName(TEXT("MountA")),
            EConnectionType::Structural,
            DuplicateConnectionID,
            Error
        )
    );

    TestEqual(TEXT("Graph should still contain one edge"), Graph->GetEdgeCount(), 1);

    TArray<FString> ValidationErrors;

    TestTrue(
        TEXT("Graph should pass validation"),
        Graph->ValidateGraph(ValidationErrors)
    );

    TestTrue(
        TEXT("RemoveEdge should succeed"),
        Graph->RemoveEdge(ConnectionID, Error)
    );

    TestEqual(TEXT("Graph should contain no edges"), Graph->GetEdgeCount(), 0);

    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineGraphRemoveNodeCascadeTest,
    "MachineBuilder.Graph.RemoveNodeCascade",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FMachineGraphRemoveNodeCascadeTest::RunTest(
    const FString& Parameters)
{
    UMachineGraphComponent* Graph =
        NewObject<UMachineGraphComponent>(GetTransientPackage());

    UMachinePartDefinition* PartA =
        MachineGraphTestHelpers::CreateTestDefinition(
            GetTransientPackage(),
            FName(TEXT("PartA"))
        );

    UMachinePartDefinition* PartB =
        MachineGraphTestHelpers::CreateTestDefinition(
            GetTransientPackage(),
            FName(TEXT("PartB"))
        );

    FGuid NodeA;
    FGuid NodeB;
    FGuid ConnectionID;

    FString Error;

    Graph->AddNode(PartA, FTransform::Identity, NodeA, Error);
    Graph->AddNode(PartB, FTransform::Identity, NodeB, Error);

    Graph->AddEdge(
        NodeA,
        FName(TEXT("MountA")),
        NodeB,
        FName(TEXT("MountA")),
        EConnectionType::Structural,
        ConnectionID,
        Error
    );

    TestEqual(TEXT("One connection should exist"), Graph->GetEdgeCount(), 1);

    TestTrue(
        TEXT("Removing node should succeed"),
        Graph->RemoveNode(NodeA, Error)
    );

    TestEqual(TEXT("One node should remain"), Graph->GetNodeCount(), 1);

    TestEqual(
        TEXT("Connected edge should be removed automatically"),
        Graph->GetEdgeCount(),
        0
    );

    TArray<FString> ValidationErrors;

    TestTrue(
        TEXT("Graph should remain valid"),
        Graph->ValidateGraph(ValidationErrors)
    );

    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineGraphConnectedComponentsTest,
    "MachineBuilder.Graph.ConnectedComponents",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FMachineGraphConnectedComponentsTest::RunTest(
    const FString& Parameters)
{
    UMachineGraphComponent* Graph =
        NewObject<UMachineGraphComponent>(GetTransientPackage());

    FGuid Nodes[5];

    for (int32 Index = 0; Index < 5; ++Index)
    {
        const FName PartID(*FString::Printf(TEXT("Part_%d"), Index));

        UMachinePartDefinition* Definition =
            MachineGraphTestHelpers::CreateTestDefinition(
                GetTransientPackage(),
                PartID
            );

        FString Error;

        TestTrue(
            TEXT("Add test node"),
            Graph->AddNode(
                Definition,
                FTransform::Identity,
                Nodes[Index],
                Error
            )
        );
    }

    FGuid ConnectionID;
    FString Error;

    // First independent assembly: A-B.
    TestTrue(
        TEXT("Connect A to B"),
        Graph->AddEdge(
            Nodes[0], FName(TEXT("MountA")),
            Nodes[1], FName(TEXT("MountA")),
            EConnectionType::Structural,
            ConnectionID,
            Error
        )
    );

    // Second independent assembly: C-D.
    TestTrue(
        TEXT("Connect C to D"),
        Graph->AddEdge(
            Nodes[2], FName(TEXT("MountA")),
            Nodes[3], FName(TEXT("MountA")),
            EConnectionType::Structural,
            ConnectionID,
            Error
        )
    );

    // E remains isolated.

    const TArray<TArray<FGuid>> Components =
        Graph->GetConnectedComponents();

    TestEqual(
        TEXT("Graph should contain three independent components"),
        Components.Num(),
        3
    );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

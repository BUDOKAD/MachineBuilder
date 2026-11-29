
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Graph/MachineDesignGraphAdapter.h"
#include "Design/MachineDesignOperations.h"
#include "Design/MachineDesignValidator.h"
#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/StrongObjectPtr.h"

namespace MachineDesignGraphAdapterTests
{
    using FAdapter = FMachineDesignGraphAdapter;
    using FCommand = FMachineDesignCommand;
    using FOperations = FMachineDesignOperations;

    struct FFixture
    {
        TStrongObjectPtr<UMachinePartDefinition> Version1;
        TStrongObjectPtr<UMachinePartDefinition> Version2;

        FMachinePartRegistry Registry;

        FMachineDesign Design =
            FMachineDesign::CreateNew(TEXT("Adapter Test Machine"));

        TStrongObjectPtr<UMachineGraphComponent> Graph;

        FGuid NodeA;
        FGuid NodeB;
        FGuid ConnectionID;

        FString Error;

        bool bReady = false;

        FFixture()
            : Version1(
                NewObject<UMachinePartDefinition>(
                    GetTransientPackage(),
                    NAME_None,
                    RF_Transient
                )
            )
        {
            Version1->PartID =
                FName(TEXT("AdapterTestPart"));

            Version1->MassKg = 10.0f;

            FMachineAttachmentPoint MountA;

            MountA.SocketName =
                FName(TEXT("MountA"));

            MountA.ConnectionType =
                EConnectionType::Structural;

            MountA.LocalTransform =
                FTransform(FVector(50.0, 0.0, 0.0));

            FMachineAttachmentPoint MountB = MountA;

            MountB.SocketName =
                FName(TEXT("MountB"));

            MountB.LocalTransform =
                FTransform(FVector(-50.0, 0.0, 0.0));

            Version1->AttachmentPoints.Add(MountA);
            Version1->AttachmentPoints.Add(MountB);

            Version1->InitializeDefinitionIdentity();

            Version2.Reset(
                DuplicateObject<UMachinePartDefinition>(
                    Version1.Get(),
                    GetTransientPackage()
                )
            );

            if (!Version2.Get())
            {
                Error = TEXT("Version 2 creation failed.");
                return;
            }

            Version2->AdvanceDefinitionVersion();

            Version2->MassKg = 15.0f;

            if (!Registry.RegisterDefinition(
                    Version1.Get(), Error) ||
                !Registry.RegisterDefinition(
                    Version2.Get(), Error))
            {
                return;
            }

            const FCommand AddA =
                FCommand::MakeAddNode(
                    Version1->GetDefinitionIdentity(),
                    FTransform::Identity
                );

            const FCommand AddB =
                FCommand::MakeAddNode(
                    Version2->GetDefinitionIdentity(),
                    FTransform(
                        FRotator(0.0, 90.0, 0.0),
                        FVector(100.0, 50.0, 25.0),
                        FVector(1.5, 1.0, 1.0)
                    )
                );

            NodeA = AddA.Node.DesignNodeID;
            NodeB = AddB.Node.DesignNodeID;

            const FCommand Connect =
                FCommand::MakeAddConnection(
                    NodeA,
                    FName(TEXT("MountA")),
                    NodeB,
                    FName(TEXT("MountB")),
                    EConnectionType::Structural
                );

            ConnectionID =
                Connect.Connection.DesignConnectionID;

            const TArray<FCommand> Commands =
            {
                AddA,
                AddB,
                Connect
            };

            const FMachineDesignOperationResult Result =
                FOperations::ExecuteTransaction(
                    Design,
                    Commands,
                    Registry
                );

            if (!Result.IsSuccess())
            {
                Error = Result.Message.ToString();
                return;
            }

            bReady = true;
        }

        bool BuildGraph()
        {
            return FAdapter::BuildGraphFromDesign(
                Design,
                Registry,
                Graph,
                Error
            );
        }

        bool BuildDesign(FMachineDesign& OutDesign)
        {
            if (!Graph.Get())
            {
                Error = TEXT("Graph is unavailable.");
                return false;
            }

            return FAdapter::BuildDesignFromGraph(
                *Graph.Get(),
                Registry,
                TEXT("Converted Machine"),
                OutDesign,
                Error
            );
        }
    };

    static bool TopologiesMatch(
        const FMachineDesign& A,
        const FMachineDesign& B
    )
    {
        if (A.GetNodeCount() != B.GetNodeCount() ||
            A.GetConnectionCount() != B.GetConnectionCount())
        {
            return false;
        }

        for (const FMachineDesignNode& Node : A.GetNodes())
        {
            const FMachineDesignNode* Other =
                B.FindNode(Node.DesignNodeID);

            if (Other == nullptr ||
                Node.DefinitionIdentity !=
                    Other->DefinitionIdentity ||
                !Node.RelativeTransform.Equals(
                    Other->RelativeTransform))
            {
                return false;
            }
        }

        for (const FMachineDesignConnection& Connection :
             A.GetConnections())
        {
            const FMachineDesignConnection* Other =
                B.FindConnection(
                    Connection.DesignConnectionID
                );

            if (Other == nullptr ||
                Connection.NodeA != Other->NodeA ||
                Connection.NodeB != Other->NodeB ||
                Connection.SocketA != Other->SocketA ||
                Connection.SocketB != Other->SocketB ||
                Connection.ConnectionType !=
                    Other->ConnectionType)
            {
                return false;
            }
        }

        return true;
    }

    static bool DesignsMatch(
        const FMachineDesign& A,
        const FMachineDesign& B
    )
    {
        return
            A.GetIdentity() == B.GetIdentity() &&
            A.GetSchemaVersion() == B.GetSchemaVersion() &&
            A.GetParentRevisionID() ==
                B.GetParentRevisionID() &&
            A.GetDisplayName() == B.GetDisplayName() &&
            A.GetDescription() == B.GetDescription() &&
            TopologiesMatch(A, B);
    }

    static bool GraphMatchesDesign(
        const UMachineGraphComponent& Graph,
        const FMachineDesign& Design
    )
    {
        if (Graph.GetNodeCount() != Design.GetNodeCount() ||
            Graph.GetEdgeCount() != Design.GetConnectionCount())
        {
            return false;
        }

        for (const FMachineDesignNode& Node :
             Design.GetNodes())
        {
            const FMachineNode* Other =
                Graph.FindNode(Node.DesignNodeID);

            if (Other == nullptr ||
                Node.DefinitionIdentity !=
                    Other->DefinitionIdentity ||
                !Node.RelativeTransform.Equals(
                    Other->RelativeTransform))
            {
                return false;
            }
        }

        for (const FMachineDesignConnection& Connection :
             Design.GetConnections())
        {
            const FMachineEdge* Other =
                Graph.FindEdge(
                    Connection.DesignConnectionID
                );

            if (Other == nullptr ||
                Connection.NodeA != Other->NodeA ||
                Connection.NodeB != Other->NodeB ||
                Connection.SocketA != Other->SocketA ||
                Connection.SocketB != Other->SocketB ||
                Connection.ConnectionType !=
                    Other->ConnectionType)
            {
                return false;
            }
        }

        return true;
    }
}

#define MB_ADAPTER_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineGraphAdapter##TestName##Test, \
        "MachineBuilder.GraphAdapter." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineGraphAdapter##TestName##Test::RunTest( \
        const FString& Parameters \
    )

#define MB_ADAPTER_FIXTURE() \
    using namespace MachineDesignGraphAdapterTests; \
    FFixture Fixture; \
    if (!Fixture.bReady) \
    { \
        AddError(Fixture.Error); \
        return false; \
    }

#define MB_BUILD_GRAPH() \
    if (!Fixture.BuildGraph()) \
    { \
        AddError(Fixture.Error); \
        return false; \
    }

// =========================================================
// BASIC CONVERSION
// =========================================================

MB_ADAPTER_TEST(DesignToGraph)
{
    MB_ADAPTER_FIXTURE();

    const FMachineDesign Before = Fixture.Design;

    Fixture.Error = TEXT("Previous error");

    MB_BUILD_GRAPH();

    TestTrue(
        TEXT("Successful conversion clears error"),
        Fixture.Error.IsEmpty()
    );

    TestNotNull(
        TEXT("Graph was created"),
        Fixture.Graph.Get()
    );

    TestEqual(
        TEXT("Two graph nodes"),
        Fixture.Graph->GetNodeCount(),
        2
    );

    TestEqual(
        TEXT("One graph edge"),
        Fixture.Graph->GetEdgeCount(),
        1
    );

    TestFalse(
        TEXT("Graph is not registered"),
        Fixture.Graph->IsRegistered()
    );

    TestNull(
        TEXT("Graph has no actor owner"),
        Fixture.Graph->GetOwner()
    );

    TArray<FString> Errors;

    TestTrue(
        TEXT("Resulting graph is valid"),
        Fixture.Graph->ValidateGraph(Errors)
    );

    TestTrue(
        TEXT("Source design is unchanged"),
        DesignsMatch(Before, Fixture.Design)
    );

    return true;
}

MB_ADAPTER_TEST(GraphToDesign)
{
    MB_ADAPTER_FIXTURE();
    MB_BUILD_GRAPH();

    FMachineDesign Converted;

    if (!TestTrue(
        TEXT("Graph to design succeeds"),
        Fixture.BuildDesign(Converted)))
    {
        AddError(Fixture.Error);
        return false;
    }

    TestTrue(
        TEXT("New design identity is valid"),
        Converted.HasValidIdentity()
    );

    TestEqual(
        TEXT("Requested name is assigned"),
        Converted.GetDisplayName(),
        FString(TEXT("Converted Machine"))
    );

    TestEqual(
        TEXT("Two nodes are converted"),
        Converted.GetNodeCount(),
        2
    );

    TestEqual(
        TEXT("One connection is converted"),
        Converted.GetConnectionCount(),
        1
    );

    const FMachineDesignValidationReport Report =
        FMachineDesignValidator::Validate(
            Converted,
            Fixture.Registry
        );

    TestFalse(
        TEXT("Converted design has no errors"),
        Report.HasErrors()
    );

    TestFalse(
        TEXT("Converted design has no warnings"),
        Report.HasWarnings()
    );

    TestTrue(
        TEXT("Source graph remains unchanged"),
        GraphMatchesDesign(
            *Fixture.Graph.Get(),
            Fixture.Design
        )
    );

    return true;
}

MB_ADAPTER_TEST(RoundTrip)
{
    MB_ADAPTER_FIXTURE();
    MB_BUILD_GRAPH();

    FMachineDesign Restored;

    if (!Fixture.BuildDesign(Restored))
    {
        AddError(Fixture.Error);
        return false;
    }

    TestTrue(
        TEXT("Round trip preserves topology"),
        TopologiesMatch(
            Fixture.Design,
            Restored
        )
    );

    TestTrue(
        TEXT("Converted design has a new family ID"),
        Restored.GetIdentity().MachineDesignID !=
        Fixture.Design.GetIdentity().MachineDesignID
    );

    TestTrue(
        TEXT("Converted design has a new revision ID"),
        Restored.GetIdentity().RevisionID !=
        Fixture.Design.GetIdentity().RevisionID
    );

    TestFalse(
        TEXT("New design has no parent revision"),
        Restored.GetParentRevisionID().IsValid()
    );

    return true;
}

// =========================================================
// IDENTITY PRESERVATION
// =========================================================

MB_ADAPTER_TEST(PreserveNodeIDs)
{
    MB_ADAPTER_FIXTURE();
    MB_BUILD_GRAPH();

    TestNotNull(
        TEXT("First node retains original GUID"),
        Fixture.Graph->FindNode(Fixture.NodeA)
    );

    TestNotNull(
        TEXT("Second node retains original GUID"),
        Fixture.Graph->FindNode(Fixture.NodeB)
    );

    FMachineDesign Converted;

    if (!Fixture.BuildDesign(Converted))
    {
        AddError(Fixture.Error);
        return false;
    }

    TestTrue(
        TEXT("First design node ID is preserved"),
        Converted.HasNode(Fixture.NodeA)
    );

    TestTrue(
        TEXT("Second design node ID is preserved"),
        Converted.HasNode(Fixture.NodeB)
    );

    return true;
}

MB_ADAPTER_TEST(PreserveConnectionIDs)
{
    MB_ADAPTER_FIXTURE();
    MB_BUILD_GRAPH();

    const FMachineEdge* Edge =
        Fixture.Graph->FindEdge(
            Fixture.ConnectionID
        );

    if (!TestNotNull(
        TEXT("Original connection GUID is preserved"),
        Edge))
    {
        return false;
    }

    TestTrue(
        TEXT("Connection endpoints are preserved"),
        Edge->NodeA == Fixture.NodeA &&
        Edge->NodeB == Fixture.NodeB
    );

    TestEqual(
        TEXT("Socket A is preserved"),
        Edge->SocketA,
        FName(TEXT("MountA"))
    );

    TestEqual(
        TEXT("Socket B is preserved"),
        Edge->SocketB,
        FName(TEXT("MountB"))
    );

    FMachineDesign Converted;

    if (!Fixture.BuildDesign(Converted))
    {
        AddError(Fixture.Error);
        return false;
    }

    const FMachineDesignConnection* Restored =
        Converted.FindConnection(
            Fixture.ConnectionID
        );

    if (!TestNotNull(
        TEXT("Design connection GUID is preserved"),
        Restored))
    {
        return false;
    }

    TestTrue(
        TEXT("Connection type is preserved"),
        Restored->ConnectionType ==
        EConnectionType::Structural
    );

    return true;
}

MB_ADAPTER_TEST(PreserveDefinitionVersions)
{
    MB_ADAPTER_FIXTURE();
    MB_BUILD_GRAPH();

    const FMachineNode* A =
        Fixture.Graph->FindNode(Fixture.NodeA);

    const FMachineNode* B =
        Fixture.Graph->FindNode(Fixture.NodeB);

    if (!TestNotNull(TEXT("Node A exists"), A) ||
        !TestNotNull(TEXT("Node B exists"), B))
    {
        return false;
    }

    TestTrue(
        TEXT("Both nodes reference the same definition family"),
        A->DefinitionIdentity.PartDefinitionID ==
        B->DefinitionIdentity.PartDefinitionID
    );

    TestEqual(
        TEXT("First node uses version 1"),
        A->DefinitionIdentity.DefinitionVersion,
        1
    );

    TestEqual(
        TEXT("Second node uses version 2"),
        B->DefinitionIdentity.DefinitionVersion,
        2
    );

    TestTrue(
        TEXT("Version 1 resolves to correct definition"),
        Fixture.Registry.FindDefinition(
            A->DefinitionIdentity
        ) == Fixture.Version1.Get()
    );

    TestTrue(
        TEXT("Version 2 resolves to correct definition"),
        Fixture.Registry.FindDefinition(
            B->DefinitionIdentity
        ) == Fixture.Version2.Get()
    );

    TestTrue(
        TEXT("Correct primary asset references are stored"),
        A->PartDefinitionID ==
            Fixture.Version1->GetPrimaryAssetId() &&
        B->PartDefinitionID ==
            Fixture.Version2->GetPrimaryAssetId()
    );

    FMachineDesign Converted;

    if (!Fixture.BuildDesign(Converted))
    {
        AddError(Fixture.Error);
        return false;
    }

    TestTrue(
        TEXT("Both definition versions survive round trip"),
        TopologiesMatch(Fixture.Design, Converted)
    );

    return true;
}

MB_ADAPTER_TEST(PreserveTransforms)
{
    MB_ADAPTER_FIXTURE();
    MB_BUILD_GRAPH();

    const FMachineDesignNode* Original =
        Fixture.Design.FindNode(Fixture.NodeB);

    const FMachineNode* GraphNode =
        Fixture.Graph->FindNode(Fixture.NodeB);

    if (!TestNotNull(TEXT("Original node exists"), Original) ||
        !TestNotNull(TEXT("Graph node exists"), GraphNode))
    {
        return false;
    }

    TestTrue(
        TEXT("Location is preserved"),
        GraphNode->RelativeTransform.GetLocation().Equals(
            Original->RelativeTransform.GetLocation()
        )
    );

    TestTrue(
        TEXT("Rotation is preserved"),
        GraphNode->RelativeTransform.GetRotation().Equals(
            Original->RelativeTransform.GetRotation()
        )
    );

    TestTrue(
        TEXT("Scale is preserved"),
        GraphNode->RelativeTransform.GetScale3D().Equals(
            Original->RelativeTransform.GetScale3D()
        )
    );

    FMachineDesign Converted;

    if (!Fixture.BuildDesign(Converted))
    {
        AddError(Fixture.Error);
        return false;
    }

    const FMachineDesignNode* Restored =
        Converted.FindNode(Fixture.NodeB);

    if (!TestNotNull(TEXT("Restored node exists"), Restored))
    {
        return false;
    }

    TestTrue(
        TEXT("Complete transform survives round trip"),
        Restored->RelativeTransform.Equals(
            Original->RelativeTransform
        )
    );

    return true;
}

// =========================================================
// INVALID SOURCE DATA
// =========================================================

MB_ADAPTER_TEST(RejectMissingDefinition)
{
    MB_ADAPTER_FIXTURE();

    if (!TestTrue(
        TEXT("Version 2 removed from registry"),
        Fixture.Registry.UnregisterDefinition(
            Fixture.Version2->GetDefinitionIdentity()
        )))
    {
        return false;
    }

    TestFalse(
        TEXT("Conversion rejects unavailable version"),
        Fixture.BuildGraph()
    );

    TestFalse(
        TEXT("Failure produces an error"),
        Fixture.Error.IsEmpty()
    );

    TestNull(
        TEXT("Incomplete graph is not published"),
        Fixture.Graph.Get()
    );

    TestEqual(
        TEXT("Source design is preserved"),
        Fixture.Design.GetNodeCount(),
        2
    );

    TestTrue(
        TEXT("Other version remains available"),
        Fixture.Registry.ContainsDefinition(
            Fixture.Version1->GetDefinitionIdentity()
        )
    );

    return true;
}

MB_ADAPTER_TEST(RejectLegacyIdentity)
{
    MB_ADAPTER_FIXTURE();

    TStrongObjectPtr<UMachinePartDefinition> Legacy(
        NewObject<UMachinePartDefinition>(
            GetTransientPackage(),
            NAME_None,
            RF_Transient
        )
    );

    Legacy->PartID =
        FName(TEXT("LegacyAdapterPart"));

    Legacy->MassKg = 10.0f;

    TStrongObjectPtr<UMachineGraphComponent> LegacyGraph(
        NewObject<UMachineGraphComponent>(
            GetTransientPackage(),
            NAME_None,
            RF_Transient
        )
    );

    FGuid LegacyNodeID;

    if (!TestTrue(
        TEXT("Legacy graph accepts old definition"),
        LegacyGraph->AddNode(
            Legacy.Get(),
            FTransform::Identity,
            LegacyNodeID,
            Fixture.Error
        )))
    {
        return false;
    }

    FMachineDesign Converted;

    TestFalse(
        TEXT("Adapter rejects missing persistent identity"),
        FAdapter::BuildDesignFromGraph(
            *LegacyGraph.Get(),
            Fixture.Registry,
            TEXT("Legacy Conversion"),
            Converted,
            Fixture.Error
        )
    );

    TestFalse(
        TEXT("Failure produces an error"),
        Fixture.Error.IsEmpty()
    );

    TestFalse(
        TEXT("No incomplete design is published"),
        Converted.HasValidIdentity()
    );

    TestEqual(
        TEXT("Legacy graph is not modified"),
        LegacyGraph->GetNodeCount(),
        1
    );

    return true;
}

MB_ADAPTER_TEST(RejectSocketSnapshotMismatch)
{
    MB_ADAPTER_FIXTURE();
    MB_BUILD_GRAPH();

    // Change the definition after graph creation.
    // The stored graph snapshot must no longer match.

    Fixture.Version2->AttachmentPoints[0].SnapRadius =
        40.0f;

    FMachineDesign Converted;

    TestFalse(
        TEXT("Changed socket snapshot is rejected"),
        Fixture.BuildDesign(Converted)
    );

    TestTrue(
        TEXT("Error identifies socket mismatch"),
        Fixture.Error.Contains(
            TEXT("Socket snapshot mismatch")
        )
    );

    TestFalse(
        TEXT("No incomplete design is published"),
        Converted.HasValidIdentity()
    );

    return true;
}

// =========================================================
// CONVERSION ATOMICITY
// =========================================================

MB_ADAPTER_TEST(GraphConversionAtomicity)
{
    MB_ADAPTER_FIXTURE();
    MB_BUILD_GRAPH();

    UMachineGraphComponent* OriginalGraph =
        Fixture.Graph.Get();

    const TArray<FMachineNode> OriginalNodes =
        OriginalGraph->GetNodes();

    const TArray<FMachineEdge> OriginalEdges =
        OriginalGraph->GetEdges();

    // The first node can still be reconstructed.
    // Reconstruction must fail on the second node.

    if (!TestTrue(
        TEXT("Second definition removed"),
        Fixture.Registry.UnregisterDefinition(
            Fixture.Version2->GetDefinitionIdentity()
        )))
    {
        return false;
    }

    TestFalse(
        TEXT("Conversion fails"),
        Fixture.BuildGraph()
    );

    TestTrue(
        TEXT("Existing graph object remains unchanged"),
        Fixture.Graph.Get() == OriginalGraph
    );

    TestEqual(
        TEXT("Original node count is preserved"),
        Fixture.Graph->GetNodeCount(),
        OriginalNodes.Num()
    );

    TestEqual(
        TEXT("Original edge count is preserved"),
        Fixture.Graph->GetEdgeCount(),
        OriginalEdges.Num()
    );

    TestTrue(
        TEXT("Original topology remains unchanged"),
        GraphMatchesDesign(
            *Fixture.Graph.Get(),
            Fixture.Design
        )
    );

    for (const FMachineNode& Before : OriginalNodes)
    {
        const FMachineNode* After =
            Fixture.Graph->FindNode(Before.NodeID);

        if (!TestNotNull(TEXT("Original node exists"), After))
        {
            return false;
        }

        TestTrue(
            TEXT("Primary asset identity is preserved"),
            Before.PartDefinitionID ==
            After->PartDefinitionID
        );

        if (!TestEqual(
            TEXT("Socket count is preserved"),
            Before.Sockets.Num(),
            After->Sockets.Num()))
        {
            return false;
        }

        for (int32 Index = 0;
             Index < Before.Sockets.Num();
             ++Index)
        {
            const FMachineSocketSnapshot& A =
                Before.Sockets[Index];

            const FMachineSocketSnapshot& B =
                After->Sockets[Index];

            TestTrue(
                TEXT("Socket snapshot is unchanged"),
                A.SocketName == B.SocketName &&
                A.ConnectionType == B.ConnectionType &&
                A.LocalTransform.Equals(B.LocalTransform) &&
                A.SnapRadius == B.SnapRadius
            );
        }
    }

    return true;
}

MB_ADAPTER_TEST(DesignConversionAtomicity)
{
    MB_ADAPTER_FIXTURE();
    MB_BUILD_GRAPH();

    // Use an existing populated design as output.

    FMachineDesign Destination = Fixture.Design;

    const FMachineDesignOperationResult RenameResult =
        FOperations::ExecuteCommand(
            Destination,
            FCommand::MakeSetDisplayName(
                TEXT("Existing Destination")
            ),
            Fixture.Registry
        );

    if (!TestTrue(
        TEXT("Destination setup succeeds"),
        RenameResult.IsSuccess()))
    {
        return false;
    }

    const FMachineDesign Before = Destination;

    // Introduce a failure in the second source node.

    Fixture.Version2->AttachmentPoints[0].SnapRadius =
        100.0f;

    TestFalse(
        TEXT("Conversion fails"),
        Fixture.BuildDesign(Destination)
    );

    TestFalse(
        TEXT("Failure produces an error"),
        Fixture.Error.IsEmpty()
    );

    TestTrue(
        TEXT("Entire destination design remains unchanged"),
        DesignsMatch(Before, Destination)
    );

    TestTrue(
        TEXT("Source graph topology remains unchanged"),
        GraphMatchesDesign(
            *Fixture.Graph.Get(),
            Fixture.Design
        )
    );

    return true;
}

// =========================================================
// EMPTY DESIGNS
// =========================================================

MB_ADAPTER_TEST(EmptyDesignConversion)
{
    using namespace MachineDesignGraphAdapterTests;

    FMachinePartRegistry Registry;

    const FMachineDesign Empty =
        FMachineDesign::CreateNew(
            TEXT("Empty Workshop")
        );

    TStrongObjectPtr<UMachineGraphComponent> Graph;

    FString Error;

    if (!TestTrue(
        TEXT("Empty design can be converted"),
        FAdapter::BuildGraphFromDesign(
            Empty,
            Registry,
            Graph,
            Error
        )))
    {
        AddError(Error);
        return false;
    }

    if (!TestNotNull(TEXT("Empty graph exists"), Graph.Get()))
    {
        return false;
    }

    TestEqual(
        TEXT("Empty graph contains zero nodes"),
        Graph->GetNodeCount(),
        0
    );

    TestEqual(
        TEXT("Empty graph contains zero edges"),
        Graph->GetEdgeCount(),
        0
    );

    FMachineDesign Converted;

    TestTrue(
        TEXT("Empty graph converts back to design"),
        FAdapter::BuildDesignFromGraph(
            *Graph.Get(),
            Registry,
            TEXT("Restored Empty Workshop"),
            Converted,
            Error
        )
    );

    TestTrue(
        TEXT("Converted design has valid identity"),
        Converted.HasValidIdentity()
    );

    TestTrue(
        TEXT("Converted design remains empty"),
        Converted.IsEmpty()
    );

    return true;
}

// =========================================================
// INDEPENDENT REPRESENTATIONS
// =========================================================

MB_ADAPTER_TEST(IndependentGraphCopies)
{
    MB_ADAPTER_FIXTURE();
    MB_BUILD_GRAPH();

    TStrongObjectPtr<UMachineGraphComponent> SecondGraph;

    if (!TestTrue(
        TEXT("Second graph creation succeeds"),
        FAdapter::BuildGraphFromDesign(
            Fixture.Design,
            Fixture.Registry,
            SecondGraph,
            Fixture.Error
        )))
    {
        AddError(Fixture.Error);
        return false;
    }

    if (!TestNotNull(
        TEXT("Second graph exists"),
        SecondGraph.Get()))
    {
        return false;
    }

    TestTrue(
        TEXT("Graphs are independent objects"),
        Fixture.Graph.Get() != SecondGraph.Get()
    );

    TestTrue(
        TEXT("First graph matches design"),
        GraphMatchesDesign(
            *Fixture.Graph.Get(),
            Fixture.Design
        )
    );

    TestTrue(
        TEXT("Second graph matches design"),
        GraphMatchesDesign(
            *SecondGraph.Get(),
            Fixture.Design
        )
    );

    SecondGraph->ClearGraph();

    TestEqual(
        TEXT("Second graph is empty"),
        SecondGraph->GetNodeCount(),
        0
    );

    TestEqual(
        TEXT("Second graph has no edges"),
        SecondGraph->GetEdgeCount(),
        0
    );

    TestEqual(
        TEXT("First graph retains its nodes"),
        Fixture.Graph->GetNodeCount(),
        2
    );

    TestEqual(
        TEXT("First graph retains its edge"),
        Fixture.Graph->GetEdgeCount(),
        1
    );

    TestEqual(
        TEXT("Source design retains its nodes"),
        Fixture.Design.GetNodeCount(),
        2
    );

    TestEqual(
        TEXT("Source design retains its connection"),
        Fixture.Design.GetConnectionCount(),
        1
    );

    return true;
}

#undef MB_BUILD_GRAPH
#undef MB_ADAPTER_FIXTURE
#undef MB_ADAPTER_TEST

#endif

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Design/MachineDesign.h"
#include "Design/MachineDesignResolver.h"

#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"

#include "Persistence/MachineDesignSerializer.h"
#include "Persistence/MachineDesignDeserializer.h"
#include "Persistence/MachineDesignRestoration.h"

#include "Graph/MachineDesignGraphAdapter.h"
#include "Graph/MachineGraphComponent.h"

#include "UObject/UObjectGlobals.h"
#include "UObject/StrongObjectPtr.h"

namespace MachineDesignRecoveryTests
{
    using EState = EMachineDesignResolutionState;
    using EStatus = EMachineDesignPersistenceStatus;
    using ECode = EMachineDesignValidationCode;

    using FReport = FMachineDesignResolutionReport;
    using FResult = FMachineDesignPersistenceResult;
    using FData = FMachineDesignRestorationData;

    // =================================================
    // DESIGN COMPARISON
    // =================================================

    static bool DesignsMatch(
        const FMachineDesign& A,
        const FMachineDesign& B)
    {
        if (!(A.GetIdentity() == B.GetIdentity()) ||
            A.GetSchemaVersion() != B.GetSchemaVersion() ||
            A.GetParentRevisionID() != B.GetParentRevisionID() ||
            !A.GetDisplayName().Equals(
                B.GetDisplayName(),
                ESearchCase::CaseSensitive) ||
            !A.GetDescription().Equals(
                B.GetDescription(),
                ESearchCase::CaseSensitive) ||
            A.GetNodeCount() != B.GetNodeCount() ||
            A.GetConnectionCount() != B.GetConnectionCount())
        {
            return false;
        }

        for (int32 Index = 0;
             Index < A.GetNodeCount();
             ++Index)
        {
            const FMachineDesignNode& X =
                A.GetNodes()[Index];

            const FMachineDesignNode& Y =
                B.GetNodes()[Index];

            if (X.DesignNodeID != Y.DesignNodeID ||
                X.DefinitionIdentity != Y.DefinitionIdentity ||
                !X.RelativeTransform.Equals(
                    Y.RelativeTransform,
                    1.0e-6))
            {
                return false;
            }
        }

        for (int32 Index = 0;
             Index < A.GetConnectionCount();
             ++Index)
        {
            const FMachineDesignConnection& X =
                A.GetConnections()[Index];

            const FMachineDesignConnection& Y =
                B.GetConnections()[Index];

            if (X.DesignConnectionID != Y.DesignConnectionID ||
                X.NodeA != Y.NodeA ||
                X.NodeB != Y.NodeB ||
                X.SocketA != Y.SocketA ||
                X.SocketB != Y.SocketB ||
                X.ConnectionType != Y.ConnectionType)
            {
                return false;
            }
        }

        return true;
    }

    // =================================================
    // GRAPH COMPARISON
    // =================================================

    static bool GraphMatchesDesign(
        const UMachineGraphComponent& Graph,
        const FMachineDesign& Design)
    {
        if (Graph.GetNodeCount() != Design.GetNodeCount() ||
            Graph.GetEdgeCount() != Design.GetConnectionCount())
        {
            return false;
        }

        for (const FMachineDesignNode& Node :
             Design.GetNodes())
        {
            const FMachineNode* GraphNode =
                Graph.FindNode(Node.DesignNodeID);

            if (GraphNode == nullptr ||
                GraphNode->DefinitionIdentity !=
                    Node.DefinitionIdentity ||
                !GraphNode->RelativeTransform.Equals(
                    Node.RelativeTransform,
                    1.0e-6))
            {
                return false;
            }
        }

        for (const FMachineDesignConnection& Connection :
             Design.GetConnections())
        {
            const FMachineEdge* Edge =
                Graph.FindEdge(
                    Connection.DesignConnectionID
                );

            if (Edge == nullptr ||
                Edge->NodeA != Connection.NodeA ||
                Edge->NodeB != Connection.NodeB ||
                Edge->SocketA != Connection.SocketA ||
                Edge->SocketB != Connection.SocketB ||
                Edge->ConnectionType !=
                    Connection.ConnectionType)
            {
                return false;
            }
        }

        return true;
    }

    // =================================================
    // REPORT VERIFICATION
    // =================================================

    static void CheckCounts(
        FAutomationTestBase& Test,
        const FReport& Report,
        int32 Total,
        int32 Available,
        int32 Missing,
        int32 Invalid,
        int32 UniqueMissing)
    {
        Test.TestEqual(
            TEXT("Total node count"),
            Report.TotalNodeCount,
            Total
        );

        Test.TestEqual(
            TEXT("Available definition node count"),
            Report.AvailableDefinitionNodeCount,
            Available
        );

        Test.TestEqual(
            TEXT("Missing definition node count"),
            Report.MissingDefinitionNodeCount,
            Missing
        );

        Test.TestEqual(
            TEXT("Invalid identity node count"),
            Report.InvalidIdentityNodeCount,
            Invalid
        );

        Test.TestEqual(
            TEXT("Unique missing definition count"),
            Report.GetMissingDefinitionCount(),
            UniqueMissing
        );

        Test.TestEqual(
            TEXT("Node classification counts are consistent"),
            Report.AvailableDefinitionNodeCount +
                Report.MissingDefinitionNodeCount +
                Report.InvalidIdentityNodeCount,
            Report.TotalNodeCount
        );

        int32 GroupedNodes = 0;

        for (const FMachineMissingDefinition& Entry :
             Report.MissingDefinitions)
        {
            GroupedNodes += Entry.GetAffectedNodeCount();
        }

        Test.TestEqual(
            TEXT("Missing definition groups cover all missing nodes"),
            GroupedNodes,
            Report.MissingDefinitionNodeCount
        );
    }

    static void CheckResolved(
        FAutomationTestBase& Test,
        const FReport& Report,
        int32 Total)
    {
        Test.TestTrue(
            TEXT("State is ValidResolved"),
            Report.State == EState::ValidResolved
        );

        Test.TestTrue(
            TEXT("Report has been evaluated"),
            Report.WasEvaluated()
        );

        Test.TestTrue(
            TEXT("Design is valid"),
            Report.IsValidDesign()
        );

        Test.TestTrue(
            TEXT("Design is fully resolved"),
            Report.IsFullyResolved()
        );

        Test.TestFalse(
            TEXT("No missing definitions"),
            Report.HasMissingDefinitions()
        );

        Test.TestFalse(
            TEXT("No validation errors"),
            Report.HasValidationErrors()
        );

        Test.TestFalse(
            TEXT("No missing definition diagnostics remain"),
            Report.ValidationReport.HasIssue(
                ECode::MissingPartDefinition
            )
        );

        CheckCounts(
            Test, Report,
            Total, Total, 0, 0, 0
        );
    }

    static void CheckUnresolved(
        FAutomationTestBase& Test,
        const FReport& Report,
        int32 Total,
        int32 Available,
        int32 Missing,
        int32 UniqueMissing)
    {
        Test.TestTrue(
            TEXT("State is ValidUnresolved"),
            Report.State == EState::ValidUnresolved
        );

        Test.TestTrue(
            TEXT("Report has been evaluated"),
            Report.WasEvaluated()
        );

        Test.TestTrue(
            TEXT("Design has no known errors"),
            Report.IsValidDesign()
        );

        Test.TestFalse(
            TEXT("Design is not fully resolved"),
            Report.IsFullyResolved()
        );

        Test.TestTrue(
            TEXT("Missing definitions are reported"),
            Report.HasMissingDefinitions()
        );

        Test.TestFalse(
            TEXT("Missing definitions are not errors"),
            Report.HasValidationErrors()
        );

        Test.TestTrue(
            TEXT("Missing definition diagnostic exists"),
            Report.ValidationReport.HasIssue(
                ECode::MissingPartDefinition
            )
        );

        CheckCounts(
            Test, Report,
            Total, Available, Missing,
            0, UniqueMissing
        );
    }

    // =================================================
    // TEST FIXTURE
    // =================================================

    struct FFixture
    {
        TStrongObjectPtr<UMachinePartDefinition> Version1;
        TStrongObjectPtr<UMachinePartDefinition> Version2;
        TStrongObjectPtr<UMachinePartDefinition> Version3;
        TStrongObjectPtr<UMachinePartDefinition> OtherFamily;

        FMachinePartRegistry Registry;

        FData Data;

        FMachineDesign Original;
        FMachineDesign Loaded;

        TStrongObjectPtr<UMachineGraphComponent> Graph;

        FString Json;
        FString Error;

        FResult LoadResult;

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
            if (!Version1.Get())
            {
                Error = TEXT("Definition creation failed.");
                return;
            }

            Version1->PartID =
                FName(TEXT("RecoveryTestPart"));

            Version1->MassKg = 10.0f;

            FMachineAttachmentPoint SocketA;
            SocketA.SocketName =
                FName(TEXT("MountA"));

            SocketA.ConnectionType =
                EConnectionType::Structural;

            FMachineAttachmentPoint SocketB = SocketA;
            SocketB.SocketName =
                FName(TEXT("MountB"));

            Version1->AttachmentPoints.Add(SocketA);
            Version1->AttachmentPoints.Add(SocketB);

            Version1->InitializeDefinitionIdentity();

            // Historical version 2.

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

            // Newer version 3 of the same family.

            Version3.Reset(
                DuplicateObject<UMachinePartDefinition>(
                    Version2.Get(),
                    GetTransientPackage()
                )
            );

            if (!Version3.Get())
            {
                Error = TEXT("Version 3 creation failed.");
                return;
            }

            Version3->AdvanceDefinitionVersion();
            Version3->MassKg = 20.0f;

            // A different family, also using version 2.

            OtherFamily.Reset(
                DuplicateObject<UMachinePartDefinition>(
                    Version1.Get(),
                    GetTransientPackage()
                )
            );

            if (!OtherFamily.Get())
            {
                Error = TEXT("Other family creation failed.");
                return;
            }

            OtherFamily->CreateIndependentDefinitionIdentity();
            OtherFamily->AdvanceDefinitionVersion();

            if (!RegisterRequiredDefinitions())
            {
                return;
            }

            // -----------------------------------------
            // DESIGN METADATA
            // -----------------------------------------

            Data.Identity.MachineDesignID =
                FGuid::NewGuid();

            Data.Identity.RevisionID =
                FGuid::NewGuid();

            Data.ParentRevisionID =
                FGuid::NewGuid();

            Data.DisplayName =
                TEXT("Recovery Test Machine");

            Data.Description =
                TEXT("Original historical machine design.");

            // -----------------------------------------
            // FOUR DESIGN NODES
            // -----------------------------------------

            for (int32 Index = 0; Index < 4; ++Index)
            {
                FMachineDesignNode Node;

                Node.DesignNodeID =
                    FGuid::NewGuid();

                Node.DefinitionIdentity =
                    (Index == 0 || Index == 3)
                        ? Version1->GetDefinitionIdentity()
                        : Version2->GetDefinitionIdentity();

                Node.RelativeTransform =
                    FTransform(
                        FRotator(
                            Index * 5.0,
                            Index * 15.0,
                            Index * 2.5
                        ),
                        FVector(
                            Index * 100.125,
                            Index * -25.5,
                            Index * 10.25
                        ),
                        FVector(1.0, 1.0, 1.0)
                    );

                Data.Nodes.Add(Node);
            }

            // -----------------------------------------
            // THREE STRUCTURAL CONNECTIONS
            // -----------------------------------------

            for (int32 Index = 0; Index < 3; ++Index)
            {
                FMachineDesignConnection Connection;

                Connection.DesignConnectionID =
                    FGuid::NewGuid();

                Connection.NodeA =
                    Data.Nodes[Index].DesignNodeID;

                Connection.NodeB =
                    Data.Nodes[Index + 1].DesignNodeID;

                Connection.SocketA =
                    FName(TEXT("MountA"));

                Connection.SocketB =
                    FName(TEXT("MountB"));

                Connection.ConnectionType =
                    EConnectionType::Structural;

                Data.Connections.Add(Connection);
            }

            const FResult RestoreResult =
                FMachineDesignRestoration::Restore(
                    Data,
                    Registry,
                    Original
                );

            if (!RestoreResult.IsSuccess())
            {
                Error = RestoreResult.Message.ToString();
                return;
            }

            const FResult SaveResult =
                FMachineDesignSerializer::Serialize(
                    Original,
                    Registry,
                    Json
                );

            if (!SaveResult.IsSuccess())
            {
                Error = SaveResult.Message.ToString();
                return;
            }

            bReady = Load();
        }

        bool Register(
            UMachinePartDefinition* Definition)
        {
            return Registry.RegisterDefinition(
                Definition,
                Error
            );
        }

        bool RegisterRequiredDefinitions()
        {
            return Register(Version1.Get()) &&
                   Register(Version2.Get());
        }

        bool RemoveVersion1()
        {
            return Registry.UnregisterDefinition(
                Version1->GetDefinitionIdentity()
            );
        }

        bool RemoveVersion2()
        {
            return Registry.UnregisterDefinition(
                Version2->GetDefinitionIdentity()
            );
        }

        bool Load()
        {
            LoadResult =
                FMachineDesignDeserializer::Deserialize(
                    Json,
                    Registry,
                    Loaded
                );

            if (!LoadResult.IsSuccess())
            {
                Error = LoadResult.Message.ToString();
                return false;
            }

            return true;
        }

        FReport Evaluate() const
        {
            return FMachineDesignResolver::Evaluate(
                Loaded,
                Registry
            );
        }

        bool BuildGraph()
        {
            return FMachineDesignGraphAdapter::
                BuildGraphFromDesign(
                    Loaded,
                    Registry,
                    Graph,
                    Error
                );
        }
    };
}

#define MB_RECOVERY_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineRecovery##TestName##Test, \
        "MachineBuilder.Persistence.Recovery." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineRecovery##TestName##Test::RunTest( \
        const FString& Parameters \
    )

#define MB_RECOVERY_FIXTURE() \
    using namespace MachineDesignRecoveryTests; \
    FFixture Fixture; \
    if (!Fixture.bReady) \
    { \
        AddError(Fixture.Error); \
        return false; \
    }

#define MB_RECOVERY_REQUIRE(Expression) \
    if (!TestTrue(TEXT(#Expression), (Expression))) \
    { \
        if (!Fixture.Error.IsEmpty()) \
        { \
            AddError(Fixture.Error); \
        } \
        return false; \
    }

// =========================================================
// 01 - COMPLETE DESIGN
// =========================================================

MB_RECOVERY_TEST(ResolveCompleteDesign)
{
    MB_RECOVERY_FIXTURE();

    const FReport Report = Fixture.Evaluate();

    CheckResolved(*this, Report, 4);

    TestTrue(
        TEXT("Complete design loaded successfully"),
        Fixture.LoadResult.Status == EStatus::Success
    );

    TestTrue(
        TEXT("Loaded design matches original"),
        DesignsMatch(Fixture.Original, Fixture.Loaded)
    );

    FMachinePartRegistry EmptyRegistry;

    const FMachineDesign Empty =
        FMachineDesign::CreateNew(TEXT("Empty Design"));

    const FReport EmptyReport =
        FMachineDesignResolver::Evaluate(
            Empty,
            EmptyRegistry
        );

    CheckResolved(*this, EmptyReport, 0);

    return true;
}

// =========================================================
// 02 - MISSING DEFINITION
// =========================================================

MB_RECOVERY_TEST(DetectMissingDefinition)
{
    MB_RECOVERY_FIXTURE();

    MB_RECOVERY_REQUIRE(Fixture.RemoveVersion2());
    MB_RECOVERY_REQUIRE(Fixture.Load());

    const FReport Report = Fixture.Evaluate();

    CheckUnresolved(*this, Report, 4, 2, 2, 1);

    TestTrue(
        TEXT("Import succeeds with warnings"),
        Fixture.LoadResult.Status ==
            EStatus::SuccessWithWarnings
    );

    const FMachineMissingDefinition* Missing =
        Report.FindMissingDefinition(
            Fixture.Version2->GetDefinitionIdentity()
        );

    if (!TestNotNull(
        TEXT("Missing version 2 is reported"),
        Missing))
    {
        return false;
    }

    TestEqual(
        TEXT("Two nodes require missing version"),
        Missing->GetAffectedNodeCount(),
        2
    );

    TestTrue(
        TEXT("First affected node is reported"),
        Missing->AffectedNodeIDs.Contains(
            Fixture.Data.Nodes[1].DesignNodeID
        )
    );

    TestTrue(
        TEXT("Second affected node is reported"),
        Missing->AffectedNodeIDs.Contains(
            Fixture.Data.Nodes[2].DesignNodeID
        )
    );

    return true;
}

// =========================================================
// 03 - MULTIPLE MISSING DEFINITIONS
// =========================================================

MB_RECOVERY_TEST(DetectMultipleMissingDefinitions)
{
    MB_RECOVERY_FIXTURE();

    Fixture.Registry.Clear();

    MB_RECOVERY_REQUIRE(Fixture.Load());

    const FReport Report = Fixture.Evaluate();

    CheckUnresolved(*this, Report, 4, 0, 4, 2);

    TestNotNull(
        TEXT("Version 1 is reported missing"),
        Report.FindMissingDefinition(
            Fixture.Version1->GetDefinitionIdentity()
        )
    );

    TestNotNull(
        TEXT("Version 2 is reported missing"),
        Report.FindMissingDefinition(
            Fixture.Version2->GetDefinitionIdentity()
        )
    );

    return true;
}

// =========================================================
// 04 - MISSING HISTORICAL VERSION
// =========================================================

MB_RECOVERY_TEST(DetectMissingHistoricalVersion)
{
    MB_RECOVERY_FIXTURE();

    MB_RECOVERY_REQUIRE(Fixture.RemoveVersion2());
    MB_RECOVERY_REQUIRE(
        Fixture.Register(Fixture.Version3.Get())
    );

    const FReport Report = Fixture.Evaluate();

    CheckUnresolved(*this, Report, 4, 2, 2, 1);

    TestTrue(
        TEXT("Newer definition is available"),
        Fixture.Registry.ContainsDefinition(
            Fixture.Version3->GetDefinitionIdentity()
        )
    );

    TestFalse(
        TEXT("Historical version remains unavailable"),
        Fixture.Registry.ContainsDefinition(
            Fixture.Version2->GetDefinitionIdentity()
        )
    );

    TestNotNull(
        TEXT("Exact historical version is reported"),
        Report.FindMissingDefinition(
            Fixture.Version2->GetDefinitionIdentity()
        )
    );

    return true;
}

// =========================================================
// 05 - GROUPING MISSING REFERENCES
// =========================================================

MB_RECOVERY_TEST(GroupMissingDefinitionReferences)
{
    MB_RECOVERY_FIXTURE();

    Fixture.Registry.Clear();

    const FReport Report = Fixture.Evaluate();

    CheckUnresolved(*this, Report, 4, 0, 4, 2);

    if (!TestEqual(
        TEXT("Two distinct version groups"),
        Report.MissingDefinitions.Num(),
        2))
    {
        return false;
    }

    const FMachineMissingDefinition& Group1 =
        Report.MissingDefinitions[0];

    const FMachineMissingDefinition& Group2 =
        Report.MissingDefinitions[1];

    TestTrue(
        TEXT("First occurrence order is preserved"),
        Group1.DefinitionIdentity ==
            Fixture.Version1->GetDefinitionIdentity() &&
        Group2.DefinitionIdentity ==
            Fixture.Version2->GetDefinitionIdentity()
    );

    const TArray<FGuid> Expected1 =
    {
        Fixture.Data.Nodes[0].DesignNodeID,
        Fixture.Data.Nodes[3].DesignNodeID
    };

    const TArray<FGuid> Expected2 =
    {
        Fixture.Data.Nodes[1].DesignNodeID,
        Fixture.Data.Nodes[2].DesignNodeID
    };

    TestTrue(
        TEXT("Version 1 group contains exact node IDs"),
        Group1.AffectedNodeIDs == Expected1
    );

    TestTrue(
        TEXT("Version 2 group contains exact node IDs"),
        Group2.AffectedNodeIDs == Expected2
    );

    return true;
}

// =========================================================
// 06 - RECOVER SINGLE MISSING DEFINITION
// =========================================================

MB_RECOVERY_TEST(RecoverSingleMissingDefinition)
{
    MB_RECOVERY_FIXTURE();

    MB_RECOVERY_REQUIRE(Fixture.RemoveVersion2());
    MB_RECOVERY_REQUIRE(Fixture.Load());

    const FMachineDesign Before = Fixture.Loaded;

    CheckUnresolved(
        *this, Fixture.Evaluate(), 4, 2, 2, 1
    );

    MB_RECOVERY_REQUIRE(
        Fixture.Register(Fixture.Version2.Get())
    );

    // No second deserialization is performed.

    CheckResolved(*this, Fixture.Evaluate(), 4);

    TestTrue(
        TEXT("Recovery does not modify design"),
        DesignsMatch(Before, Fixture.Loaded)
    );

    return true;
}

// =========================================================
// 07 - RECOVER ALL MISSING DEFINITIONS
// =========================================================

MB_RECOVERY_TEST(RecoverAllMissingDefinitions)
{
    MB_RECOVERY_FIXTURE();

    Fixture.Registry.Clear();

    MB_RECOVERY_REQUIRE(Fixture.Load());

    CheckUnresolved(
        *this, Fixture.Evaluate(), 4, 0, 4, 2
    );

    MB_RECOVERY_REQUIRE(
        Fixture.Register(Fixture.Version1.Get())
    );

    CheckUnresolved(
        *this, Fixture.Evaluate(), 4, 2, 2, 1
    );

    MB_RECOVERY_REQUIRE(
        Fixture.Register(Fixture.Version2.Get())
    );

    CheckResolved(*this, Fixture.Evaluate(), 4);

    TestTrue(
        TEXT("Complete original design is retained"),
        DesignsMatch(Fixture.Original, Fixture.Loaded)
    );

    return true;
}

// =========================================================
// 08 - INCORRECT DEFINITION VERSION
// =========================================================

MB_RECOVERY_TEST(RejectIncorrectDefinitionVersion)
{
    MB_RECOVERY_FIXTURE();

    MB_RECOVERY_REQUIRE(Fixture.RemoveVersion2());

    MB_RECOVERY_REQUIRE(
        Fixture.Register(Fixture.Version3.Get())
    );

    const FReport Report = Fixture.Evaluate();

    CheckUnresolved(*this, Report, 4, 2, 2, 1);

    TestFalse(
        TEXT("Version 3 cannot resolve version 2 reference"),
        Report.IsFullyResolved()
    );

    TestFalse(
        TEXT("Graph conversion remains blocked"),
        Fixture.BuildGraph()
    );

    TestTrue(
        TEXT("No graph is published"),
        Fixture.Graph.Get() == nullptr
    );

    TestTrue(
        TEXT("Original definition versions remain unchanged"),
        DesignsMatch(Fixture.Original, Fixture.Loaded)
    );

    return true;
}

// =========================================================
// 09 - INCORRECT DEFINITION FAMILY
// =========================================================

MB_RECOVERY_TEST(RejectIncorrectDefinitionFamily)
{
    MB_RECOVERY_FIXTURE();

    MB_RECOVERY_REQUIRE(Fixture.RemoveVersion2());

    MB_RECOVERY_REQUIRE(
        Fixture.Register(Fixture.OtherFamily.Get())
    );

    const auto Required =
        Fixture.Version2->GetDefinitionIdentity();

    const auto Incorrect =
        Fixture.OtherFamily->GetDefinitionIdentity();

    TestEqual(
        TEXT("Both definitions use the same version number"),
        Required.DefinitionVersion,
        Incorrect.DefinitionVersion
    );

    TestTrue(
        TEXT("Definition families are different"),
        Required.PartDefinitionID !=
            Incorrect.PartDefinitionID
    );

    CheckUnresolved(
        *this, Fixture.Evaluate(), 4, 2, 2, 1
    );

    TestFalse(
        TEXT("Different family does not permit graph conversion"),
        Fixture.BuildGraph()
    );

    return true;
}

// =========================================================
// 10 - INVALID RECOVERED DEFINITION
// =========================================================

MB_RECOVERY_TEST(DetectInvalidRecoveredDefinition)
{
    MB_RECOVERY_FIXTURE();

    MB_RECOVERY_REQUIRE(Fixture.RemoveVersion2());
    MB_RECOVERY_REQUIRE(Fixture.Load());

    // Invalid definitions must be rejected at registration.

    Fixture.Version2->MassKg = -1.0f;

    TestFalse(
        TEXT("Registry rejects invalid recovered definition"),
        Fixture.Register(Fixture.Version2.Get())
    );

    CheckUnresolved(
        *this, Fixture.Evaluate(), 4, 2, 2, 1
    );

    // Recover the valid definition first.

    Fixture.Version2->MassKg = 15.0f;

    MB_RECOVERY_REQUIRE(
        Fixture.Register(Fixture.Version2.Get())
    );

    CheckResolved(*this, Fixture.Evaluate(), 4);

    // Simulate a registered asset becoming invalid.

    Fixture.Version2->MassKg = -1.0f;

    const FReport InvalidReport = Fixture.Evaluate();

    TestTrue(
        TEXT("Available but invalid definition invalidates design"),
        InvalidReport.State == EState::Invalid
    );

    TestTrue(
        TEXT("Validation error is reported"),
        InvalidReport.HasValidationErrors()
    );

    TestTrue(
        TEXT("Invalid definition diagnostic exists"),
        InvalidReport.ValidationReport.HasIssue(
            ECode::InvalidPartDefinition
        )
    );

    TestFalse(
        TEXT("Design is not fully resolved"),
        InvalidReport.IsFullyResolved()
    );

    TestFalse(
        TEXT("Graph conversion is blocked"),
        Fixture.BuildGraph()
    );

    Fixture.Version2->MassKg = 15.0f;

    CheckResolved(*this, Fixture.Evaluate(), 4);

    return true;
}

// =========================================================
// 11 - INCOMPATIBLE RECOVERED SOCKETS
// =========================================================

MB_RECOVERY_TEST(DetectIncompatibleRecoveredSockets)
{
    MB_RECOVERY_FIXTURE();

    MB_RECOVERY_REQUIRE(Fixture.RemoveVersion2());
    MB_RECOVERY_REQUIRE(Fixture.Load());

    CheckUnresolved(
        *this, Fixture.Evaluate(), 4, 2, 2, 1
    );

    // The definition remains valid by itself,
    // but no longer matches the saved topology.

    Fixture.Version2->AttachmentPoints[0].ConnectionType =
        EConnectionType::Electrical;

    MB_RECOVERY_REQUIRE(
        Fixture.Register(Fixture.Version2.Get())
    );

    const FReport Report = Fixture.Evaluate();

    TestTrue(
        TEXT("Recovered socket incompatibility invalidates design"),
        Report.State == EState::Invalid
    );

    TestFalse(
        TEXT("All definitions are now available"),
        Report.HasMissingDefinitions()
    );

    TestTrue(
        TEXT("Incompatible connection is reported"),
        Report.ValidationReport.HasIssue(
            ECode::IncompatibleConnectionType
        )
    );

    TestFalse(
        TEXT("Invalid topology cannot become a graph"),
        Fixture.BuildGraph()
    );

    Fixture.Version2->AttachmentPoints[0].ConnectionType =
        EConnectionType::Structural;

    CheckResolved(*this, Fixture.Evaluate(), 4);

    MB_RECOVERY_REQUIRE(Fixture.BuildGraph());

    return true;
}

// =========================================================
// 12 - DESIGN IDENTITY
// =========================================================

MB_RECOVERY_TEST(PreserveDesignIdentity)
{
    MB_RECOVERY_FIXTURE();

    const FMachineDesignIdentity Before =
        Fixture.Original.GetIdentity();

    MB_RECOVERY_REQUIRE(Fixture.RemoveVersion2());
    MB_RECOVERY_REQUIRE(Fixture.Load());

    TestTrue(
        TEXT("Unresolved import preserves identity"),
        Fixture.Loaded.GetIdentity() == Before
    );

    MB_RECOVERY_REQUIRE(
        Fixture.Register(Fixture.Version2.Get())
    );

    CheckResolved(*this, Fixture.Evaluate(), 4);

    TestTrue(
        TEXT("Recovery preserves design and revision GUIDs"),
        Fixture.Loaded.GetIdentity() == Before
    );

    TestTrue(
        TEXT("Parent revision is unchanged"),
        Fixture.Loaded.GetParentRevisionID() ==
            Fixture.Original.GetParentRevisionID()
    );

    TestTrue(
        TEXT("Metadata remains unchanged"),
        DesignsMatch(Fixture.Original, Fixture.Loaded)
    );

    return true;
}

// =========================================================
// 13 - NODE IDENTITY
// =========================================================

MB_RECOVERY_TEST(PreserveNodeIdentity)
{
    MB_RECOVERY_FIXTURE();

    Fixture.Registry.Clear();

    MB_RECOVERY_REQUIRE(Fixture.Load());

    for (const FMachineDesignNode& Node :
         Fixture.Original.GetNodes())
    {
        const FMachineDesignNode* LoadedNode =
            Fixture.Loaded.FindNode(Node.DesignNodeID);

        if (!TestNotNull(
            TEXT("Unresolved node retains original GUID"),
            LoadedNode))
        {
            return false;
        }

        TestTrue(
            TEXT("Definition identity is retained"),
            LoadedNode->DefinitionIdentity ==
                Node.DefinitionIdentity
        );
    }

    MB_RECOVERY_REQUIRE(
        Fixture.RegisterRequiredDefinitions()
    );

    CheckResolved(*this, Fixture.Evaluate(), 4);

    MB_RECOVERY_REQUIRE(Fixture.BuildGraph());

    for (const FMachineDesignNode& Node :
         Fixture.Original.GetNodes())
    {
        TestNotNull(
            TEXT("Recovered graph retains original node GUID"),
            Fixture.Graph->FindNode(Node.DesignNodeID)
        );
    }

    return true;
}

// =========================================================
// 14 - CONNECTION IDENTITY
// =========================================================

MB_RECOVERY_TEST(PreserveConnectionIdentity)
{
    MB_RECOVERY_FIXTURE();

    Fixture.Registry.Clear();

    MB_RECOVERY_REQUIRE(Fixture.Load());

    for (const FMachineDesignConnection& Connection :
         Fixture.Original.GetConnections())
    {
        TestNotNull(
            TEXT("Unresolved connection retains original GUID"),
            Fixture.Loaded.FindConnection(
                Connection.DesignConnectionID
            )
        );
    }

    MB_RECOVERY_REQUIRE(
        Fixture.RegisterRequiredDefinitions()
    );

    MB_RECOVERY_REQUIRE(Fixture.BuildGraph());

    for (const FMachineDesignConnection& Connection :
         Fixture.Original.GetConnections())
    {
        const FMachineEdge* Edge =
            Fixture.Graph->FindEdge(
                Connection.DesignConnectionID
            );

        if (!TestNotNull(
            TEXT("Recovered graph connection exists"),
            Edge))
        {
            return false;
        }

        TestTrue(
            TEXT("Connection endpoints and sockets are preserved"),
            Edge->NodeA == Connection.NodeA &&
            Edge->NodeB == Connection.NodeB &&
            Edge->SocketA == Connection.SocketA &&
            Edge->SocketB == Connection.SocketB &&
            Edge->ConnectionType ==
                Connection.ConnectionType
        );
    }

    return true;
}

// =========================================================
// 15 - TRANSFORM PRESERVATION
// =========================================================

MB_RECOVERY_TEST(PreserveTransforms)
{
    MB_RECOVERY_FIXTURE();

    Fixture.Registry.Clear();

    MB_RECOVERY_REQUIRE(Fixture.Load());

    MB_RECOVERY_REQUIRE(
        Fixture.RegisterRequiredDefinitions()
    );

    MB_RECOVERY_REQUIRE(Fixture.BuildGraph());

    constexpr double Tolerance = 1.0e-6;

    for (const FMachineDesignNode& Node :
         Fixture.Original.GetNodes())
    {
        const FMachineDesignNode* Loaded =
            Fixture.Loaded.FindNode(Node.DesignNodeID);

        const FMachineNode* GraphNode =
            Fixture.Graph->FindNode(Node.DesignNodeID);

        if (!TestNotNull(TEXT("Loaded node exists"), Loaded) ||
            !TestNotNull(TEXT("Graph node exists"), GraphNode))
        {
            return false;
        }

        TestTrue(
            TEXT("Loaded transform matches original"),
            Loaded->RelativeTransform.Equals(
                Node.RelativeTransform,
                Tolerance
            )
        );

        TestTrue(
            TEXT("Graph transform matches original"),
            GraphNode->RelativeTransform.Equals(
                Node.RelativeTransform,
                Tolerance
            )
        );
    }

    return true;
}

// =========================================================
// 16 - BLOCK UNRESOLVED GRAPH CONVERSION
// =========================================================

MB_RECOVERY_TEST(RejectGraphConversionWhenUnresolved)
{
    MB_RECOVERY_FIXTURE();

    MB_RECOVERY_REQUIRE(Fixture.BuildGraph());

    UMachineGraphComponent* PreviousGraph =
        Fixture.Graph.Get();

    MB_RECOVERY_REQUIRE(Fixture.RemoveVersion2());
    MB_RECOVERY_REQUIRE(Fixture.Load());

    TestFalse(
        TEXT("Unresolved graph conversion is rejected"),
        Fixture.BuildGraph()
    );

    TestFalse(
        TEXT("Adapter provides a diagnostic"),
        Fixture.Error.IsEmpty()
    );

    TestTrue(
        TEXT("Existing graph pointer is unchanged"),
        Fixture.Graph.Get() == PreviousGraph
    );

    if (!TestNotNull(
        TEXT("Previous graph still exists"),
        Fixture.Graph.Get()))
    {
        return false;
    }

    TestTrue(
        TEXT("Previous graph topology remains unchanged"),
        GraphMatchesDesign(
            *Fixture.Graph.Get(),
            Fixture.Original
        )
    );

    TestTrue(
        TEXT("Diagnostic identifies affected node"),
        Fixture.Error.Contains(
            Fixture.Data.Nodes[1].DesignNodeID.ToString()
        )
    );

    TestTrue(
        TEXT("Diagnostic identifies second affected node"),
        Fixture.Error.Contains(
            Fixture.Data.Nodes[2].DesignNodeID.ToString()
        )
    );

    return true;
}

// =========================================================
// 17 - GRAPH CONVERSION AFTER RECOVERY
// =========================================================

MB_RECOVERY_TEST(ConvertGraphAfterRecovery)
{
    MB_RECOVERY_FIXTURE();

    MB_RECOVERY_REQUIRE(Fixture.RemoveVersion2());
    MB_RECOVERY_REQUIRE(Fixture.Load());

    TestFalse(
        TEXT("Initial graph conversion is blocked"),
        Fixture.BuildGraph()
    );

    MB_RECOVERY_REQUIRE(
        Fixture.Register(Fixture.Version2.Get())
    );

    CheckResolved(*this, Fixture.Evaluate(), 4);

    MB_RECOVERY_REQUIRE(Fixture.BuildGraph());

    if (!TestNotNull(
        TEXT("Recovered graph exists"),
        Fixture.Graph.Get()))
    {
        return false;
    }

    TestTrue(
        TEXT("Graph matches original design"),
        GraphMatchesDesign(
            *Fixture.Graph.Get(),
            Fixture.Original
        )
    );

    TArray<FString> Errors;

    TestTrue(
        TEXT("Recovered graph passes graph validation"),
        Fixture.Graph->ValidateGraph(Errors)
    );

    TestEqual(
        TEXT("No graph validation errors"),
        Errors.Num(),
        0
    );

    TestTrue(
        TEXT("Graph remains independent of actors"),
        Fixture.Graph->GetOwner() == nullptr
    );

    TestFalse(
        TEXT("Graph is not registered as a live component"),
        Fixture.Graph->IsRegistered()
    );

    return true;
}

// =========================================================
// 18 - RESERIALIZE UNRESOLVED DESIGN
// =========================================================

MB_RECOVERY_TEST(PreserveUnresolvedDesignAfterReserialization)
{
    MB_RECOVERY_FIXTURE();

    Fixture.Registry.Clear();

    MB_RECOVERY_REQUIRE(Fixture.Load());

    FString Reserialized;

    const FResult SaveResult =
        FMachineDesignSerializer::Serialize(
            Fixture.Loaded,
            Fixture.Registry,
            Reserialized
        );

    if (!TestTrue(
        TEXT("Unresolved design can be serialized"),
        SaveResult.IsSuccess()))
    {
        AddError(SaveResult.Message.ToString());
        return false;
    }

    TestTrue(
        TEXT("Serialization reports missing definitions"),
        SaveResult.Status ==
            EStatus::SuccessWithWarnings
    );

    FMachineDesign Reloaded;

    const FResult ReloadResult =
        FMachineDesignDeserializer::Deserialize(
            Reserialized,
            Fixture.Registry,
            Reloaded
        );

    if (!TestTrue(
        TEXT("Reserialized design can be loaded"),
        ReloadResult.IsSuccess()))
    {
        AddError(ReloadResult.Message.ToString());
        return false;
    }

    TestTrue(
        TEXT("Reloaded design retains all original data"),
        DesignsMatch(Fixture.Original, Reloaded)
    );

    MB_RECOVERY_REQUIRE(
        Fixture.RegisterRequiredDefinitions()
    );

    CheckResolved(
        *this,
        FMachineDesignResolver::Evaluate(
            Reloaded,
            Fixture.Registry
        ),
        4
    );

    TStrongObjectPtr<UMachineGraphComponent> Graph;

    MB_RECOVERY_REQUIRE(
        FMachineDesignGraphAdapter::BuildGraphFromDesign(
            Reloaded,
            Fixture.Registry,
            Graph,
            Fixture.Error
        )
    );

    if (!TestNotNull(TEXT("Recovered graph exists"), Graph.Get()))
    {
        return false;
    }

    TestTrue(
        TEXT("Recovered graph matches original design"),
        GraphMatchesDesign(
            *Graph.Get(),
            Fixture.Original
        )
    );

    return true;
}

// =========================================================
// 19 - RECOVER AFTER REGISTRY CLEAR
// =========================================================

MB_RECOVERY_TEST(RecoverAfterRegistryClear)
{
    MB_RECOVERY_FIXTURE();

    const FReport Before = Fixture.Evaluate();

    CheckResolved(*this, Before, 4);

    Fixture.Registry.Clear();

    const FReport Missing = Fixture.Evaluate();

    CheckUnresolved(*this, Missing, 4, 0, 4, 2);

    // Reports are independent diagnostic snapshots.

    TestTrue(
        TEXT("Previous report remains unchanged"),
        Before.IsFullyResolved()
    );

    MB_RECOVERY_REQUIRE(
        Fixture.RegisterRequiredDefinitions()
    );

    CheckResolved(*this, Fixture.Evaluate(), 4);

    TestTrue(
        TEXT("Missing report remains an unresolved snapshot"),
        Missing.State == EState::ValidUnresolved
    );

    TestTrue(
        TEXT("Catalogue changes do not modify design"),
        DesignsMatch(Fixture.Original, Fixture.Loaded)
    );

    return true;
}

// =========================================================
// 20 - IDEMPOTENT RECOVERY
// =========================================================

MB_RECOVERY_TEST(RepeatedRecoveryIsIdempotent)
{
    MB_RECOVERY_FIXTURE();

    const FMachineDesign Before = Fixture.Loaded;

    const int32 OriginalRegistryCount =
        Fixture.Registry.GetRegisteredDefinitionCount();

    for (int32 Iteration = 0;
         Iteration < 3;
         ++Iteration)
    {
        MB_RECOVERY_REQUIRE(Fixture.RemoveVersion2());

        CheckUnresolved(
            *this, Fixture.Evaluate(), 4, 2, 2, 1
        );

        MB_RECOVERY_REQUIRE(
            Fixture.Register(Fixture.Version2.Get())
        );

        // Registering the same object again is idempotent.

        MB_RECOVERY_REQUIRE(
            Fixture.Register(Fixture.Version2.Get())
        );

        CheckResolved(*this, Fixture.Evaluate(), 4);

        CheckResolved(*this, Fixture.Evaluate(), 4);

        TestEqual(
            TEXT("Registry count remains unchanged"),
            Fixture.Registry.GetRegisteredDefinitionCount(),
            OriginalRegistryCount
        );

        TestTrue(
            TEXT("Repeated recovery does not alter design"),
            DesignsMatch(Before, Fixture.Loaded)
        );

        MB_RECOVERY_REQUIRE(Fixture.BuildGraph());

        if (!TestNotNull(
            TEXT("Recovered graph exists"),
            Fixture.Graph.Get()))
        {
            return false;
        }

        TestTrue(
            TEXT("Every reconstructed graph matches original"),
            GraphMatchesDesign(
                *Fixture.Graph.Get(),
                Before
            )
        );
    }

    return true;
}

#undef MB_RECOVERY_REQUIRE
#undef MB_RECOVERY_FIXTURE
#undef MB_RECOVERY_TEST

#endif
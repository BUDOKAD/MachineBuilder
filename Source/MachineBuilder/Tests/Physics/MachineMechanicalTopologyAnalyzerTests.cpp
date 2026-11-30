#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Physics/Experimental/Topology/MachineMechanicalTopologyAnalyzer.h"
#include "Persistence/MachineDesignRestoration.h"
#include "Design/MachineDesign.h"
#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"
#include "Algo/Reverse.h"

namespace MechanicalTopologyAnalyzerTests
{
using namespace MachinePhysicsExperimental;
using EStatus = EMechanicalTopologyStatus;
struct FFixture
{
    FMachinePartRegistry Registry;
    FMachineDesignRestorationData Data;
    FMachineDesign Design;
    FMechanicalTopology Topology;
    FFixture(int32 Count)
    {
        Data.SchemaVersion = FMachineDesign::CurrentSchemaVersion;
        Data.Identity.MachineDesignID = FGuid(1, 0, 0, 1);
        Data.Identity.RevisionID = FGuid(1, 0, 0, 2);
        Data.DisplayName = TEXT("Topology test");
        for (int32 I = 1; I <= Count; ++I)
        {
            FMachineDesignNode Node;
            Node.DesignNodeID = ID(I);
            Node.DefinitionIdentity.PartDefinitionID = FGuid(9, 0, 0, 1);
            Node.DefinitionIdentity.DefinitionVersion = 1;
            Node.RelativeTransform = FTransform::Identity;
            Data.Nodes.Add(Node);
        }
    }
    static FGuid ID(int32 I) { return FGuid(2, 0, 0, I); }
    static FGuid EdgeID(int32 I) { return FGuid(3, 0, 0, I); }
    void Edge(int32 I, int32 A, int32 B, EConnectionType Type)
    {
        FMachineDesignConnection C;
        C.DesignConnectionID = EdgeID(I);
        C.NodeA = ID(A); C.NodeB = ID(B);
        C.SocketA = FName(*FString::Printf(TEXT("Edge%dA"), I));
        C.SocketB = FName(*FString::Printf(TEXT("Edge%dB"), I));
        C.ConnectionType = Type;
        Data.Connections.Add(C);
    }
    bool Restore(FAutomationTestBase& T)
    {
        const auto R = FMachineDesignRestoration::Restore(Data, Registry, Design);
        if (!R.IsSuccess()) T.AddError(R.Message.ToString());
        return R.IsSuccess();
    }
    FMechanicalTopologyResult Analyze()
    {
        return FMachineMechanicalTopologyAnalyzer::Analyze(Design, Registry, Topology);
    }
    bool Group(int32 Node, int32 Key) const
    {
        const FGuid* Found = Topology.NodeToGroup.Find(ID(Node));
        return Found && *Found == ID(Key);
    }
};
}
using namespace MechanicalTopologyAnalyzerTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBTopologyAnalyzerEmptyTest,
    "MachineBuilder.Physics.Topology.Analyzer.Empty",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBTopologyAnalyzerEmptyTest::RunTest(const FString& Parameters)
{
    FFixture F(0); if (!F.Restore(*this)) return false;
    const auto R = F.Analyze(); TestTrue(TEXT("Success"), R.IsSuccess());
    TestEqual(TEXT("Groups"), F.Topology.RigidGroups.Num(), 0);
    TestEqual(TEXT("Map"), F.Topology.NodeToGroup.Num(), 0);
    TestTrue(TEXT("Identity"), F.Topology.SourceIdentity == F.Data.Identity);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBTopologyAnalyzerIsolatedTest,
    "MachineBuilder.Physics.Topology.Analyzer.Isolated",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBTopologyAnalyzerIsolatedTest::RunTest(const FString& Parameters)
{
    FFixture F(3); if (!F.Restore(*this)) return false;
    const auto R = F.Analyze(); TestTrue(TEXT("Warnings"), R.Status == EStatus::SuccessWithWarnings);
    TestEqual(TEXT("Groups"), F.Topology.RigidGroups.Num(), 3);
    for (int32 I=1; I<=3; ++I) TestTrue(TEXT("Singleton"), F.Group(I,I));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBTopologyAnalyzerRigidChainTest,
    "MachineBuilder.Physics.Topology.Analyzer.RigidChain",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBTopologyAnalyzerRigidChainTest::RunTest(const FString& Parameters)
{
    FFixture F(4); F.Edge(2,2,3,EConnectionType::Fixed); F.Edge(1,1,2,EConnectionType::Structural);
    if (!F.Restore(*this)) return false;
    TestTrue(TEXT("Success"), F.Analyze().IsSuccess());
    if (!TestEqual(TEXT("Groups"), F.Topology.RigidGroups.Num(), 2)) return false;
    TestTrue(TEXT("Membership"), F.Group(1,1) && F.Group(2,1) && F.Group(3,1) && F.Group(4,4));
    const auto& G = F.Topology.RigidGroups[0];
    TestTrue(TEXT("Sorted rigid edges"), G.RigidConnectionIDs == TArray<FGuid>{F.EdgeID(1),F.EdgeID(2)});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBTopologyAnalyzerRigidCycleTest,
    "MachineBuilder.Physics.Topology.Analyzer.RigidCycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBTopologyAnalyzerRigidCycleTest::RunTest(const FString& Parameters)
{
    FFixture F(3); F.Edge(1,1,2,EConnectionType::Structural); F.Edge(2,2,3,EConnectionType::Fixed); F.Edge(3,3,1,EConnectionType::Structural);
    if (!F.Restore(*this)) return false;
    TestTrue(TEXT("Success"), F.Analyze().IsSuccess());
    if (!TestEqual(TEXT("Groups"), F.Topology.RigidGroups.Num(), 1)) return false;
    TestEqual(TEXT("All edges retained"), F.Topology.RigidGroups[0].RigidConnectionIDs.Num(),3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBTopologyAnalyzerNonMechanicalTest,
    "MachineBuilder.Physics.Topology.Analyzer.NonMechanical",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBTopologyAnalyzerNonMechanicalTest::RunTest(const FString& Parameters)
{
    FFixture F(3); F.Edge(1,1,2,EConnectionType::Electrical); F.Edge(2,2,3,EConnectionType::Data);
    if (!F.Restore(*this)) return false;
    TestTrue(TEXT("Success"), F.Analyze().IsSuccess());
    TestEqual(TEXT("Groups"), F.Topology.RigidGroups.Num(),3);
    TestEqual(TEXT("Functional edges"), F.Topology.NonMechanicalConnections.Num(),2);
    TestEqual(TEXT("Articulations"), F.Topology.Articulations.Num(),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBTopologyAnalyzerArticulationsTest,
    "MachineBuilder.Physics.Topology.Analyzer.Articulations",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBTopologyAnalyzerArticulationsTest::RunTest(const FString& Parameters)
{
    FFixture F(5); F.Edge(1,1,2,EConnectionType::Fixed); F.Edge(2,2,3,EConnectionType::Revolute); F.Edge(3,3,4,EConnectionType::Prismatic); F.Edge(4,4,5,EConnectionType::BallSocket);
    if (!F.Restore(*this)) return false;
    TestTrue(TEXT("Success"), F.Analyze().IsSuccess());
    TestEqual(TEXT("Groups"), F.Topology.RigidGroups.Num(),4);
    if (!TestEqual(TEXT("Joints"), F.Topology.Articulations.Num(),3)) return false;
    const auto& J = F.Topology.Articulations[0];
    TestTrue(TEXT("Authored direction"), J.GroupA == F.ID(1) && J.GroupB == F.ID(3));
    TestTrue(TEXT("Connection identity"), J.Connection.DesignConnectionID == F.EdgeID(2));
    TestTrue(TEXT("Sockets preserved"), J.Connection.SocketA == F.Data.Connections[1].SocketA && J.Connection.SocketB == F.Data.Connections[1].SocketB);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBTopologyAnalyzerInternalArticulationTest,
    "MachineBuilder.Physics.Topology.Analyzer.InternalArticulation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBTopologyAnalyzerInternalArticulationTest::RunTest(const FString& Parameters)
{
    FFixture F(3); F.Edge(1,1,2,EConnectionType::Structural); F.Edge(2,2,3,EConnectionType::Fixed); F.Edge(3,1,3,EConnectionType::Revolute);
    if (!F.Restore(*this)) return false;
    F.Topology.NodeToGroup.Add(F.ID(99),F.ID(99));
    const auto R = F.Analyze();
    TestTrue(TEXT("Conflict"), R.Status == EStatus::ArticulationInsideRigidGroup);
    TestTrue(TEXT("Conflict ID"), R.ConflictConnectionID == F.EdgeID(3));
    TestEqual(TEXT("Output unchanged"), F.Topology.NodeToGroup.Num(),1);
    TestTrue(TEXT("Sentinel retained"), F.Group(99,99));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBTopologyAnalyzerInvalidDesignTest,
    "MachineBuilder.Physics.Topology.Analyzer.InvalidDesign",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBTopologyAnalyzerInvalidDesignTest::RunTest(const FString& Parameters)
{
    FFixture F(0); F.Topology.NodeToGroup.Add(F.ID(99),F.ID(99));
    const auto R = F.Analyze(); TestTrue(TEXT("Invalid design"), R.Status == EStatus::InvalidDesign);
    TestTrue(TEXT("Validation errors"), R.ValidationReport.HasErrors());
    TestTrue(TEXT("Sentinel retained"), F.Group(99,99));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBTopologyAnalyzerDeterministicOrderTest,
    "MachineBuilder.Physics.Topology.Analyzer.DeterministicOrder",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBTopologyAnalyzerDeterministicOrderTest::RunTest(const FString& Parameters)
{
    FFixture F(5); F.Edge(4,1,5,EConnectionType::Data); F.Edge(3,3,4,EConnectionType::Revolute); F.Edge(2,2,3,EConnectionType::Fixed); F.Edge(1,1,2,EConnectionType::Structural);
    if (!F.Restore(*this)) return false;
    if (!TestTrue(TEXT("First success"), F.Analyze().IsSuccess())) return false;
    const auto First = F.Topology;
    Algo::Reverse(F.Data.Nodes); Algo::Reverse(F.Data.Connections);
    if (!F.Restore(*this)) return false;
    if (!TestTrue(TEXT("Second success"), F.Analyze().IsSuccess())) return false;
    if (!TestEqual(TEXT("Group count"), F.Topology.RigidGroups.Num(),First.RigidGroups.Num())) return false;
    for (int32 I=0; I<First.RigidGroups.Num(); ++I)
    {
        const auto& A=First.RigidGroups[I]; const auto& B=F.Topology.RigidGroups[I];
        TestTrue(TEXT("Identical group"), A.GroupKey==B.GroupKey && A.NodeIDs==B.NodeIDs && A.RigidConnectionIDs==B.RigidConnectionIDs);
    }
    for (const auto& Pair: First.NodeToGroup) { const auto* V=F.Topology.NodeToGroup.Find(Pair.Key); TestTrue(TEXT("Identical mapping"), V && *V==Pair.Value); }
    if (!TestEqual(TEXT("Joint count"),F.Topology.Articulations.Num(),First.Articulations.Num())) return false;
    for (int32 I=0; I<First.Articulations.Num(); ++I) TestTrue(TEXT("Identical joint"), First.Articulations[I].Connection.DesignConnectionID==F.Topology.Articulations[I].Connection.DesignConnectionID && First.Articulations[I].GroupA==F.Topology.Articulations[I].GroupA && First.Articulations[I].GroupB==F.Topology.Articulations[I].GroupB);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBTopologyAnalyzerResolvedDefinitionTest,
    "MachineBuilder.Physics.Topology.Analyzer.ResolvedDefinition",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBTopologyAnalyzerResolvedDefinitionTest::RunTest(const FString& Parameters)
{
    FFixture F(1);
    TStrongObjectPtr<UMachinePartDefinition> Definition(NewObject<UMachinePartDefinition>(GetTransientPackage(), NAME_None, RF_Transient));
    if (!Definition.Get()) return false;
    Definition->PartID=FName(TEXT("TopologyTestPart")); Definition->MassKg=10.0f;
    FMachineAttachmentPoint Point; Point.SocketName=FName(TEXT("MountA")); Point.ConnectionType=EConnectionType::Structural; Definition->AttachmentPoints.Add(Point);
    Definition->InitializeDefinitionIdentity(); FString Error;
    if (!F.Registry.RegisterDefinition(Definition.Get(),Error)) { AddError(Error); return false; }
    F.Data.Nodes[0].DefinitionIdentity=Definition->GetDefinitionIdentity();
    if (!F.Restore(*this)) return false;
    const auto R=F.Analyze(); TestTrue(TEXT("Resolved success"),R.Status==EStatus::Success);
    TestTrue(TEXT("Singleton"),F.Group(1,1));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBTopologyAnalyzerLargeChainTest,
    "MachineBuilder.Physics.Topology.Analyzer.LargeChain",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBTopologyAnalyzerLargeChainTest::RunTest(const FString& Parameters)
{
    FFixture F(1000); for (int32 I=1; I<1000; ++I) F.Edge(I,I,I+1,EConnectionType::Structural);
    if (!F.Restore(*this)) return false;
    TestTrue(TEXT("Success"),F.Analyze().IsSuccess());
    if (!TestEqual(TEXT("Groups"),F.Topology.RigidGroups.Num(),1)) return false;
    TestEqual(TEXT("Nodes"),F.Topology.RigidGroups[0].NodeIDs.Num(),1000);
    TestEqual(TEXT("Edges"),F.Topology.RigidGroups[0].RigidConnectionIDs.Num(),999);
    TestTrue(TEXT("Last member"),F.Group(1000,1));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBTopologyAnalyzerOutputReplacementTest,
    "MachineBuilder.Physics.Topology.Analyzer.OutputReplacement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBTopologyAnalyzerOutputReplacementTest::RunTest(const FString& Parameters)
{
    FFixture F(2); F.Edge(1,1,2,EConnectionType::Fixed);
    if (!F.Restore(*this)) return false;
    TestTrue(TEXT("First success"),F.Analyze().IsSuccess());
    F.Data.Nodes.Reset(); F.Data.Connections.Reset();
    if (!F.Restore(*this)) return false;
    TestTrue(TEXT("Second success"),F.Analyze().IsSuccess());
    TestEqual(TEXT("Old groups removed"),F.Topology.RigidGroups.Num(),0);
    TestEqual(TEXT("Old mapping removed"),F.Topology.NodeToGroup.Num(),0);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

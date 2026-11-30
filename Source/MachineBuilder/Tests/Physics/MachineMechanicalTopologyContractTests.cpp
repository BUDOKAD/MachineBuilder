#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Physics/Experimental/Topology/MachineMechanicalTopologyTypes.h"

using namespace MachinePhysicsExperimental;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineMechanicalConnectionClassificationTest,
    "MachineBuilder.Physics.Topology.Contract.ConnectionClassification",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FMachineMechanicalConnectionClassificationTest::RunTest(const FString& Parameters)
{
    using EClass = EMechanicalConnectionClass;
    TestTrue(TEXT("Structural is rigid"), ClassifyConnection(EConnectionType::Structural) == EClass::Rigid);
    TestTrue(TEXT("Fixed is rigid"), ClassifyConnection(EConnectionType::Fixed) == EClass::Rigid);
    TestTrue(TEXT("Revolute is articulated"), ClassifyConnection(EConnectionType::Revolute) == EClass::Articulated);
    TestTrue(TEXT("Prismatic is articulated"), ClassifyConnection(EConnectionType::Prismatic) == EClass::Articulated);
    TestTrue(TEXT("BallSocket is articulated"), ClassifyConnection(EConnectionType::BallSocket) == EClass::Articulated);
    TestTrue(TEXT("Electrical is non-mechanical"), ClassifyConnection(EConnectionType::Electrical) == EClass::NonMechanical);
    TestTrue(TEXT("Data is non-mechanical"), ClassifyConnection(EConnectionType::Data) == EClass::NonMechanical);
    TestTrue(TEXT("Unknown enum rejected"), ClassifyConnection(static_cast<EConnectionType>(255)) == EClass::Invalid);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineMechanicalTopologyResultContractTest,
    "MachineBuilder.Physics.Topology.Contract.ResultSemantics",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FMachineMechanicalTopologyResultContractTest::RunTest(const FString& Parameters)
{
    FMechanicalTopologyResult Result;
    TestFalse(TEXT("Default is not success"), Result.IsSuccess());
    Result.Status = EMechanicalTopologyStatus::Success;
    TestTrue(TEXT("Success"), Result.IsSuccess());
    Result.Status = EMechanicalTopologyStatus::SuccessWithWarnings;
    TestTrue(TEXT("Warnings permit structural analysis"), Result.IsSuccess());
    Result.Status = EMechanicalTopologyStatus::InvalidExecutionThread;
    TestFalse(TEXT("Wrong thread fails"), Result.IsSuccess());
    Result.Status = EMechanicalTopologyStatus::InvalidDesign;
    TestFalse(TEXT("Invalid design fails"), Result.IsSuccess());
    Result.Status = EMechanicalTopologyStatus::ArticulationInsideRigidGroup;
    TestFalse(TEXT("Internal articulation fails"), Result.IsSuccess());
    FMechanicalTopology Topology;
    TestEqual(TEXT("No default rigid groups"), Topology.RigidGroups.Num(), 0);
    TestEqual(TEXT("No default node mapping"), Topology.NodeToGroup.Num(), 0);
    TestEqual(TEXT("No default articulations"), Topology.Articulations.Num(), 0);
    TestEqual(TEXT("No default non-mechanical edges"), Topology.NonMechanicalConnections.Num(), 0);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

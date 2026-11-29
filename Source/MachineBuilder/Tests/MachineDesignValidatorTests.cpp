
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Design/MachineDesignValidator.h"
#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/StrongObjectPtr.h"

namespace MachineDesignValidatorTests
{
    using Code = EMachineDesignValidationCode;
    using Severity = EMachineDesignValidationSeverity;

    /**
     * Provides a valid baseline topology containing
     * three parts and one structural connection.
     */
    struct FFixture
    {
        TStrongObjectPtr<UMachinePartDefinition> Definition;

        FMachinePartRegistry Registry;

        TArray<FMachineDesignNode> Nodes;

        TArray<FMachineDesignConnection> Connections;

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
            if (!Definition.Get())
            {
                SetupError = TEXT("Definition creation failed.");
                return;
            }

            Definition->PartID =
                FName(TEXT("ValidatorTestPart"));

            Definition->MassKg = 10.0f;

            FMachineAttachmentPoint SocketA;

            SocketA.SocketName =
                FName(TEXT("Socket_A"));

            SocketA.ConnectionType =
                EConnectionType::Structural;

            FMachineAttachmentPoint SocketB;

            SocketB.SocketName =
                FName(TEXT("Socket_B"));

            SocketB.ConnectionType =
                EConnectionType::Structural;

            Definition->AttachmentPoints.Add(SocketA);
            Definition->AttachmentPoints.Add(SocketB);

            Definition->InitializeDefinitionIdentity();

            if (!Registry.RegisterDefinition(
                Definition.Get(),
                SetupError))
            {
                return;
            }

            for (int32 Index = 0; Index < 3; ++Index)
            {
                FMachineDesignNode Node;

                Node.DesignNodeID = FGuid::NewGuid();

                Node.DefinitionIdentity =
                    Definition->GetDefinitionIdentity();

                Node.RelativeTransform.SetLocation(
                    FVector(Index * 100.0, 0.0, 0.0)
                );

                Nodes.Add(Node);
            }

            FMachineDesignConnection Connection;

            Connection.DesignConnectionID =
                FGuid::NewGuid();

            Connection.NodeA = Nodes[0].DesignNodeID;
            Connection.NodeB = Nodes[1].DesignNodeID;

            Connection.SocketA = FName(TEXT("Socket_A"));
            Connection.SocketB = FName(TEXT("Socket_B"));

            Connection.ConnectionType =
                EConnectionType::Structural;

            Connections.Add(Connection);

            bReady = true;
        }

        FMachineDesignValidationReport Validate() const
        {
            return FMachineDesignValidator::ValidateTopology(
                Nodes,
                Connections,
                Registry
            );
        }
    };

    static bool CheckFixture(
        FAutomationTestBase& Test,
        const FFixture& Fixture
    )
    {
        if (!Fixture.bReady)
        {
            Test.AddError(
                FString::Printf(
                    TEXT("Fixture setup failed: %s"),
                    *Fixture.SetupError
                )
            );

            return false;
        }

        return true;
    }

    static bool ExpectError(
        FAutomationTestBase& Test,
        const FMachineDesignValidationReport& Report,
        Code ExpectedCode
    )
    {
        const bool bFound =
            Report.GetIssues().ContainsByPredicate(
                [ExpectedCode](
                    const FMachineDesignValidationIssue& Issue)
                {
                    return Issue.Code == ExpectedCode &&
                           Issue.Severity == Severity::Error;
                }
            );

        Test.TestTrue(
            TEXT("Expected error is present"),
            bFound
        );

        Test.TestTrue(
            TEXT("Report contains errors"),
            Report.HasErrors()
        );

        return bFound;
    }
}

using namespace MachineDesignValidatorTests;

// ---------------------------------------------------------
// REPORT
// ---------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorReportOperationsTest,
    "MachineBuilder.Validation.ReportOperations",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorReportOperationsTest::RunTest(
    const FString& Parameters
)
{
    FMachineDesignValidationReport Report;

    TestEqual(TEXT("Initial issue count"), Report.GetIssueCount(), 0);
    TestFalse(TEXT("Initial report has no errors"), Report.HasErrors());

    Report.AddIssue(
        Severity::Info,
        Code::EmptyDesign,
        FText::FromString(TEXT("Empty design"))
    );

    const FGuid NodeID = FGuid::NewGuid();

    Report.AddIssue(
        Severity::Warning,
        Code::MissingPartDefinition,
        FText::FromString(TEXT("Missing definition")),
        NodeID
    );

    FMachineDesignValidationReport Other;

    Other.AddIssue(
        Severity::Error,
        Code::InvalidNodeID,
        FText::FromString(TEXT("Invalid node"))
    );

    Report.Append(Other);

    TestEqual(TEXT("Total issues"), Report.GetIssueCount(), 3);

    TestEqual(
        TEXT("Info count"),
        Report.GetSeverityCount(Severity::Info),
        1
    );

    TestEqual(TEXT("Warning count"), Report.GetWarningCount(), 1);
    TestEqual(TEXT("Error count"), Report.GetErrorCount(), 1);

    TestTrue(TEXT("Has warnings"), Report.HasWarnings());
    TestTrue(TEXT("Has errors"), Report.HasErrors());

    TestTrue(
        TEXT("Missing definition issue exists"),
        Report.HasIssue(Code::MissingPartDefinition)
    );

    if (Report.GetIssues().IsValidIndex(1))
    {
        TestTrue(
            TEXT("Related node ID is preserved"),
            Report.GetIssues()[1].DesignNodeID == NodeID
        );
    }

    Report.Append(Report);

    TestEqual(
        TEXT("Self append does not duplicate issues"),
        Report.GetIssueCount(),
        3
    );

    Report.Reset();

    TestEqual(TEXT("Reset clears issues"), Report.GetIssueCount(), 0);
    TestFalse(TEXT("Reset clears errors"), Report.HasErrors());
    TestFalse(TEXT("Reset clears warnings"), Report.HasWarnings());

    return true;
}

// ---------------------------------------------------------
// METADATA
// ---------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorValidMetadataTest,
    "MachineBuilder.Validation.ValidMetadata",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorValidMetadataTest::RunTest(
    const FString& Parameters
)
{
    const FMachineDesign Design =
        FMachineDesign::CreateNew(TEXT("Valid Design"));

    const FMachineDesignValidationReport Report =
        FMachineDesignValidator::ValidateMetadata(Design);

    TestEqual(
        TEXT("Valid metadata has no issues"),
        Report.GetIssueCount(),
        0
    );

    FMachinePartRegistry Registry;

    const FMachineDesignValidationReport FullReport =
        FMachineDesignValidator::Validate(Design, Registry);

    TestFalse(
        TEXT("Empty initialized design has no errors"),
        FullReport.HasErrors()
    );

    TestFalse(
        TEXT("Empty initialized design has no warnings"),
        FullReport.HasWarnings()
    );

    TestEqual(
        TEXT("Empty design produces one info issue"),
        FullReport.GetSeverityCount(Severity::Info),
        1
    );

    TestTrue(
        TEXT("Empty design issue exists"),
        FullReport.HasIssue(Code::EmptyDesign)
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorInvalidMetadataTest,
    "MachineBuilder.Validation.InvalidMetadata",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorInvalidMetadataTest::RunTest(
    const FString& Parameters
)
{
    const FMachineDesign Design;

    const FMachineDesignValidationReport Report =
        FMachineDesignValidator::ValidateMetadata(Design);

    ExpectError(*this, Report, Code::InvalidDesignIdentity);
    ExpectError(*this, Report, Code::InvalidDisplayName);

    TestEqual(
        TEXT("Default design has two metadata errors"),
        Report.GetErrorCount(),
        2
    );

    return true;
}

// ---------------------------------------------------------
// NODES
// ---------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorValidTopologyTest,
    "MachineBuilder.Validation.ValidTopology",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorValidTopologyTest::RunTest(
    const FString& Parameters
)
{
    FFixture Fixture;

    if (!CheckFixture(*this, Fixture))
    {
        return false;
    }

    const FMachineDesignValidationReport Report =
        Fixture.Validate();

    TestEqual(
        TEXT("Valid topology has no issues"),
        Report.GetIssueCount(),
        0
    );

    TestEqual(TEXT("Node count is preserved"), Fixture.Nodes.Num(), 3);

    TestEqual(
        TEXT("Connection count is preserved"),
        Fixture.Connections.Num(),
        1
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorInvalidNodeIDTest,
    "MachineBuilder.Validation.InvalidNodeID",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorInvalidNodeIDTest::RunTest(
    const FString& Parameters
)
{
    FFixture Fixture;

    if (!CheckFixture(*this, Fixture))
    {
        return false;
    }

    Fixture.Nodes[2].DesignNodeID.Invalidate();

    return ExpectError(
        *this,
        Fixture.Validate(),
        Code::InvalidNodeID
    );
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorDuplicateNodeIDTest,
    "MachineBuilder.Validation.DuplicateNodeID",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorDuplicateNodeIDTest::RunTest(
    const FString& Parameters
)
{
    FFixture Fixture;

    if (!CheckFixture(*this, Fixture))
    {
        return false;
    }

    Fixture.Nodes[2].DesignNodeID =
        Fixture.Nodes[0].DesignNodeID;

    return ExpectError(
        *this,
        Fixture.Validate(),
        Code::DuplicateNodeID
    );
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorInvalidDefinitionIdentityTest,
    "MachineBuilder.Validation.InvalidDefinitionIdentity",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorInvalidDefinitionIdentityTest::RunTest(
    const FString& Parameters
)
{
    FFixture Fixture;

    if (!CheckFixture(*this, Fixture))
    {
        return false;
    }

    Fixture.Nodes[2].DefinitionIdentity
        .PartDefinitionID.Invalidate();

    ExpectError(
        *this,
        Fixture.Validate(),
        Code::InvalidDefinitionIdentity
    );

    Fixture.Nodes[2].DefinitionIdentity =
        Fixture.Definition->GetDefinitionIdentity();

    Fixture.Nodes[2].DefinitionIdentity.DefinitionVersion = 0;

    ExpectError(
        *this,
        Fixture.Validate(),
        Code::InvalidDefinitionIdentity
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorMissingPartDefinitionTest,
    "MachineBuilder.Validation.MissingPartDefinition",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorMissingPartDefinitionTest::RunTest(
    const FString& Parameters
)
{
    FFixture Fixture;

    if (!CheckFixture(*this, Fixture))
    {
        return false;
    }

    Fixture.Nodes[2].DefinitionIdentity.PartDefinitionID =
        FGuid::NewGuid();

    const FMachineDesignValidationReport Report =
        Fixture.Validate();

    TestFalse(
        TEXT("Missing definition is not a data error"),
        Report.HasErrors()
    );

    TestEqual(
        TEXT("One missing definition warning"),
        Report.GetWarningCount(),
        1
    );

    TestTrue(
        TEXT("Missing definition issue exists"),
        Report.HasIssue(Code::MissingPartDefinition)
    );

    const FGuid ExpectedNodeID =
        Fixture.Nodes[2].DesignNodeID;

    const bool bCorrectDiagnostic =
        Report.GetIssues().ContainsByPredicate(
            [ExpectedNodeID](
                const FMachineDesignValidationIssue& Issue)
            {
                return Issue.Code == Code::MissingPartDefinition &&
                       Issue.Severity == Severity::Warning &&
                       Issue.DesignNodeID == ExpectedNodeID;
            }
        );

    TestTrue(
        TEXT("Warning identifies the correct node"),
        bCorrectDiagnostic
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorInvalidPartDefinitionTest,
    "MachineBuilder.Validation.InvalidPartDefinition",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorInvalidPartDefinitionTest::RunTest(
    const FString& Parameters
)
{
    FFixture Fixture;

    if (!CheckFixture(*this, Fixture))
    {
        return false;
    }

    // Simulate a definition becoming invalid
    // after successful registration.
    Fixture.Definition->MassKg = -10.0f;

    return ExpectError(
        *this,
        Fixture.Validate(),
        Code::InvalidPartDefinition
    );
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorInvalidNodeTransformTest,
    "MachineBuilder.Validation.InvalidNodeTransform",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorInvalidNodeTransformTest::RunTest(
    const FString& Parameters
)
{
    FFixture Fixture;

    if (!CheckFixture(*this, Fixture))
    {
        return false;
    }

    Fixture.Nodes[2].RelativeTransform.SetScale3D(
        FVector(0.0, 1.0, 1.0)
    );

    ExpectError(
        *this,
        Fixture.Validate(),
        Code::InvalidNodeTransform
    );

    Fixture.Nodes[2].RelativeTransform.SetScale3D(
        FVector(1.0, -1.0, 1.0)
    );

    ExpectError(
        *this,
        Fixture.Validate(),
        Code::InvalidNodeTransform
    );

    Fixture.Nodes[2].RelativeTransform =
        FTransform::Identity;

    TestFalse(
        TEXT("Restored transform is valid"),
        Fixture.Validate().HasErrors()
    );

    return true;
}

// ---------------------------------------------------------
// CONNECTIONS
// ---------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorInvalidConnectionIDTest,
    "MachineBuilder.Validation.InvalidConnectionID",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorInvalidConnectionIDTest::RunTest(
    const FString& Parameters
)
{
    FFixture Fixture;

    if (!CheckFixture(*this, Fixture))
    {
        return false;
    }

    Fixture.Connections[0].DesignConnectionID.Invalidate();

    return ExpectError(
        *this,
        Fixture.Validate(),
        Code::InvalidConnectionID
    );
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorDuplicateConnectionIDTest,
    "MachineBuilder.Validation.DuplicateConnectionID",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorDuplicateConnectionIDTest::RunTest(
    const FString& Parameters
)
{
    FFixture Fixture;

    if (!CheckFixture(*this, Fixture))
    {
        return false;
    }

    const FMachineDesignConnection Duplicate =
        Fixture.Connections[0];

    Fixture.Connections.Add(Duplicate);

    return ExpectError(
        *this,
        Fixture.Validate(),
        Code::DuplicateConnectionID
    );
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorInvalidConnectionTypeTest,
    "MachineBuilder.Validation.InvalidConnectionType",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorInvalidConnectionTypeTest::RunTest(
    const FString& Parameters
)
{
    FFixture Fixture;

    if (!CheckFixture(*this, Fixture))
    {
        return false;
    }

    Fixture.Connections[0].ConnectionType =
        static_cast<EConnectionType>(255);

    return ExpectError(
        *this,
        Fixture.Validate(),
        Code::InvalidConnectionType
    );
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorMissingConnectionNodeTest,
    "MachineBuilder.Validation.MissingConnectionNode",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorMissingConnectionNodeTest::RunTest(
    const FString& Parameters
)
{
    FFixture Fixture;

    if (!CheckFixture(*this, Fixture))
    {
        return false;
    }

    Fixture.Connections[0].NodeB = FGuid::NewGuid();

    return ExpectError(
        *this,
        Fixture.Validate(),
        Code::MissingConnectionNode
    );
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorSelfConnectionTest,
    "MachineBuilder.Validation.SelfConnection",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorSelfConnectionTest::RunTest(
    const FString& Parameters
)
{
    FFixture Fixture;

    if (!CheckFixture(*this, Fixture))
    {
        return false;
    }

    Fixture.Connections[0].NodeB =
        Fixture.Connections[0].NodeA;

    return ExpectError(
        *this,
        Fixture.Validate(),
        Code::SelfConnection
    );
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorInvalidSocketNameTest,
    "MachineBuilder.Validation.InvalidSocketName",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorInvalidSocketNameTest::RunTest(
    const FString& Parameters
)
{
    FFixture Fixture;

    if (!CheckFixture(*this, Fixture))
    {
        return false;
    }

    Fixture.Connections[0].SocketA = NAME_None;

    return ExpectError(
        *this,
        Fixture.Validate(),
        Code::InvalidSocketName
    );
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorMissingAttachmentPointTest,
    "MachineBuilder.Validation.MissingAttachmentPoint",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorMissingAttachmentPointTest::RunTest(
    const FString& Parameters
)
{
    FFixture Fixture;

    if (!CheckFixture(*this, Fixture))
    {
        return false;
    }

    Fixture.Connections[0].SocketA =
        FName(TEXT("NonexistentSocket"));

    return ExpectError(
        *this,
        Fixture.Validate(),
        Code::MissingAttachmentPoint
    );
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorIncompatibleConnectionTypeTest,
    "MachineBuilder.Validation.IncompatibleConnectionType",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorIncompatibleConnectionTypeTest::RunTest(
    const FString& Parameters
)
{
    FFixture Fixture;

    if (!CheckFixture(*this, Fixture))
    {
        return false;
    }

    Fixture.Connections[0].ConnectionType =
        EConnectionType::Electrical;

    return ExpectError(
        *this,
        Fixture.Validate(),
        Code::IncompatibleConnectionType
    );
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineValidatorOccupiedAttachmentPointTest,
    "MachineBuilder.Validation.OccupiedAttachmentPoint",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineValidatorOccupiedAttachmentPointTest::RunTest(
    const FString& Parameters
)
{
    FFixture Fixture;

    if (!CheckFixture(*this, Fixture))
    {
        return false;
    }

    FMachineDesignConnection SecondConnection;

    SecondConnection.DesignConnectionID = FGuid::NewGuid();

    SecondConnection.NodeA =
        Fixture.Nodes[0].DesignNodeID;

    SecondConnection.NodeB =
        Fixture.Nodes[2].DesignNodeID;

    SecondConnection.SocketA =
        FName(TEXT("Socket_A"));

    SecondConnection.SocketB =
        FName(TEXT("Socket_B"));

    SecondConnection.ConnectionType =
        EConnectionType::Structural;

    Fixture.Connections.Add(SecondConnection);

    ExpectError(
        *this,
        Fixture.Validate(),
        Code::OccupiedAttachmentPoint
    );

    // Use another free attachment point.
    Fixture.Connections[1].SocketA =
        FName(TEXT("Socket_B"));

    const FMachineDesignValidationReport Report =
        Fixture.Validate();

    TestEqual(
        TEXT("Connections using independent sockets are valid"),
        Report.GetIssueCount(),
        0
    );

    return true;
}

#endif

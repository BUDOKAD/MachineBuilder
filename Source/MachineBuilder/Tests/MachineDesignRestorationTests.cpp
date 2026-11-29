#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Persistence/MachineDesignRestoration.h"

#include "Design/MachineDesign.h"
#include "Design/MachineDesignValidator.h"

#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"

#include "UObject/UObjectGlobals.h"
#include "UObject/StrongObjectPtr.h"

namespace MachineDesignRestorationTests
{
    using FRestoration = FMachineDesignRestoration;
    using FData = FMachineDesignRestorationData;
    using FResult = FMachineDesignPersistenceResult;

    using EStatus = EMachineDesignPersistenceStatus;
    using ECode = EMachineDesignValidationCode;

    // =================================================
    // TEST HELPERS
    // =================================================

    static FData MakeEmptyData()
    {
        FData Data;

        Data.SchemaVersion =
            FMachineDesign::CurrentSchemaVersion;

        Data.Identity.MachineDesignID =
            FGuid::NewGuid();

        Data.Identity.RevisionID =
            FGuid::NewGuid();

        Data.DisplayName =
            TEXT("Restoration Test Machine");

        Data.Description =
            TEXT("Restoration test description.");

        return Data;
    }

    static bool NodesMatch(
        const FMachineDesignNode& A,
        const FMachineDesignNode& B
    )
    {
        return
            A.DesignNodeID == B.DesignNodeID &&
            A.DefinitionIdentity == B.DefinitionIdentity &&
            A.RelativeTransform.Equals(
                B.RelativeTransform,
                0.0
            );
    }

    static bool ConnectionsMatch(
        const FMachineDesignConnection& A,
        const FMachineDesignConnection& B
    )
    {
        return
            A.DesignConnectionID ==
                B.DesignConnectionID &&
            A.NodeA == B.NodeA &&
            A.NodeB == B.NodeB &&
            A.SocketA == B.SocketA &&
            A.SocketB == B.SocketB &&
            A.ConnectionType == B.ConnectionType;
    }

    static bool MatchesData(
        const FMachineDesign& Design,
        const FData& Data
    )
    {
        if (Design.GetSchemaVersion() !=
                Data.SchemaVersion ||
            !(Design.GetIdentity() == Data.Identity) ||
            Design.GetParentRevisionID() !=
                Data.ParentRevisionID ||
            !Design.GetDisplayName().Equals(
                Data.DisplayName,
                ESearchCase::CaseSensitive
            ) ||
            !Design.GetDescription().Equals(
                Data.Description,
                ESearchCase::CaseSensitive
            ) ||
            Design.GetNodeCount() != Data.Nodes.Num() ||
            Design.GetConnectionCount() !=
                Data.Connections.Num())
        {
            return false;
        }

        for (int32 Index = 0;
             Index < Data.Nodes.Num();
             ++Index)
        {
            if (!NodesMatch(
                Design.GetNodes()[Index],
                Data.Nodes[Index]))
            {
                return false;
            }
        }

        for (int32 Index = 0;
             Index < Data.Connections.Num();
             ++Index)
        {
            if (!ConnectionsMatch(
                Design.GetConnections()[Index],
                Data.Connections[Index]))
            {
                return false;
            }
        }

        return true;
    }

    static FData CaptureDesign(
        const FMachineDesign& Design
    )
    {
        FData Data;

        Data.SchemaVersion =
            Design.GetSchemaVersion();

        Data.Identity =
            Design.GetIdentity();

        Data.ParentRevisionID =
            Design.GetParentRevisionID();

        Data.DisplayName =
            Design.GetDisplayName();

        Data.Description =
            Design.GetDescription();

        Data.Nodes =
            Design.GetNodes();

        Data.Connections =
            Design.GetConnections();

        return Data;
    }

    // =================================================
    // TEST FIXTURE
    // =================================================

    struct FFixture
    {
        TStrongObjectPtr<UMachinePartDefinition> Version1;
        TStrongObjectPtr<UMachinePartDefinition> Version2;

        FMachinePartRegistry Registry;

        FData Data = MakeEmptyData();

        FMachineDesign Output;

        FResult Result;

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
            if (!Version1.Get())
            {
                Error =
                    TEXT("Definition creation failed.");

                return;
            }

            Version1->PartID =
                FName(TEXT("RestorationTestPart"));

            Version1->MassKg = 10.0f;

            FMachineAttachmentPoint SocketA;

            SocketA.SocketName =
                FName(TEXT("MountA"));

            SocketA.ConnectionType =
                EConnectionType::Structural;

            FMachineAttachmentPoint SocketB =
                SocketA;

            SocketB.SocketName =
                FName(TEXT("MountB"));

            FMachineAttachmentPoint SocketC =
                SocketA;

            SocketC.SocketName =
                FName(TEXT("MountC"));

            Version1->AttachmentPoints.Add(SocketA);
            Version1->AttachmentPoints.Add(SocketB);
            Version1->AttachmentPoints.Add(SocketC);

            Version1->InitializeDefinitionIdentity();

            Version2.Reset(
                DuplicateObject<UMachinePartDefinition>(
                    Version1.Get(),
                    GetTransientPackage()
                )
            );

            if (!Version2.Get())
            {
                Error =
                    TEXT("Definition duplication failed.");

                return;
            }

            Version2->AdvanceDefinitionVersion();

            Version2->MassKg = 15.0f;

            if (!Registry.RegisterDefinition(
                    Version1.Get(),
                    Error) ||
                !Registry.RegisterDefinition(
                    Version2.Get(),
                    Error))
            {
                return;
            }

            // -----------------------------------------
            // THREE DESIGN NODES
            // -----------------------------------------

            FMachineDesignNode NodeA;

            NodeA.DesignNodeID =
                FGuid::NewGuid();

            NodeA.DefinitionIdentity =
                Version1->GetDefinitionIdentity();

            NodeA.RelativeTransform =
                FTransform::Identity;

            FMachineDesignNode NodeB;

            NodeB.DesignNodeID =
                FGuid::NewGuid();

            NodeB.DefinitionIdentity =
                Version2->GetDefinitionIdentity();

            NodeB.RelativeTransform =
                FTransform(
                    FRotator(12.5, 37.25, -18.75),
                    FVector(
                        123.456789,
                        -234.567891,
                        345.678912
                    ),
                    FVector(1.25, 0.75, 2.5)
                );

            FMachineDesignNode NodeC;

            NodeC.DesignNodeID =
                FGuid::NewGuid();

            NodeC.DefinitionIdentity =
                Version1->GetDefinitionIdentity();

            NodeC.RelativeTransform =
                FTransform(
                    FQuat::Identity,
                    FVector(-100.0, 50.0, 25.0),
                    FVector::OneVector
                );

            Data.Nodes =
            {
                NodeA,
                NodeB,
                NodeC
            };

            // -----------------------------------------
            // TWO DESIGN CONNECTIONS
            // -----------------------------------------

            FMachineDesignConnection ConnectionA;

            ConnectionA.DesignConnectionID =
                FGuid::NewGuid();

            ConnectionA.NodeA =
                NodeA.DesignNodeID;

            ConnectionA.SocketA =
                FName(TEXT("MountA"));

            ConnectionA.NodeB =
                NodeB.DesignNodeID;

            ConnectionA.SocketB =
                FName(TEXT("MountB"));

            ConnectionA.ConnectionType =
                EConnectionType::Structural;

            FMachineDesignConnection ConnectionB;

            ConnectionB.DesignConnectionID =
                FGuid::NewGuid();

            ConnectionB.NodeA =
                NodeB.DesignNodeID;

            ConnectionB.SocketA =
                FName(TEXT("MountA"));

            ConnectionB.NodeB =
                NodeC.DesignNodeID;

            ConnectionB.SocketB =
                FName(TEXT("MountB"));

            ConnectionB.ConnectionType =
                EConnectionType::Structural;

            Data.Connections =
            {
                ConnectionA,
                ConnectionB
            };

            bReady = true;
        }

        bool Restore()
        {
            Result = FRestoration::Restore(
                Data,
                Registry,
                Output
            );

            if (!Result.IsSuccess())
            {
                Error =
                    Result.Message.ToString();

                return false;
            }

            return true;
        }
    };

    static void ExpectFailure(
        FAutomationTestBase& Test,
        const FResult& Result,
        EStatus ExpectedStatus
    )
    {
        Test.TestFalse(
            TEXT("Restoration must fail"),
            Result.IsSuccess()
        );

        Test.TestTrue(
            TEXT("Expected failure status"),
            Result.Status == ExpectedStatus
        );

        Test.TestFalse(
            TEXT("Diagnostic message is provided"),
            Result.Message.IsEmpty()
        );

        Test.TestEqual(
            TEXT("No successful node count is published"),
            Result.NodeCount,
            0
        );

        Test.TestEqual(
            TEXT("No successful connection count is published"),
            Result.ConnectionCount,
            0
        );
    }

    static void ExpectValidationFailure(
        FAutomationTestBase& Test,
        FFixture& Fixture,
        EStatus ExpectedStatus,
        ECode ExpectedCode
    )
    {
        const FData Before =
            CaptureDesign(Fixture.Output);

        const FResult Result =
            FRestoration::Restore(
                Fixture.Data,
                Fixture.Registry,
                Fixture.Output
            );

        ExpectFailure(
            Test,
            Result,
            ExpectedStatus
        );

        Test.TestTrue(
            TEXT("Validation report contains errors"),
            Result.ValidationReport.HasErrors()
        );

        Test.TestTrue(
            TEXT("Expected validation issue is present"),
            Result.ValidationReport.HasIssue(
                ExpectedCode
            )
        );

        Test.TestTrue(
            TEXT("Previous output remains unchanged"),
            MatchesData(
                Fixture.Output,
                Before
            )
        );
    }
}

#define MB_RESTORATION_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineRestoration##TestName##Test, \
        "MachineBuilder.Persistence.Restoration." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineRestoration##TestName##Test::RunTest( \
        const FString& Parameters \
    )

#define MB_RESTORATION_FIXTURE() \
    using namespace MachineDesignRestorationTests; \
    FFixture Fixture; \
    if (!Fixture.bReady) \
    { \
        AddError(Fixture.Error); \
        return false; \
    }

#define MB_RESTORE() \
    if (!Fixture.Restore()) \
    { \
        AddError(Fixture.Error); \
        return false; \
    }

// =========================================================
// 01 - EMPTY DESIGN
// =========================================================

MB_RESTORATION_TEST(RestoreEmptyDesign)
{
    using namespace MachineDesignRestorationTests;

    const FData Data = MakeEmptyData();

    FMachinePartRegistry Registry;

    FMachineDesign Output;

    const FResult Result =
        FRestoration::Restore(
            Data,
            Registry,
            Output
        );

    TestTrue(
        TEXT("Empty design can be restored"),
        Result.IsSuccess()
    );

    TestTrue(
        TEXT("Empty design uses Success status"),
        Result.Status == EStatus::Success
    );

    TestTrue(
        TEXT("Empty design is valid"),
        Output.HasValidIdentity()
    );

    TestTrue(
        TEXT("Restored design is empty"),
        Output.IsEmpty()
    );

    TestTrue(
        TEXT("Empty design diagnostic is preserved"),
        Result.ValidationReport.HasIssue(
            ECode::EmptyDesign
        )
    );

    TestTrue(
        TEXT("All source data is preserved"),
        MatchesData(Output, Data)
    );

    TestEqual(
        TEXT("Restoration does not process JSON bytes"),
        Result.JsonSizeBytes,
        int64(0)
    );

    return true;
}

// =========================================================
// 02 - POPULATED DESIGN
// =========================================================

MB_RESTORATION_TEST(RestorePopulatedDesign)
{
    MB_RESTORATION_FIXTURE();
    MB_RESTORE();

    TestTrue(
        TEXT("Populated design restores successfully"),
        Fixture.Result.Status == EStatus::Success
    );

    TestEqual(
        TEXT("Three nodes restored"),
        Fixture.Output.GetNodeCount(),
        3
    );

    TestEqual(
        TEXT("Two connections restored"),
        Fixture.Output.GetConnectionCount(),
        2
    );

    TestEqual(
        TEXT("Result reports three nodes"),
        Fixture.Result.NodeCount,
        3
    );

    TestEqual(
        TEXT("Result reports two connections"),
        Fixture.Result.ConnectionCount,
        2
    );

    TestTrue(
        TEXT("Complete topology is preserved"),
        MatchesData(
            Fixture.Output,
            Fixture.Data
        )
    );

    return true;
}

// =========================================================
// 03 - DESIGN IDENTITY
// =========================================================

MB_RESTORATION_TEST(PreserveDesignIdentity)
{
    MB_RESTORATION_FIXTURE();

    Fixture.Output =
        FMachineDesign::CreateNew(
            TEXT("Previous Design")
        );

    const FMachineDesignIdentity PreviousIdentity =
        Fixture.Output.GetIdentity();

    MB_RESTORE();

    TestTrue(
        TEXT("Original design family is restored"),
        Fixture.Output.GetIdentity().MachineDesignID ==
            Fixture.Data.Identity.MachineDesignID
    );

    TestTrue(
        TEXT("Original revision is restored"),
        Fixture.Output.GetIdentity().RevisionID ==
            Fixture.Data.Identity.RevisionID
    );

    TestFalse(
        TEXT("Previous output identity is replaced"),
        Fixture.Output.GetIdentity() ==
            PreviousIdentity
    );

    MB_RESTORE();

    TestTrue(
        TEXT("Repeated restoration preserves identity"),
        Fixture.Output.GetIdentity() ==
            Fixture.Data.Identity
    );

    return true;
}

// =========================================================
// 04 - PARENT REVISION
// =========================================================

MB_RESTORATION_TEST(PreserveParentRevision)
{
    MB_RESTORATION_FIXTURE();

    Fixture.Data.ParentRevisionID =
        FGuid::NewGuid();

    MB_RESTORE();

    TestTrue(
        TEXT("Parent revision is preserved"),
        Fixture.Output.GetParentRevisionID() ==
            Fixture.Data.ParentRevisionID
    );

    Fixture.Data.ParentRevisionID =
        FGuid();

    MB_RESTORE();

    TestFalse(
        TEXT("Absent parent revision is restored"),
        Fixture.Output.GetParentRevisionID().IsValid()
    );

    return true;
}

// =========================================================
// 05 - METADATA
// =========================================================

MB_RESTORATION_TEST(PreserveMetadata)
{
    MB_RESTORATION_FIXTURE();

    Fixture.Data.DisplayName =
        TEXT("Za\u017C\u00F3\u0142\u0107 Machine");

    Fixture.Data.Description =
        TEXT("Prototype description\n")
        TEXT("\u65E5\u672C\u8A9E ")
        TEXT("\U0001F680\n")
        TEXT("\"Exact metadata\"");

    MB_RESTORE();

    TestTrue(
        TEXT("Display name remains exact"),
        Fixture.Output.GetDisplayName().Equals(
            Fixture.Data.DisplayName,
            ESearchCase::CaseSensitive
        )
    );

    TestTrue(
        TEXT("Description remains exact"),
        Fixture.Output.GetDescription().Equals(
            Fixture.Data.Description,
            ESearchCase::CaseSensitive
        )
    );

    TestEqual(
        TEXT("Design schema is preserved"),
        Fixture.Output.GetSchemaVersion(),
        Fixture.Data.SchemaVersion
    );

    return true;
}

// =========================================================
// 06 - NODE ORDER
// =========================================================

MB_RESTORATION_TEST(PreserveNodeOrder)
{
    MB_RESTORATION_FIXTURE();

    Fixture.Data.Nodes.Swap(0, 2);

    MB_RESTORE();

    if (!TestEqual(
        TEXT("Expected node count"),
        Fixture.Output.GetNodeCount(),
        Fixture.Data.Nodes.Num()))
    {
        return false;
    }

    for (int32 Index = 0;
         Index < Fixture.Data.Nodes.Num();
         ++Index)
    {
        TestTrue(
            TEXT("Node identity and ordering are preserved"),
            NodesMatch(
                Fixture.Output.GetNodes()[Index],
                Fixture.Data.Nodes[Index]
            )
        );
    }

    return true;
}

// =========================================================
// 07 - CONNECTION ORDER
// =========================================================

MB_RESTORATION_TEST(PreserveConnectionOrder)
{
    MB_RESTORATION_FIXTURE();

    Fixture.Data.Connections.Swap(0, 1);

    MB_RESTORE();

    if (!TestEqual(
        TEXT("Expected connection count"),
        Fixture.Output.GetConnectionCount(),
        Fixture.Data.Connections.Num()))
    {
        return false;
    }

    for (int32 Index = 0;
         Index < Fixture.Data.Connections.Num();
         ++Index)
    {
        TestTrue(
            TEXT("Connection identity and ordering are preserved"),
            ConnectionsMatch(
                Fixture.Output.GetConnections()[Index],
                Fixture.Data.Connections[Index]
            )
        );
    }

    return true;
}

// =========================================================
// 08 - DEFINITION VERSIONS
// =========================================================

MB_RESTORATION_TEST(PreserveDefinitionVersions)
{
    MB_RESTORATION_FIXTURE();
    MB_RESTORE();

    const FMachineDesignNode* NodeA =
        Fixture.Output.FindNode(
            Fixture.Data.Nodes[0].DesignNodeID
        );

    const FMachineDesignNode* NodeB =
        Fixture.Output.FindNode(
            Fixture.Data.Nodes[1].DesignNodeID
        );

    if (!TestNotNull(TEXT("Node A exists"), NodeA) ||
        !TestNotNull(TEXT("Node B exists"), NodeB))
    {
        return false;
    }

    TestEqual(
        TEXT("Version one is preserved"),
        NodeA->DefinitionIdentity.DefinitionVersion,
        1
    );

    TestEqual(
        TEXT("Version two is preserved"),
        NodeB->DefinitionIdentity.DefinitionVersion,
        2
    );

    TestTrue(
        TEXT("Both versions share their original family"),
        NodeA->DefinitionIdentity.PartDefinitionID ==
            NodeB->DefinitionIdentity.PartDefinitionID
    );

    return true;
}

// =========================================================
// 09 - TRANSFORMS
// =========================================================

MB_RESTORATION_TEST(PreserveTransforms)
{
    MB_RESTORATION_FIXTURE();
    MB_RESTORE();

    for (const FMachineDesignNode& Expected :
         Fixture.Data.Nodes)
    {
        const FMachineDesignNode* Actual =
            Fixture.Output.FindNode(
                Expected.DesignNodeID
            );

        if (!TestNotNull(
            TEXT("Restored node exists"),
            Actual))
        {
            return false;
        }

        TestTrue(
            TEXT("Exact transform is preserved"),
            Actual->RelativeTransform.Equals(
                Expected.RelativeTransform,
                0.0
            )
        );
    }

    return true;
}

// =========================================================
// 10 - ONE MISSING DEFINITION
// =========================================================

MB_RESTORATION_TEST(RestoreMissingDefinition)
{
    MB_RESTORATION_FIXTURE();

    if (!TestTrue(
        TEXT("Version two is unregistered"),
        Fixture.Registry.UnregisterDefinition(
            Fixture.Version2->GetDefinitionIdentity()
        )))
    {
        return false;
    }

    MB_RESTORE();

    TestTrue(
        TEXT("Missing definition produces warnings"),
        Fixture.Result.Status ==
            EStatus::SuccessWithWarnings
    );

    TestTrue(
        TEXT("Missing definition diagnostic is present"),
        Fixture.Result.ValidationReport.HasIssue(
            ECode::MissingPartDefinition
        )
    );

    TestFalse(
        TEXT("No validation errors are present"),
        Fixture.Result.ValidationReport.HasErrors()
    );

    TestTrue(
        TEXT("Missing definition is not substituted"),
        MatchesData(
            Fixture.Output,
            Fixture.Data
        )
    );

    return true;
}

// =========================================================
// 11 - ALL DEFINITIONS MISSING
// =========================================================

MB_RESTORATION_TEST(RestoreAllMissingDefinitions)
{
    MB_RESTORATION_FIXTURE();

    Fixture.Registry.Clear();

    MB_RESTORE();

    TestTrue(
        TEXT("Missing catalogue does not prevent restoration"),
        Fixture.Result.Status ==
            EStatus::SuccessWithWarnings
    );

    TestTrue(
        TEXT("Missing definitions are reported"),
        Fixture.Result.ValidationReport.HasIssue(
            ECode::MissingPartDefinition
        )
    );

    TestTrue(
        TEXT("Complete unresolved design survives"),
        MatchesData(
            Fixture.Output,
            Fixture.Data
        )
    );

    TestEqual(
        TEXT("All three nodes remain present"),
        Fixture.Output.GetNodeCount(),
        3
    );

    TestEqual(
        TEXT("Both connections remain present"),
        Fixture.Output.GetConnectionCount(),
        2
    );

    return true;
}

// =========================================================
// 12 - UNSUPPORTED SCHEMA
// =========================================================

MB_RESTORATION_TEST(RejectUnsupportedSchema)
{
    MB_RESTORATION_FIXTURE();
    MB_RESTORE();

    const FData Before =
        CaptureDesign(Fixture.Output);

    const int32 Versions[] =
    {
        -1,
        0,
        FMachineDesign::CurrentSchemaVersion + 1,
        MAX_int32
    };

    for (int32 Version : Versions)
    {
        Fixture.Data.SchemaVersion = Version;

        const FResult Result =
            FRestoration::Restore(
                Fixture.Data,
                Fixture.Registry,
                Fixture.Output
            );

        ExpectFailure(
            *this,
            Result,
            EStatus::UnsupportedSchemaVersion
        );

        TestEqual(
            TEXT("Correct schema field path"),
            Result.FieldPath,
            FString(
                TEXT("$.design.schemaVersion")
            )
        );

        TestTrue(
            TEXT("Previous design remains unchanged"),
            MatchesData(
                Fixture.Output,
                Before
            )
        );
    }

    return true;
}

// =========================================================
// 13 - INVALID DESIGN IDENTITY
// =========================================================

MB_RESTORATION_TEST(RejectInvalidIdentity)
{
    MB_RESTORATION_FIXTURE();
    MB_RESTORE();

    const FMachineDesignIdentity Original =
        Fixture.Data.Identity;

    Fixture.Data.Identity.MachineDesignID =
        FGuid();

    ExpectValidationFailure(
        *this,
        Fixture,
        EStatus::InvalidDesign,
        ECode::InvalidDesignIdentity
    );

    Fixture.Data.Identity = Original;

    Fixture.Data.Identity.RevisionID =
        FGuid();

    ExpectValidationFailure(
        *this,
        Fixture,
        EStatus::InvalidDesign,
        ECode::InvalidDesignIdentity
    );

    return true;
}

// =========================================================
// 14 - SELF-PARENT REVISION
// =========================================================

MB_RESTORATION_TEST(RejectSelfParentRevision)
{
    MB_RESTORATION_FIXTURE();
    MB_RESTORE();

    Fixture.Data.ParentRevisionID =
        Fixture.Data.Identity.RevisionID;

    ExpectValidationFailure(
        *this,
        Fixture,
        EStatus::InvalidDesign,
        ECode::InvalidParentRevision
    );

    return true;
}

// =========================================================
// 15 - DUPLICATE NODE ID
// =========================================================

MB_RESTORATION_TEST(RejectDuplicateNodeID)
{
    MB_RESTORATION_FIXTURE();
    MB_RESTORE();

    Fixture.Data.Nodes[1].DesignNodeID =
        Fixture.Data.Nodes[0].DesignNodeID;

    ExpectValidationFailure(
        *this,
        Fixture,
        EStatus::ValidationFailed,
        ECode::DuplicateNodeID
    );

    return true;
}

// =========================================================
// 16 - DUPLICATE CONNECTION ID
// =========================================================

MB_RESTORATION_TEST(RejectDuplicateConnectionID)
{
    MB_RESTORATION_FIXTURE();
    MB_RESTORE();

    Fixture.Data.Connections[1].DesignConnectionID =
        Fixture.Data.Connections[0].DesignConnectionID;

    ExpectValidationFailure(
        *this,
        Fixture,
        EStatus::ValidationFailed,
        ECode::DuplicateConnectionID
    );

    return true;
}

// =========================================================
// 17 - INVALID TRANSFORM
// =========================================================

MB_RESTORATION_TEST(RejectInvalidTransform)
{
    MB_RESTORATION_FIXTURE();
    MB_RESTORE();

    const FTransform Original =
        Fixture.Data.Nodes[1].RelativeTransform;

    Fixture.Data.Nodes[1].RelativeTransform.SetScale3D(
        FVector(1.0, 0.0, 1.0)
    );

    ExpectValidationFailure(
        *this,
        Fixture,
        EStatus::ValidationFailed,
        ECode::InvalidNodeTransform
    );

    Fixture.Data.Nodes[1].RelativeTransform =
        Original;

    Fixture.Data.Nodes[1].RelativeTransform.SetScale3D(
        FVector(1.0, -1.0, 1.0)
    );

    ExpectValidationFailure(
        *this,
        Fixture,
        EStatus::ValidationFailed,
        ECode::InvalidNodeTransform
    );

    return true;
}

// =========================================================
// 18 - MISSING CONNECTION ENDPOINT
// =========================================================

MB_RESTORATION_TEST(RejectMissingEndpoint)
{
    MB_RESTORATION_FIXTURE();
    MB_RESTORE();

    Fixture.Data.Connections[0].NodeB =
        FGuid::NewGuid();

    ExpectValidationFailure(
        *this,
        Fixture,
        EStatus::ValidationFailed,
        ECode::MissingConnectionNode
    );

    return true;
}

// =========================================================
// 19 - INCOMPATIBLE CONNECTION
// =========================================================

MB_RESTORATION_TEST(RejectIncompatibleConnection)
{
    MB_RESTORATION_FIXTURE();
    MB_RESTORE();

    Fixture.Data.Connections[0].ConnectionType =
        EConnectionType::Electrical;

    ExpectValidationFailure(
        *this,
        Fixture,
        EStatus::ValidationFailed,
        ECode::IncompatibleConnectionType
    );

    return true;
}

// =========================================================
// 20 - OCCUPIED SOCKET
// =========================================================

MB_RESTORATION_TEST(RejectOccupiedSocket)
{
    MB_RESTORATION_FIXTURE();
    MB_RESTORE();

    // Connection A already occupies MountB on Node B.
    // Connection B normally uses MountA on Node B.

    Fixture.Data.Connections[1].SocketA =
        FName(TEXT("MountB"));

    ExpectValidationFailure(
        *this,
        Fixture,
        EStatus::ValidationFailed,
        ECode::OccupiedAttachmentPoint
    );

    return true;
}

// =========================================================
// 21 - RESTORATION ATOMICITY
// =========================================================

MB_RESTORATION_TEST(RestorationAtomicity)
{
    MB_RESTORATION_FIXTURE();
    MB_RESTORE();

    const FData Before =
        CaptureDesign(Fixture.Output);

    // Prepare a different candidate with valid metadata.

    Fixture.Data.Identity.MachineDesignID =
        FGuid::NewGuid();

    Fixture.Data.Identity.RevisionID =
        FGuid::NewGuid();

    Fixture.Data.DisplayName =
        TEXT("Replacement Design");

    Fixture.Data.Description =
        TEXT("Replacement description.");

    // Introduce a late topology failure.

    Fixture.Data.Connections[1].NodeB =
        FGuid::NewGuid();

    const FResult FailedResult =
        FRestoration::Restore(
            Fixture.Data,
            Fixture.Registry,
            Fixture.Output
        );

    ExpectFailure(
        *this,
        FailedResult,
        EStatus::ValidationFailed
    );

    TestTrue(
        TEXT("Failed candidate does not replace the original"),
        MatchesData(
            Fixture.Output,
            Before
        )
    );

    // Repair the candidate and retry.

    Fixture.Data.Connections[1].NodeB =
        Fixture.Data.Nodes[2].DesignNodeID;

    MB_RESTORE();

    TestTrue(
        TEXT("Valid replacement is published"),
        MatchesData(
            Fixture.Output,
            Fixture.Data
        )
    );

    TestFalse(
        TEXT("Successful restoration replaces previous identity"),
        Fixture.Output.GetIdentity() ==
            Before.Identity
    );

    return true;
}

// =========================================================
// 22 - SOURCE DATA IMMUTABILITY
// =========================================================

MB_RESTORATION_TEST(SourceDataUnchanged)
{
    MB_RESTORATION_FIXTURE();

    Fixture.Data.ParentRevisionID =
        FGuid::NewGuid();

    const FData Before = Fixture.Data;

    MB_RESTORE();

    const FMachineDesign OriginalOutput =
        Fixture.Output;

    TestTrue(
        TEXT("Initial source data is preserved"),
        MatchesData(
            OriginalOutput,
            Before
        )
    );

    TestTrue(
        TEXT("Source data remains unchanged"),
        MatchesData(
            OriginalOutput,
            Fixture.Data
        )
    );

    Fixture.Registry.Clear();

    MB_RESTORE();

    TestTrue(
        TEXT("Unresolved restoration preserves source data"),
        MatchesData(
            OriginalOutput,
            Fixture.Data
        )
    );

    TestTrue(
        TEXT("Unresolved output matches original source"),
        MatchesData(
            Fixture.Output,
            Before
        )
    );

    TestTrue(
        TEXT("Missing catalogue produces warnings"),
        Fixture.Result.HasWarnings()
    );

    // Verify source and output own independent arrays.

    Fixture.Data.Nodes[0].RelativeTransform.SetTranslation(
        FVector(999.0, 888.0, 777.0)
    );

    TestTrue(
        TEXT("Later source changes do not alter output"),
        MatchesData(
            Fixture.Output,
            Before
        )
    );

    return true;
}

#undef MB_RESTORE
#undef MB_RESTORATION_FIXTURE
#undef MB_RESTORATION_TEST

#endif
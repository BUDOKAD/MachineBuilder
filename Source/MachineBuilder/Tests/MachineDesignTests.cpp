
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Identity/MachineIdentityTypes.h"
#include "Design/MachineDesign.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineDesignIdentityValidationTest,
    "MachineBuilder.Design.DesignIdentityValidation",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineDesignIdentityValidationTest::RunTest(
    const FString& Parameters
)
{
    FMachineDesignIdentity Identity;

    TestFalse(
        TEXT("Default identity is invalid"),
        Identity.IsValid()
    );

    Identity.MachineDesignID = FGuid::NewGuid();

    TestFalse(
        TEXT("Design ID without revision ID is invalid"),
        Identity.IsValid()
    );

    Identity.RevisionID = FGuid::NewGuid();

    TestTrue(
        TEXT("Both valid GUIDs form a valid identity"),
        Identity.IsValid()
    );

    Identity.MachineDesignID.Invalidate();

    TestFalse(
        TEXT("Revision ID without design ID is invalid"),
        Identity.IsValid()
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineDesignIdentityEqualityTest,
    "MachineBuilder.Design.DesignIdentityEquality",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineDesignIdentityEqualityTest::RunTest(
    const FString& Parameters
)
{
    FMachineDesignIdentity A;

    A.MachineDesignID = FGuid::NewGuid();
    A.RevisionID = FGuid::NewGuid();

    FMachineDesignIdentity B = A;

    TestTrue(
        TEXT("Identical design identities are equal"),
        A == B
    );

    TestEqual(
        TEXT("Equal identities have equal hashes"),
        GetTypeHash(A),
        GetTypeHash(B)
    );

    TSet<FMachineDesignIdentity> Identities;

    Identities.Add(A);
    Identities.Add(B);

    TestEqual(
        TEXT("Equal identities occupy one entry"),
        Identities.Num(),
        1
    );

    B.RevisionID = FGuid::NewGuid();

    TestTrue(
        TEXT("Different revisions are not equal"),
        A != B
    );

    Identities.Add(B);

    TestEqual(
        TEXT("Different revisions occupy separate entries"),
        Identities.Num(),
        2
    );

    B = A;
    B.MachineDesignID = FGuid::NewGuid();

    TestTrue(
        TEXT("Different design families are not equal"),
        A != B
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineCreateNewDesignTest,
    "MachineBuilder.Design.CreateNewDesign",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineCreateNewDesignTest::RunTest(
    const FString& Parameters
)
{
    const FMachineDesign Design =
        FMachineDesign::CreateNew(
            TEXT("Test Vehicle")
        );

    TestTrue(
        TEXT("New design has valid identity"),
        Design.HasValidIdentity()
    );

    TestEqual(
        TEXT("Schema version is current"),
        Design.GetSchemaVersion(),
        FMachineDesign::CurrentSchemaVersion
    );

    TestEqual(
        TEXT("Display name is preserved"),
        Design.GetDisplayName(),
        FString(TEXT("Test Vehicle"))
    );

    TestTrue(
        TEXT("Initial description is empty"),
        Design.GetDescription().IsEmpty()
    );

    TestFalse(
        TEXT("New design has no parent revision"),
        Design.GetParentRevisionID().IsValid()
    );

    TestTrue(
        TEXT("New design is empty"),
        Design.IsEmpty()
    );

    TestEqual(
        TEXT("New design has zero nodes"),
        Design.GetNodeCount(),
        0
    );

    TestEqual(
        TEXT("New design has zero connections"),
        Design.GetConnectionCount(),
        0
    );

    TestTrue(
        TEXT("Node array is empty"),
        Design.GetNodes().IsEmpty()
    );

    TestTrue(
        TEXT("Connection array is empty"),
        Design.GetConnections().IsEmpty()
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineUniqueDesignIdentitiesTest,
    "MachineBuilder.Design.UniqueDesignIdentities",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineUniqueDesignIdentitiesTest::RunTest(
    const FString& Parameters
)
{
    const FMachineDesign A =
        FMachineDesign::CreateNew(TEXT("Same Name"));

    const FMachineDesign B =
        FMachineDesign::CreateNew(TEXT("Same Name"));

    TestTrue(
        TEXT("First identity is valid"),
        A.HasValidIdentity()
    );

    TestTrue(
        TEXT("Second identity is valid"),
        B.HasValidIdentity()
    );

    TestTrue(
        TEXT("Independent designs have different design IDs"),
        A.GetIdentity().MachineDesignID !=
        B.GetIdentity().MachineDesignID
    );

    TestTrue(
        TEXT("Independent designs have different revision IDs"),
        A.GetIdentity().RevisionID !=
        B.GetIdentity().RevisionID
    );

    TestTrue(
        TEXT("Independent designs have different identities"),
        A.GetIdentity() != B.GetIdentity()
    );

    TestEqual(
        TEXT("Identical display names are allowed"),
        A.GetDisplayName(),
        B.GetDisplayName()
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineDefaultDesignStateTest,
    "MachineBuilder.Design.DefaultDesignState",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineDefaultDesignStateTest::RunTest(
    const FString& Parameters
)
{
    const FMachineDesign Design;

    TestFalse(
        TEXT("Default design has no valid identity"),
        Design.HasValidIdentity()
    );

    TestFalse(
        TEXT("Default design ID is invalid"),
        Design.GetIdentity().MachineDesignID.IsValid()
    );

    TestFalse(
        TEXT("Default revision ID is invalid"),
        Design.GetIdentity().RevisionID.IsValid()
    );

    TestFalse(
        TEXT("Default parent revision is invalid"),
        Design.GetParentRevisionID().IsValid()
    );

    TestTrue(
        TEXT("Default design is empty"),
        Design.IsEmpty()
    );

    TestTrue(
        TEXT("Default display name is empty"),
        Design.GetDisplayName().IsEmpty()
    );

    TestTrue(
        TEXT("Default description is empty"),
        Design.GetDescription().IsEmpty()
    );

    TestEqual(
        TEXT("Default schema version is current"),
        Design.GetSchemaVersion(),
        FMachineDesign::CurrentSchemaVersion
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineDesignNameNormalizationTest,
    "MachineBuilder.Design.DesignNameNormalization",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineDesignNameNormalizationTest::RunTest(
    const FString& Parameters
)
{
    const FMachineDesign DefaultName =
        FMachineDesign::CreateNew();

    const FMachineDesign EmptyName =
        FMachineDesign::CreateNew(TEXT(""));

    const FMachineDesign WhitespaceName =
        FMachineDesign::CreateNew(TEXT("   "));

    const FMachineDesign TrimmedName =
        FMachineDesign::CreateNew(
            TEXT("   Heavy Transport Vehicle   ")
        );

    TestEqual(
        TEXT("Default name is Untitled Machine"),
        DefaultName.GetDisplayName(),
        FString(TEXT("Untitled Machine"))
    );

    TestEqual(
        TEXT("Empty name uses fallback"),
        EmptyName.GetDisplayName(),
        FString(TEXT("Untitled Machine"))
    );

    TestEqual(
        TEXT("Whitespace-only name uses fallback"),
        WhitespaceName.GetDisplayName(),
        FString(TEXT("Untitled Machine"))
    );

    TestEqual(
        TEXT("Leading and trailing whitespace is removed"),
        TrimmedName.GetDisplayName(),
        FString(TEXT("Heavy Transport Vehicle"))
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineDesignCopyPreservesIdentityTest,
    "MachineBuilder.Design.DesignCopyPreservesIdentity",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineDesignCopyPreservesIdentityTest::RunTest(
    const FString& Parameters
)
{
    const FMachineDesign Original =
        FMachineDesign::CreateNew(
            TEXT("Original Design")
        );

    const FMachineDesign Copy = Original;

    TestTrue(
        TEXT("Copy preserves design identity"),
        Copy.GetIdentity() == Original.GetIdentity()
    );

    TestEqual(
        TEXT("Copy preserves schema version"),
        Copy.GetSchemaVersion(),
        Original.GetSchemaVersion()
    );

    TestTrue(
        TEXT("Copy preserves parent revision"),
        Copy.GetParentRevisionID() ==
        Original.GetParentRevisionID()
    );

    TestEqual(
        TEXT("Copy preserves display name"),
        Copy.GetDisplayName(),
        Original.GetDisplayName()
    );

    TestEqual(
        TEXT("Copy preserves description"),
        Copy.GetDescription(),
        Original.GetDescription()
    );

    TestEqual(
        TEXT("Copy preserves node count"),
        Copy.GetNodeCount(),
        Original.GetNodeCount()
    );

    TestEqual(
        TEXT("Copy preserves connection count"),
        Copy.GetConnectionCount(),
        Original.GetConnectionCount()
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineEmptyDesignQueriesTest,
    "MachineBuilder.Design.EmptyDesignQueries",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineEmptyDesignQueriesTest::RunTest(
    const FString& Parameters
)
{
    const FMachineDesign Design =
        FMachineDesign::CreateNew();

    const FGuid MissingID = FGuid::NewGuid();
    const FGuid InvalidID;

    TestFalse(
        TEXT("Missing node does not exist"),
        Design.HasNode(MissingID)
    );

    TestFalse(
        TEXT("Invalid node ID does not exist"),
        Design.HasNode(InvalidID)
    );

    TestFalse(
        TEXT("Missing connection does not exist"),
        Design.HasConnection(MissingID)
    );

    TestFalse(
        TEXT("Invalid connection ID does not exist"),
        Design.HasConnection(InvalidID)
    );

    TestNull(
        TEXT("Missing node lookup returns null"),
        Design.FindNode(MissingID)
    );

    TestNull(
        TEXT("Invalid node lookup returns null"),
        Design.FindNode(InvalidID)
    );

    TestNull(
        TEXT("Missing connection lookup returns null"),
        Design.FindConnection(MissingID)
    );

    TestNull(
        TEXT("Invalid connection lookup returns null"),
        Design.FindConnection(InvalidID)
    );

    TestTrue(
        TEXT("Missing node has no connections"),
        Design.GetConnectionsForNode(MissingID).IsEmpty()
    );

    TestTrue(
        TEXT("Invalid node has no connections"),
        Design.GetConnectionsForNode(InvalidID).IsEmpty()
    );

    return true;
}

#endif

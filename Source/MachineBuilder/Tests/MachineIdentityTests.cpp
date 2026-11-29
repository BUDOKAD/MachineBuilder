
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Identity/MachineIdentityTypes.h"
#include "Data/MachinePartDefinition.h"
#include "UObject/UObjectGlobals.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineIdentityValidationTest,
    "MachineBuilder.Identity.IdentityValidation",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineIdentityValidationTest::RunTest(
    const FString& Parameters
)
{
    FMachinePartDefinitionIdentity Identity;

    TestFalse(
        TEXT("Default identity is invalid"),
        Identity.IsValid()
    );

    Identity.PartDefinitionID = FGuid::NewGuid();

    TestTrue(
        TEXT("GUID and version 1 form a valid identity"),
        Identity.IsValid()
    );

    Identity.DefinitionVersion = 0;

    TestFalse(
        TEXT("Version zero is invalid"),
        Identity.IsValid()
    );

    Identity.DefinitionVersion = -1;

    TestFalse(
        TEXT("Negative version is invalid"),
        Identity.IsValid()
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineIdentityEqualityTest,
    "MachineBuilder.Identity.IdentityEquality",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineIdentityEqualityTest::RunTest(
    const FString& Parameters
)
{
    FMachinePartDefinitionIdentity A;
    A.PartDefinitionID = FGuid::NewGuid();

    FMachinePartDefinitionIdentity B = A;

    TestTrue(TEXT("Identical identities are equal"), A == B);

    B.DefinitionVersion = 2;

    TestTrue(
        TEXT("Different versions are not equal"),
        A != B
    );

    B = A;
    B.PartDefinitionID = FGuid::NewGuid();

    TestTrue(
        TEXT("Different GUIDs are not equal"),
        A != B
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineIdentityHashTest,
    "MachineBuilder.Identity.IdentityHash",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineIdentityHashTest::RunTest(
    const FString& Parameters
)
{
    FMachinePartDefinitionIdentity A;
    A.PartDefinitionID = FGuid::NewGuid();

    FMachinePartDefinitionIdentity B = A;

    TestEqual(
        TEXT("Equal identities have equal hashes"),
        GetTypeHash(A),
        GetTypeHash(B)
    );

    TSet<FMachinePartDefinitionIdentity> Identities;

    Identities.Add(A);
    Identities.Add(B);

    TestEqual(
        TEXT("Equal identities occupy one set entry"),
        Identities.Num(),
        1
    );

    B.DefinitionVersion = 2;
    Identities.Add(B);

    TestEqual(
        TEXT("Different versions occupy separate entries"),
        Identities.Num(),
        2
    );

    TMap<FMachinePartDefinitionIdentity, int32> Values;

    Values.Add(A, 100);
    Values.Add(B, 200);

    const int32* ValueA = Values.Find(A);
    const int32* ValueB = Values.Find(B);

    TestTrue(
        TEXT("Version 1 resolves correctly"),
        ValueA != nullptr && *ValueA == 100
    );

    TestTrue(
        TEXT("Version 2 resolves correctly"),
        ValueB != nullptr && *ValueB == 200
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineInitializeIdentityTest,
    "MachineBuilder.Identity.InitializeIdentity",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineInitializeIdentityTest::RunTest(
    const FString& Parameters
)
{
    UMachinePartDefinition* Definition =
        NewObject<UMachinePartDefinition>(
            GetTransientPackage(),
            NAME_None,
            RF_Transient
        );

    if (!TestNotNull(TEXT("Definition exists"), Definition))
    {
        return false;
    }

    TestFalse(
        TEXT("New definition has no initialized identity"),
        Definition->HasValidDefinitionIdentity()
    );

    FString Error;

    TestFalse(
        TEXT("Identity validation rejects missing GUID"),
        Definition->ValidateIdentity(Error)
    );

    TestFalse(
        TEXT("Validation provides an error"),
        Error.IsEmpty()
    );

    Definition->InitializeDefinitionIdentity();

    const FMachinePartDefinitionIdentity Original =
        Definition->GetDefinitionIdentity();

    TestTrue(
        TEXT("Initialized identity is valid"),
        Original.IsValid()
    );

    TestEqual(
        TEXT("Initial version is 1"),
        Original.DefinitionVersion,
        1
    );

    TestTrue(
        TEXT("Initialized definition passes validation"),
        Definition->ValidateIdentity(Error)
    );

    TestTrue(
        TEXT("Successful validation clears the error"),
        Error.IsEmpty()
    );

    Definition->InitializeDefinitionIdentity();

    TestTrue(
        TEXT("Repeated initialization preserves identity"),
        Definition->GetDefinitionIdentity() == Original
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineIndependentIdentityTest,
    "MachineBuilder.Identity.IndependentIdentity",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineIndependentIdentityTest::RunTest(
    const FString& Parameters
)
{
    UMachinePartDefinition* Original =
        NewObject<UMachinePartDefinition>(
            GetTransientPackage(),
            NAME_None,
            RF_Transient
        );

    Original->PartID = FName(TEXT("TestEngine"));
    Original->MassKg = 250.0f;

    Original->InitializeDefinitionIdentity();

    const FMachinePartDefinitionIdentity OriginalIdentity =
        Original->GetDefinitionIdentity();

    UMachinePartDefinition* Copy =
        DuplicateObject<UMachinePartDefinition>(
            Original,
            GetTransientPackage()
        );

    if (!TestNotNull(TEXT("Copy exists"), Copy))
    {
        return false;
    }

    TestTrue(
        TEXT("Duplicate initially shares identity"),
        Copy->GetDefinitionIdentity() == OriginalIdentity
    );

    Copy->AdvanceDefinitionVersion();
    Copy->CreateIndependentDefinitionIdentity();

    const FMachinePartDefinitionIdentity CopyIdentity =
        Copy->GetDefinitionIdentity();

    TestTrue(
        TEXT("Independent identity is valid"),
        CopyIdentity.IsValid()
    );

    TestTrue(
        TEXT("Independent definition has a new GUID"),
        CopyIdentity.PartDefinitionID !=
        OriginalIdentity.PartDefinitionID
    );

    TestEqual(
        TEXT("Independent version resets to 1"),
        CopyIdentity.DefinitionVersion,
        1
    );

    TestTrue(
        TEXT("Original identity remains unchanged"),
        Original->GetDefinitionIdentity() == OriginalIdentity
    );

    TestEqual(
        TEXT("Technical part ID is preserved"),
        Copy->PartID,
        Original->PartID
    );

    TestEqual(
        TEXT("Part mass is preserved"),
        Copy->MassKg,
        Original->MassKg
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineDefinitionVersioningTest,
    "MachineBuilder.Identity.DefinitionVersioning",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineDefinitionVersioningTest::RunTest(
    const FString& Parameters
)
{
    UMachinePartDefinition* Original =
        NewObject<UMachinePartDefinition>(
            GetTransientPackage(),
            NAME_None,
            RF_Transient
        );

    Original->AdvanceDefinitionVersion();

    TestFalse(
        TEXT("Version advance cannot initialize a GUID"),
        Original->HasValidDefinitionIdentity()
    );

    TestEqual(
        TEXT("Invalid identity retains version 1"),
        Original->GetDefinitionIdentity().DefinitionVersion,
        1
    );

    Original->InitializeDefinitionIdentity();

    const FMachinePartDefinitionIdentity OriginalIdentity =
        Original->GetDefinitionIdentity();

    UMachinePartDefinition* Copy =
        DuplicateObject<UMachinePartDefinition>(
            Original,
            GetTransientPackage()
        );

    if (!TestNotNull(TEXT("Copy exists"), Copy))
    {
        return false;
    }

    Copy->AdvanceDefinitionVersion();

    const FMachinePartDefinitionIdentity Version2 =
        Copy->GetDefinitionIdentity();

    TestTrue(
        TEXT("Version advance preserves GUID"),
        Version2.PartDefinitionID ==
        OriginalIdentity.PartDefinitionID
    );

    TestEqual(
        TEXT("Copy version is 2"),
        Version2.DefinitionVersion,
        2
    );

    TestTrue(
        TEXT("Original definition remains unchanged"),
        Original->GetDefinitionIdentity() == OriginalIdentity
    );

    Copy->InitializeDefinitionIdentity();

    TestTrue(
        TEXT("Initialization preserves advanced version"),
        Copy->GetDefinitionIdentity() == Version2
    );

    return true;
}

#endif

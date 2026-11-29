
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"
#include "UObject/UObjectGlobals.h"

namespace MachinePartRegistryTests
{
    static UMachinePartDefinition* CreateDefinition(
        const FName PartID = FName(TEXT("RegistryTestPart")),
        const bool bInitializeIdentity = true
    )
    {
        UMachinePartDefinition* Definition =
            NewObject<UMachinePartDefinition>(
                GetTransientPackage(),
                NAME_None,
                RF_Transient
            );

        Definition->PartID = PartID;
        Definition->MassKg = 10.0f;

        if (bInitializeIdentity)
        {
            Definition->InitializeDefinitionIdentity();
        }

        return Definition;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRegistryRegisterValidTest,
    "MachineBuilder.Catalogue.RegisterValidDefinition",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRegistryRegisterValidTest::RunTest(
    const FString& Parameters
)
{
    FMachinePartRegistry Registry;

    UMachinePartDefinition* Definition =
        MachinePartRegistryTests::CreateDefinition();

    FString Error = TEXT("Previous error");

    TestTrue(
        TEXT("Valid definition is registered"),
        Registry.RegisterDefinition(Definition, Error)
    );

    TestTrue(
        TEXT("Successful registration clears error"),
        Error.IsEmpty()
    );

    TestEqual(
        TEXT("Registry contains one definition"),
        Registry.GetRegisteredDefinitionCount(),
        1
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRegistryRejectNullTest,
    "MachineBuilder.Catalogue.RejectNullDefinition",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRegistryRejectNullTest::RunTest(
    const FString& Parameters
)
{
    FMachinePartRegistry Registry;
    FString Error;

    TestFalse(
        TEXT("Null definition is rejected"),
        Registry.RegisterDefinition(nullptr, Error)
    );

    TestFalse(TEXT("Error is provided"), Error.IsEmpty());

    TestEqual(
        TEXT("Registry remains empty"),
        Registry.GetRegisteredDefinitionCount(),
        0
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRegistryRejectIdentityTest,
    "MachineBuilder.Catalogue.RejectInvalidIdentity",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRegistryRejectIdentityTest::RunTest(
    const FString& Parameters
)
{
    FMachinePartRegistry Registry;

    UMachinePartDefinition* Definition =
        MachinePartRegistryTests::CreateDefinition(
            FName(TEXT("InvalidIdentityPart")),
            false
        );

    FString Error;

    TestFalse(
        TEXT("Definition without GUID is rejected"),
        Registry.RegisterDefinition(Definition, Error)
    );

    TestFalse(TEXT("Error is provided"), Error.IsEmpty());

    TestEqual(
        TEXT("Registry remains empty"),
        Registry.GetRegisteredDefinitionCount(),
        0
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRegistryRejectDefinitionTest,
    "MachineBuilder.Catalogue.RejectInvalidDefinition",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRegistryRejectDefinitionTest::RunTest(
    const FString& Parameters
)
{
    FMachinePartRegistry Registry;

    UMachinePartDefinition* Definition =
        MachinePartRegistryTests::CreateDefinition();

    Definition->MassKg = -10.0f;

    FString Error;

    TestFalse(
        TEXT("Definition with negative mass is rejected"),
        Registry.RegisterDefinition(Definition, Error)
    );

    TestFalse(TEXT("Error is provided"), Error.IsEmpty());

    TestEqual(
        TEXT("Registry remains empty"),
        Registry.GetRegisteredDefinitionCount(),
        0
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRegistryRejectDuplicateTest,
    "MachineBuilder.Catalogue.RejectDuplicateIdentity",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRegistryRejectDuplicateTest::RunTest(
    const FString& Parameters
)
{
    FMachinePartRegistry Registry;

    UMachinePartDefinition* Original =
        MachinePartRegistryTests::CreateDefinition();

    UMachinePartDefinition* Copy =
        DuplicateObject<UMachinePartDefinition>(
            Original,
            GetTransientPackage()
        );

    if (!TestNotNull(TEXT("Copy exists"), Copy))
    {
        return false;
    }

    FString Error;

    TestTrue(
        TEXT("Original definition is registered"),
        Registry.RegisterDefinition(Original, Error)
    );

    TestFalse(
        TEXT("Conflicting definition is rejected"),
        Registry.RegisterDefinition(Copy, Error)
    );

    TestFalse(TEXT("Conflict error is provided"), Error.IsEmpty());

    TestEqual(
        TEXT("Registry still contains one definition"),
        Registry.GetRegisteredDefinitionCount(),
        1
    );

    TestTrue(
        TEXT("Original definition is not replaced"),
        Registry.FindDefinition(
            Original->GetDefinitionIdentity()
        ) == Original
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRegistryRegisterTwiceTest,
    "MachineBuilder.Catalogue.RegisterSameDefinitionTwice",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRegistryRegisterTwiceTest::RunTest(
    const FString& Parameters
)
{
    FMachinePartRegistry Registry;

    UMachinePartDefinition* Definition =
        MachinePartRegistryTests::CreateDefinition();

    FString Error;

    TestTrue(
        TEXT("First registration succeeds"),
        Registry.RegisterDefinition(Definition, Error)
    );

    TestTrue(
        TEXT("Second registration succeeds"),
        Registry.RegisterDefinition(Definition, Error)
    );

    TestEqual(
        TEXT("Definition is not duplicated"),
        Registry.GetRegisteredDefinitionCount(),
        1
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRegistryDifferentVersionsTest,
    "MachineBuilder.Catalogue.RegisterDifferentVersions",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRegistryDifferentVersionsTest::RunTest(
    const FString& Parameters
)
{
    FMachinePartRegistry Registry;

    UMachinePartDefinition* Version1 =
        MachinePartRegistryTests::CreateDefinition();

    UMachinePartDefinition* Version2 =
        DuplicateObject<UMachinePartDefinition>(
            Version1,
            GetTransientPackage()
        );

    if (!TestNotNull(TEXT("Version 2 exists"), Version2))
    {
        return false;
    }

    Version2->AdvanceDefinitionVersion();

    FString Error;

    TestTrue(
        TEXT("Version 1 is registered"),
        Registry.RegisterDefinition(Version1, Error)
    );

    TestTrue(
        TEXT("Version 2 is registered"),
        Registry.RegisterDefinition(Version2, Error)
    );

    TestEqual(
        TEXT("Both versions coexist"),
        Registry.GetRegisteredDefinitionCount(),
        2
    );

    TestTrue(
        TEXT("Version 1 resolves correctly"),
        Registry.FindDefinition(
            Version1->GetDefinitionIdentity()
        ) == Version1
    );

    TestTrue(
        TEXT("Version 2 resolves correctly"),
        Registry.FindDefinition(
            Version2->GetDefinitionIdentity()
        ) == Version2
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRegistryFindDefinitionTest,
    "MachineBuilder.Catalogue.FindDefinition",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRegistryFindDefinitionTest::RunTest(
    const FString& Parameters
)
{
    FMachinePartRegistry Registry;

    UMachinePartDefinition* Definition =
        MachinePartRegistryTests::CreateDefinition();

    FString Error;

    TestTrue(
        TEXT("Definition is registered"),
        Registry.RegisterDefinition(Definition, Error)
    );

    const FMachinePartDefinitionIdentity Identity =
        Definition->GetDefinitionIdentity();

    TestTrue(
        TEXT("Registered definition is found"),
        Registry.FindDefinition(Identity) == Definition
    );

    TestTrue(
        TEXT("Registry contains the identity"),
        Registry.ContainsDefinition(Identity)
    );

    FMachinePartDefinitionIdentity MissingVersion = Identity;
    MissingVersion.DefinitionVersion = 2;

    TestNull(
        TEXT("Unregistered version is not found"),
        Registry.FindDefinition(MissingVersion)
    );

    TestFalse(
        TEXT("Unregistered version is not contained"),
        Registry.ContainsDefinition(MissingVersion)
    );

    const FMachinePartDefinitionIdentity InvalidIdentity;

    TestNull(
        TEXT("Invalid identity is not found"),
        Registry.FindDefinition(InvalidIdentity)
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRegistryUnregisterTest,
    "MachineBuilder.Catalogue.UnregisterDefinition",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRegistryUnregisterTest::RunTest(
    const FString& Parameters
)
{
    FMachinePartRegistry Registry;

    UMachinePartDefinition* Definition =
        MachinePartRegistryTests::CreateDefinition();

    FString Error;

    TestTrue(
        TEXT("Definition is registered"),
        Registry.RegisterDefinition(Definition, Error)
    );

    const FMachinePartDefinitionIdentity Identity =
        Definition->GetDefinitionIdentity();

    TestTrue(
        TEXT("Definition is unregistered"),
        Registry.UnregisterDefinition(Identity)
    );

    TestFalse(
        TEXT("Second removal reports missing entry"),
        Registry.UnregisterDefinition(Identity)
    );

    TestFalse(
        TEXT("Removed definition is no longer contained"),
        Registry.ContainsDefinition(Identity)
    );

    TestEqual(
        TEXT("Registry is empty"),
        Registry.GetRegisteredDefinitionCount(),
        0
    );

    TestTrue(
        TEXT("Unregister does not destroy definition"),
        IsValid(Definition)
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRegistryRemoveInvalidTest,
    "MachineBuilder.Catalogue.RemoveInvalidEntries",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRegistryRemoveInvalidTest::RunTest(
    const FString& Parameters
)
{
    FMachinePartRegistry Registry;

    UMachinePartDefinition* Definition =
        MachinePartRegistryTests::CreateDefinition();

    UMachinePartDefinition* Unchanged =
        MachinePartRegistryTests::CreateDefinition(
            FName(TEXT("UnchangedPart"))
        );

    FString Error;

    TestTrue(
        TEXT("First definition is registered"),
        Registry.RegisterDefinition(Definition, Error)
    );

    TestTrue(
        TEXT("Second definition is registered"),
        Registry.RegisterDefinition(Unchanged, Error)
    );

    const FMachinePartDefinitionIdentity OldIdentity =
        Definition->GetDefinitionIdentity();

    Definition->AdvanceDefinitionVersion();

    TestNull(
        TEXT("Stale identity is not resolved"),
        Registry.FindDefinition(OldIdentity)
    );

    Registry.RemoveInvalidEntries();

    TestFalse(
        TEXT("Stale entry was physically removed"),
        Registry.UnregisterDefinition(OldIdentity)
    );

    TestEqual(
        TEXT("Unchanged entry is preserved"),
        Registry.GetRegisteredDefinitionCount(),
        1
    );

    TestTrue(
        TEXT("Changed identity can be registered again"),
        Registry.RegisterDefinition(Definition, Error)
    );

    TestEqual(
        TEXT("Registry contains both current identities"),
        Registry.GetRegisteredDefinitionCount(),
        2
    );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRegistryClearTest,
    "MachineBuilder.Catalogue.ClearRegistry",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRegistryClearTest::RunTest(
    const FString& Parameters
)
{
    FMachinePartRegistry Registry;

    UMachinePartDefinition* A =
        MachinePartRegistryTests::CreateDefinition(
            FName(TEXT("PartA"))
        );

    UMachinePartDefinition* B =
        MachinePartRegistryTests::CreateDefinition(
            FName(TEXT("PartB"))
        );

    FString Error;

    TestTrue(
        TEXT("First definition is registered"),
        Registry.RegisterDefinition(A, Error)
    );

    TestTrue(
        TEXT("Second definition is registered"),
        Registry.RegisterDefinition(B, Error)
    );

    TestEqual(
        TEXT("Registry initially contains two entries"),
        Registry.GetRegisteredDefinitionCount(),
        2
    );

    Registry.Clear();

    TestEqual(
        TEXT("Registry is empty after clear"),
        Registry.GetRegisteredDefinitionCount(),
        0
    );

    TestFalse(
        TEXT("First identity is no longer contained"),
        Registry.ContainsDefinition(
            A->GetDefinitionIdentity()
        )
    );

    TestFalse(
        TEXT("Second identity is no longer contained"),
        Registry.ContainsDefinition(
            B->GetDefinitionIdentity()
        )
    );

    TestTrue(
        TEXT("Definitions are not destroyed"),
        IsValid(A) && IsValid(B)
    );

    return true;
}

#endif

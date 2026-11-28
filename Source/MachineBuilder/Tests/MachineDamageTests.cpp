
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Building/MachinePartVisualComponent.h"

namespace MachineDamageTestHelpers
{
    static FMachineHitRecord MakeValidHitRecord(const FGuid& NodeID)
    {
        FMachineHitRecord Record;

        Record.NodeID = NodeID;
        Record.LocalPosition = FVector(10.0f, 20.0f, 30.0f);
        Record.LocalNormal = FVector(0.0f, 0.0f, 1.0f);
        Record.DamageType = EMachineDamageType::Penetration;
        Record.HitStrength = 25.0f;
        Record.HitRadius = 5.0f;

        return Record;
    }

    static UMachinePartVisualComponent* CreateTestComponent()
    {
        return NewObject<UMachinePartVisualComponent>(
            GetTransientPackage()
        );
    }
}

// ============================================================
// 1. Multiple hits and unique IDs
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineDamageAddMultipleHitsTest,
    "MachineBuilder.Damage.AddMultipleHits",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineDamageAddMultipleHitsTest::RunTest(
    const FString& Parameters)
{
    UMachinePartVisualComponent* Component =
        MachineDamageTestHelpers::CreateTestComponent();

    const FGuid NodeID = FGuid::NewGuid();

    FGuid HitID1;
    FGuid HitID2;

    FString Error;

    FMachineHitRecord Hit1 =
        MachineDamageTestHelpers::MakeValidHitRecord(NodeID);

    FMachineHitRecord Hit2 =
        MachineDamageTestHelpers::MakeValidHitRecord(NodeID);

    Hit2.DamageType = EMachineDamageType::Fragmentation;

    TestTrue(
        TEXT("First hit should be registered"),
        Component->AddHitRecord(
            MoveTemp(Hit1),
            HitID1,
            Error
        )
    );

    TestTrue(
        TEXT("Second hit should be registered"),
        Component->AddHitRecord(
            MoveTemp(Hit2),
            HitID2,
            Error
        )
    );

    TestEqual(
        TEXT("Component should contain two hit records"),
        Component->GetHitRecords().Num(),
        2
    );

    TestTrue(
        TEXT("First Hit ID should be valid"),
        HitID1.IsValid()
    );

    TestTrue(
        TEXT("Second Hit ID should be valid"),
        HitID2.IsValid()
    );

    TestTrue(
        TEXT("Generated Hit IDs should be unique"),
        HitID1 != HitID2
    );

    return true;
}

// ============================================================
// 2. Invalid hit data
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineDamageRejectInvalidHitTest,
    "MachineBuilder.Damage.RejectInvalidHit",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineDamageRejectInvalidHitTest::RunTest(
    const FString& Parameters)
{
    UMachinePartVisualComponent* Component =
        MachineDamageTestHelpers::CreateTestComponent();

    const FGuid NodeID = FGuid::NewGuid();

    FString Error;
    FGuid HitID;

    // Invalid Node ID.

    FMachineHitRecord InvalidNode =
        MachineDamageTestHelpers::MakeValidHitRecord(FGuid());

    TestFalse(
        TEXT("Invalid Node ID should be rejected"),
        Component->AddHitRecord(
            MoveTemp(InvalidNode),
            HitID,
            Error
        )
    );

    // Invalid normal.

    FMachineHitRecord InvalidNormal =
        MachineDamageTestHelpers::MakeValidHitRecord(NodeID);

    InvalidNormal.LocalNormal = FVector::ZeroVector;

    TestFalse(
        TEXT("Zero normal should be rejected"),
        Component->AddHitRecord(
            MoveTemp(InvalidNormal),
            HitID,
            Error
        )
    );

    // Invalid hit strength.

    FMachineHitRecord InvalidStrength =
        MachineDamageTestHelpers::MakeValidHitRecord(NodeID);

    InvalidStrength.HitStrength = 0.0f;

    TestFalse(
        TEXT("Zero hit strength should be rejected"),
        Component->AddHitRecord(
            MoveTemp(InvalidStrength),
            HitID,
            Error
        )
    );

    // Invalid hit radius.

    FMachineHitRecord InvalidRadius =
        MachineDamageTestHelpers::MakeValidHitRecord(NodeID);

    InvalidRadius.HitRadius = -1.0f;

    TestFalse(
        TEXT("Negative hit radius should be rejected"),
        Component->AddHitRecord(
            MoveTemp(InvalidRadius),
            HitID,
            Error
        )
    );

    // Invalid damage type.

    FMachineHitRecord InvalidDamageType =
        MachineDamageTestHelpers::MakeValidHitRecord(NodeID);

    InvalidDamageType.DamageType =
        static_cast<EMachineDamageType>(255);

    TestFalse(
        TEXT("Invalid damage type should be rejected"),
        Component->AddHitRecord(
            MoveTemp(InvalidDamageType),
            HitID,
            Error
        )
    );

    TestEqual(
        TEXT("No invalid hit should be stored"),
        Component->GetHitRecords().Num(),
        0
    );

    return true;
}

// ============================================================
// 3. Duplicate Hit ID
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineDamageDuplicateHitIDTest,
    "MachineBuilder.Damage.RejectDuplicateHitID",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineDamageDuplicateHitIDTest::RunTest(
    const FString& Parameters)
{
    UMachinePartVisualComponent* Component =
        MachineDamageTestHelpers::CreateTestComponent();

    const FGuid NodeID = FGuid::NewGuid();
    const FGuid CustomHitID(1, 2, 3, 4);

    FString Error;
    FGuid OutHitID;

    FMachineHitRecord Hit1 =
        MachineDamageTestHelpers::MakeValidHitRecord(NodeID);

    Hit1.HitID = CustomHitID;

    TestTrue(
        TEXT("First record with custom ID should succeed"),
        Component->AddHitRecord(
            MoveTemp(Hit1),
            OutHitID,
            Error
        )
    );

    TestTrue(
        TEXT("Returned ID should match custom ID"),
        OutHitID == CustomHitID
    );

    FMachineHitRecord Hit2 =
        MachineDamageTestHelpers::MakeValidHitRecord(NodeID);

    Hit2.HitID = CustomHitID;

    TestFalse(
        TEXT("Duplicate Hit ID should be rejected"),
        Component->AddHitRecord(
            MoveTemp(Hit2),
            OutHitID,
            Error
        )
    );

    TestEqual(
        TEXT("Only one hit record should remain"),
        Component->GetHitRecords().Num(),
        1
    );

    return true;
}

// ============================================================
// 4. Clear hit records
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineDamageClearHitRecordsTest,
    "MachineBuilder.Damage.ClearHitRecords",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineDamageClearHitRecordsTest::RunTest(
    const FString& Parameters)
{
    UMachinePartVisualComponent* Component =
        MachineDamageTestHelpers::CreateTestComponent();

    const FGuid NodeID = FGuid::NewGuid();

    FString Error;
    FGuid HitID;

    for (int32 Index = 0; Index < 3; ++Index)
    {
        FMachineHitRecord Hit =
            MachineDamageTestHelpers::MakeValidHitRecord(NodeID);

        TestTrue(
            TEXT("Hit should be registered"),
            Component->AddHitRecord(
                MoveTemp(Hit),
                HitID,
                Error
            )
        );
    }

    TestEqual(
        TEXT("Three hit records should exist"),
        Component->GetHitRecords().Num(),
        3
    );

    Component->ClearHitRecords();

    TestEqual(
        TEXT("All hit records should be removed"),
        Component->GetHitRecords().Num(),
        0
    );

    return true;
}

// ============================================================
// 5. Isolation between components
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineDamageComponentIsolationTest,
    "MachineBuilder.Damage.ComponentIsolation",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineDamageComponentIsolationTest::RunTest(
    const FString& Parameters)
{
    UMachinePartVisualComponent* ComponentA =
        MachineDamageTestHelpers::CreateTestComponent();

    UMachinePartVisualComponent* ComponentB =
        MachineDamageTestHelpers::CreateTestComponent();

    const FGuid NodeA = FGuid::NewGuid();
    const FGuid NodeB = FGuid::NewGuid();

    FString Error;
    FGuid HitID;

    FMachineHitRecord HitA =
        MachineDamageTestHelpers::MakeValidHitRecord(NodeA);

    FMachineHitRecord HitB =
        MachineDamageTestHelpers::MakeValidHitRecord(NodeB);

    TestTrue(
        TEXT("Hit should be registered in component A"),
        ComponentA->AddHitRecord(
            MoveTemp(HitA),
            HitID,
            Error
        )
    );

    TestEqual(
        TEXT("Component A should contain one hit"),
        ComponentA->GetHitRecords().Num(),
        1
    );

    TestEqual(
        TEXT("Component B should contain no hits"),
        ComponentB->GetHitRecords().Num(),
        0
    );

    TestTrue(
        TEXT("Hit should be registered in component B"),
        ComponentB->AddHitRecord(
            MoveTemp(HitB),
            HitID,
            Error
        )
    );

    TestEqual(
        TEXT("Component A should still contain one hit"),
        ComponentA->GetHitRecords().Num(),
        1
    );

    TestEqual(
        TEXT("Component B should contain one hit"),
        ComponentB->GetHitRecords().Num(),
        1
    );

    ComponentA->ClearHitRecords();

    TestEqual(
        TEXT("Clearing A should not affect B"),
        ComponentB->GetHitRecords().Num(),
        1
    );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

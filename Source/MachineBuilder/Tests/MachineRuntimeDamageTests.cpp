
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Damage/MachineDamageComponent.h"

namespace MachineRuntimeDamageTestHelpers
{
    static UMachineDamageComponent* CreateComponent()
    {
        return NewObject<UMachineDamageComponent>(
            GetTransientPackage()
        );
    }

    static FMachineDamageProfile MakeDefaultProfile()
    {
        FMachineDamageProfile Profile;

        Profile.MaxDurability = 100.0f;
        Profile.PenetrationResistance = 0.0f;
        Profile.FragmentationResistance = 0.0f;
        Profile.ElectricalResistance = 0.0f;
        Profile.LightDamageThreshold = 0.75f;
        Profile.HeavyDamageThreshold = 0.50f;

        return Profile;
    }
}

// ------------------------------------------------------------
// RegisterPart
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRuntimeDamageRegisterPartTest,
    "MachineBuilder.RuntimeDamage.RegisterPart",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRuntimeDamageRegisterPartTest::RunTest(
    const FString& Parameters
)
{
    UMachineDamageComponent* Component =
        MachineRuntimeDamageTestHelpers::CreateComponent();

    FMachineDamageProfile Profile =
        MachineRuntimeDamageTestHelpers::MakeDefaultProfile();

    Profile.MaxDurability = 250.0f;

    const FGuid NodeID = FGuid::NewGuid();

    FString Error;

    const bool bRegistered = Component->RegisterPart(
        NodeID,
        Profile,
        Error
    );

    if (!TestTrue(TEXT("Part registered"), bRegistered))
    {
        return false;
    }

    TestTrue(
        TEXT("Part exists"),
        Component->IsPartRegistered(NodeID)
    );

    TestEqual(
        TEXT("Registered part count"),
        Component->GetRegisteredPartCount(),
        1
    );

    FMachinePartDamageState State;

    if (!TestTrue(
        TEXT("Damage state retrieved"),
        Component->GetPartDamageState(NodeID, State)))
    {
        return false;
    }

    TestEqual(
        TEXT("Maximum durability"),
        State.MaxDurability,
        250.0f
    );

    TestEqual(
        TEXT("Current durability"),
        State.CurrentDurability,
        250.0f
    );

    TestTrue(
        TEXT("Initial stage is Pristine"),
        State.DamageStage == EMachineDamageStage::Pristine
    );

    TestTrue(
        TEXT("Part is not destroyed"),
        !State.IsDestroyed()
    );

    return true;
}

// ------------------------------------------------------------
// RejectDuplicatePart
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRuntimeDamageDuplicatePartTest,
    "MachineBuilder.RuntimeDamage.RejectDuplicatePart",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRuntimeDamageDuplicatePartTest::RunTest(
    const FString& Parameters
)
{
    UMachineDamageComponent* Component =
        MachineRuntimeDamageTestHelpers::CreateComponent();

    FMachineDamageProfile Profile =
        MachineRuntimeDamageTestHelpers::MakeDefaultProfile();

    const FGuid NodeID = FGuid::NewGuid();

    FString Error;

    if (!TestTrue(
        TEXT("First registration succeeds"),
        Component->RegisterPart(NodeID, Profile, Error)))
    {
        return false;
    }

    Profile.MaxDurability = 500.0f;

    TestFalse(
        TEXT("Duplicate registration rejected"),
        Component->RegisterPart(NodeID, Profile, Error)
    );

    TestEqual(
        TEXT("Only one part registered"),
        Component->GetRegisteredPartCount(),
        1
    );

    FMachinePartDamageState State;

    if (!TestTrue(
        TEXT("Original state retrieved"),
        Component->GetPartDamageState(NodeID, State)))
    {
        return false;
    }

    TestEqual(
        TEXT("Original durability preserved"),
        State.MaxDurability,
        100.0f
    );

    return true;
}

// ------------------------------------------------------------
// RejectInvalidProfile
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRuntimeDamageInvalidProfileTest,
    "MachineBuilder.RuntimeDamage.RejectInvalidProfile",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRuntimeDamageInvalidProfileTest::RunTest(
    const FString& Parameters
)
{
    UMachineDamageComponent* Component =
        MachineRuntimeDamageTestHelpers::CreateComponent();

    const FMachineDamageProfile DefaultProfile =
        MachineRuntimeDamageTestHelpers::MakeDefaultProfile();

    FMachineDamageProfile Profile = DefaultProfile;

    FString Error;

    Profile.MaxDurability = 0.0f;

    TestFalse(
        TEXT("Zero durability rejected"),
        Component->RegisterPart(
            FGuid::NewGuid(), Profile, Error
        )
    );

    Profile = DefaultProfile;
    Profile.PenetrationResistance = 1.5f;

    TestFalse(
        TEXT("Invalid resistance rejected"),
        Component->RegisterPart(
            FGuid::NewGuid(), Profile, Error
        )
    );

    Profile = DefaultProfile;
    Profile.LightDamageThreshold = 0.25f;
    Profile.HeavyDamageThreshold = 0.50f;

    TestFalse(
        TEXT("Invalid thresholds rejected"),
        Component->RegisterPart(
            FGuid::NewGuid(), Profile, Error
        )
    );

    Profile = DefaultProfile;
    Profile.RicochetAngleDegrees = 100.0f;

    TestFalse(
        TEXT("Invalid ricochet angle rejected"),
        Component->RegisterPart(
            FGuid::NewGuid(), Profile, Error
        )
    );

    Profile = DefaultProfile;
    Profile.RicochetDamageMultiplier = -0.1f;

    TestFalse(
        TEXT("Invalid ricochet multiplier rejected"),
        Component->RegisterPart(
            FGuid::NewGuid(), Profile, Error
        )
    );

    Profile = DefaultProfile;
    Profile.bCanRicochet = true;
    Profile.bUseImpactAngle = false;

    TestFalse(
        TEXT("Ricochet without angle calculation rejected"),
        Component->RegisterPart(
            FGuid::NewGuid(), Profile, Error
        )
    );

    TestFalse(
        TEXT("Invalid NodeID rejected"),
        Component->RegisterPart(
            FGuid(), DefaultProfile, Error
        )
    );

    TestEqual(
        TEXT("No invalid parts registered"),
        Component->GetRegisteredPartCount(),
        0
    );

    return true;
}

// ------------------------------------------------------------
// UnregisterPart
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRuntimeDamageUnregisterPartTest,
    "MachineBuilder.RuntimeDamage.UnregisterPart",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRuntimeDamageUnregisterPartTest::RunTest(
    const FString& Parameters
)
{
    UMachineDamageComponent* Component =
        MachineRuntimeDamageTestHelpers::CreateComponent();

    const FMachineDamageProfile Profile =
        MachineRuntimeDamageTestHelpers::MakeDefaultProfile();

    const FGuid NodeID = FGuid::NewGuid();

    FString Error;

    if (!TestTrue(
        TEXT("Part registered"),
        Component->RegisterPart(NodeID, Profile, Error)))
    {
        return false;
    }

    TestTrue(
        TEXT("Part unregistered"),
        Component->UnregisterPart(NodeID, Error)
    );

    TestFalse(
        TEXT("Part no longer exists"),
        Component->IsPartRegistered(NodeID)
    );

    TestEqual(
        TEXT("Registered part count is zero"),
        Component->GetRegisteredPartCount(),
        0
    );

    FMachinePartDamageState State;

    TestFalse(
        TEXT("Removed state cannot be retrieved"),
        Component->GetPartDamageState(NodeID, State)
    );

    TestFalse(
        TEXT("Repeated removal rejected"),
        Component->UnregisterPart(NodeID, Error)
    );

    return true;
}

// ------------------------------------------------------------
// BasicDamage
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRuntimeBasicDamageTest,
    "MachineBuilder.RuntimeDamage.BasicDamage",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRuntimeBasicDamageTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineRuntimeDamageTestHelpers;

    UMachineDamageComponent* Component = CreateComponent();

    const FGuid NodeID = FGuid::NewGuid();

    FString Error;

    if (!TestTrue(
        TEXT("Part registered"),
        Component->RegisterPart(
            NodeID, MakeDefaultProfile(), Error)))
    {
        return false;
    }

    FMachineDamageRequest Request;
    Request.NodeID = NodeID;
    Request.RawDamage = 20.0f;
    Request.DamageType = EMachineDamageType::Penetration;

    FMachineDamageResult Result;

    if (!TestTrue(
        TEXT("Damage applied"),
        Component->ApplyDamage(Request, Result, Error)))
    {
        return false;
    }

    TestEqual(
        TEXT("Previous durability"),
        Result.PreviousDurability,
        100.0f
    );

    TestEqual(
        TEXT("Effective damage"),
        Result.EffectiveDamage,
        20.0f
    );

    TestEqual(
        TEXT("Applied damage"),
        Result.AppliedDamage,
        20.0f
    );

    TestEqual(
        TEXT("Remaining durability"),
        Result.NewDurability,
        80.0f
    );

    TestFalse(
        TEXT("Damage stage unchanged"),
        Result.bStageChanged
    );

    FMachinePartDamageState State;

    if (!TestTrue(
        TEXT("State retrieved"),
        Component->GetPartDamageState(NodeID, State)))
    {
        return false;
    }

    TestEqual(
        TEXT("Stored durability"),
        State.CurrentDurability,
        80.0f
    );

    return true;
}

// ------------------------------------------------------------
// DamageResistance
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRuntimeDamageResistanceTest,
    "MachineBuilder.RuntimeDamage.DamageResistance",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRuntimeDamageResistanceTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineRuntimeDamageTestHelpers;

    UMachineDamageComponent* Component = CreateComponent();

    FMachineDamageProfile Profile = MakeDefaultProfile();

    Profile.PenetrationResistance = 0.25f;
    Profile.FragmentationResistance = 0.50f;
    Profile.ElectricalResistance = 0.75f;

    const EMachineDamageType Types[] =
    {
        EMachineDamageType::Penetration,
        EMachineDamageType::Fragmentation,
        EMachineDamageType::Electrical
    };

    const float ExpectedDamage[] =
    {
        30.0f,
        20.0f,
        10.0f
    };

    FString Error;

    for (int32 Index = 0; Index < 3; ++Index)
    {
        const FGuid NodeID = FGuid::NewGuid();

        if (!TestTrue(
            TEXT("Part registered"),
            Component->RegisterPart(NodeID, Profile, Error)))
        {
            return false;
        }

        FMachineDamageRequest Request;
        Request.NodeID = NodeID;
        Request.DamageType = Types[Index];
        Request.RawDamage = 40.0f;

        FMachineDamageResult Result;

        if (!TestTrue(
            TEXT("Damage applied"),
            Component->ApplyDamage(Request, Result, Error)))
        {
            return false;
        }

        TestEqual(
            TEXT("Effective damage after resistance"),
            Result.EffectiveDamage,
            ExpectedDamage[Index]
        );

        TestEqual(
            TEXT("Remaining durability"),
            Result.NewDurability,
            100.0f - ExpectedDamage[Index]
        );
    }

    return true;
}

// ------------------------------------------------------------
// DamageStages
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRuntimeDamageStagesTest,
    "MachineBuilder.RuntimeDamage.DamageStages",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRuntimeDamageStagesTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineRuntimeDamageTestHelpers;

    UMachineDamageComponent* Component = CreateComponent();

    const FGuid NodeID = FGuid::NewGuid();

    FString Error;

    if (!TestTrue(
        TEXT("Part registered"),
        Component->RegisterPart(
            NodeID, MakeDefaultProfile(), Error)))
    {
        return false;
    }

    const float DamageValues[] =
    {
        20.0f,
        5.0f,
        25.0f,
        50.0f
    };

    const float ExpectedDurability[] =
    {
        80.0f,
        75.0f,
        50.0f,
        0.0f
    };

    const EMachineDamageStage ExpectedStages[] =
    {
        EMachineDamageStage::Pristine,
        EMachineDamageStage::Light,
        EMachineDamageStage::Heavy,
        EMachineDamageStage::Destroyed
    };

    for (int32 Index = 0; Index < 4; ++Index)
    {
        FMachineDamageRequest Request;
        Request.NodeID = NodeID;
        Request.RawDamage = DamageValues[Index];

        FMachineDamageResult Result;

        if (!TestTrue(
            TEXT("Damage applied"),
            Component->ApplyDamage(Request, Result, Error)))
        {
            return false;
        }

        TestEqual(
            TEXT("Expected durability"),
            Result.NewDurability,
            ExpectedDurability[Index]
        );

        TestTrue(
            TEXT("Expected damage stage"),
            Result.NewStage == ExpectedStages[Index]
        );

        TestEqual(
            TEXT("Stage changed"),
            Result.bStageChanged,
            Index > 0
        );

        TestEqual(
            TEXT("Destroyed flag"),
            Result.bPartDestroyed,
            Index == 3
        );
    }

    return true;
}

// ------------------------------------------------------------
// OverkillDamage
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRuntimeOverkillDamageTest,
    "MachineBuilder.RuntimeDamage.OverkillDamage",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRuntimeOverkillDamageTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineRuntimeDamageTestHelpers;

    UMachineDamageComponent* Component = CreateComponent();

    const FGuid NodeID = FGuid::NewGuid();

    FString Error;

    if (!TestTrue(
        TEXT("Part registered"),
        Component->RegisterPart(
            NodeID, MakeDefaultProfile(), Error)))
    {
        return false;
    }

    FMachineDamageRequest Request;
    Request.NodeID = NodeID;
    Request.RawDamage = 250.0f;

    FMachineDamageResult Result;

    if (!TestTrue(
        TEXT("Overkill damage accepted"),
        Component->ApplyDamage(Request, Result, Error)))
    {
        return false;
    }

    TestEqual(
        TEXT("Effective damage"),
        Result.EffectiveDamage,
        250.0f
    );

    TestEqual(
        TEXT("Applied damage limited to durability"),
        Result.AppliedDamage,
        100.0f
    );

    TestEqual(
        TEXT("Durability cannot be negative"),
        Result.NewDurability,
        0.0f
    );

    TestTrue(
        TEXT("Part destroyed"),
        Result.bPartDestroyed
    );

    if (!TestTrue(
        TEXT("Repeated damage accepted"),
        Component->ApplyDamage(Request, Result, Error)))
    {
        return false;
    }

    TestEqual(
        TEXT("Destroyed part loses no additional durability"),
        Result.AppliedDamage,
        0.0f
    );

    TestFalse(
        TEXT("Destroyed stage remains unchanged"),
        Result.bStageChanged
    );

    TestTrue(
        TEXT("Part remains destroyed"),
        Result.bPartDestroyed
    );

    return true;
}

// ------------------------------------------------------------
// DamageImmunity
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRuntimeDamageImmunityTest,
    "MachineBuilder.RuntimeDamage.DamageImmunity",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRuntimeDamageImmunityTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineRuntimeDamageTestHelpers;

    UMachineDamageComponent* Component = CreateComponent();

    FMachineDamageProfile Profile = MakeDefaultProfile();
    Profile.ElectricalResistance = 1.0f;

    const FGuid NodeID = FGuid::NewGuid();

    FString Error;

    if (!TestTrue(
        TEXT("Part registered"),
        Component->RegisterPart(NodeID, Profile, Error)))
    {
        return false;
    }

    FMachineDamageRequest Request;
    Request.NodeID = NodeID;
    Request.RawDamage = 500.0f;
    Request.DamageType = EMachineDamageType::Electrical;

    FMachineDamageResult Result;

    if (!TestTrue(
        TEXT("Damage request accepted"),
        Component->ApplyDamage(Request, Result, Error)))
    {
        return false;
    }

    TestEqual(
        TEXT("Effective damage is zero"),
        Result.EffectiveDamage,
        0.0f
    );

    TestEqual(
        TEXT("Applied damage is zero"),
        Result.AppliedDamage,
        0.0f
    );

    TestEqual(
        TEXT("Full durability preserved"),
        Result.NewDurability,
        100.0f
    );

    TestFalse(
        TEXT("Stage unchanged"),
        Result.bStageChanged
    );

    return true;
}

// ------------------------------------------------------------
// RejectInvalidRequest
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRuntimeInvalidRequestTest,
    "MachineBuilder.RuntimeDamage.RejectInvalidRequest",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRuntimeInvalidRequestTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineRuntimeDamageTestHelpers;

    UMachineDamageComponent* Component = CreateComponent();

    const FGuid NodeID = FGuid::NewGuid();

    FString Error;

    if (!TestTrue(
        TEXT("Part registered"),
        Component->RegisterPart(
            NodeID, MakeDefaultProfile(), Error)))
    {
        return false;
    }

    FMachineDamageRequest Request;
    FMachineDamageResult Result;

    Request.NodeID = NodeID;
    Request.RawDamage = 0.0f;

    TestFalse(
        TEXT("Zero damage rejected"),
        Component->ApplyDamage(Request, Result, Error)
    );

    Request.RawDamage = -10.0f;

    TestFalse(
        TEXT("Negative damage rejected"),
        Component->ApplyDamage(Request, Result, Error)
    );

    Request.RawDamage = 20.0f;
    Request.DamageType =
        static_cast<EMachineDamageType>(255);

    TestFalse(
        TEXT("Invalid damage type rejected"),
        Component->ApplyDamage(Request, Result, Error)
    );

    Request.DamageType =
        EMachineDamageType::Penetration;

    Request.NodeID = FGuid();

    TestFalse(
        TEXT("Invalid NodeID rejected"),
        Component->ApplyDamage(Request, Result, Error)
    );

    Request.NodeID = FGuid::NewGuid();

    TestFalse(
        TEXT("Unregistered part rejected"),
        Component->ApplyDamage(Request, Result, Error)
    );

    FMachinePartDamageState State;

    if (!TestTrue(
        TEXT("Original state retrieved"),
        Component->GetPartDamageState(NodeID, State)))
    {
        return false;
    }

    TestEqual(
        TEXT("Rejected requests do not change durability"),
        State.CurrentDurability,
        100.0f
    );

    TestTrue(
        TEXT("Original stage preserved"),
        State.DamageStage == EMachineDamageStage::Pristine
    );

    return true;
}

// ------------------------------------------------------------
// PartIsolation
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRuntimePartIsolationTest,
    "MachineBuilder.RuntimeDamage.PartIsolation",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRuntimePartIsolationTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineRuntimeDamageTestHelpers;

    UMachineDamageComponent* Component = CreateComponent();

    const FMachineDamageProfile Profile =
        MakeDefaultProfile();

    const FGuid NodeA = FGuid::NewGuid();
    const FGuid NodeB = FGuid::NewGuid();

    FString Error;

    if (!TestTrue(
        TEXT("Part A registered"),
        Component->RegisterPart(NodeA, Profile, Error)))
    {
        return false;
    }

    if (!TestTrue(
        TEXT("Part B registered"),
        Component->RegisterPart(NodeB, Profile, Error)))
    {
        return false;
    }

    FMachineDamageRequest Request;
    Request.NodeID = NodeA;
    Request.RawDamage = 60.0f;

    FMachineDamageResult Result;

    if (!TestTrue(
        TEXT("Damage applied to Part A"),
        Component->ApplyDamage(Request, Result, Error)))
    {
        return false;
    }

    FMachinePartDamageState StateA;
    FMachinePartDamageState StateB;

    if (!TestTrue(
        TEXT("State A retrieved"),
        Component->GetPartDamageState(NodeA, StateA)))
    {
        return false;
    }

    if (!TestTrue(
        TEXT("State B retrieved"),
        Component->GetPartDamageState(NodeB, StateB)))
    {
        return false;
    }

    TestEqual(
        TEXT("Part A damaged"),
        StateA.CurrentDurability,
        40.0f
    );

    TestEqual(
        TEXT("Part B unaffected"),
        StateB.CurrentDurability,
        100.0f
    );

    TestTrue(
        TEXT("Part A heavily damaged"),
        StateA.DamageStage == EMachineDamageStage::Heavy
    );

    TestTrue(
        TEXT("Part B remains pristine"),
        StateB.DamageStage == EMachineDamageStage::Pristine
    );

    return true;
}


// ------------------------------------------------------------
// ImpactAngle
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRuntimeImpactAngleTest,
    "MachineBuilder.RuntimeDamage.ImpactAngle",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRuntimeImpactAngleTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineRuntimeDamageTestHelpers;

    UMachineDamageComponent* Component = CreateComponent();

    FMachineDamageProfile Profile = MakeDefaultProfile();

    Profile.bUseImpactAngle = true;
    Profile.bCanRicochet = false;
    Profile.MinimumAngleDamageMultiplier = 0.25f;
    Profile.AngleDamageExponent = 1.0f;

    const float Angles[] =
    {
        0.0f,
        60.0f,
        90.0f
    };

    const float ExpectedMultipliers[] =
    {
        1.0f,
        0.5f,
        0.25f
    };

    FString Error;

    for (int32 Index = 0; Index < 3; ++Index)
    {
        const FGuid NodeID = FGuid::NewGuid();

        if (!TestTrue(
            TEXT("Part registered"),
            Component->RegisterPart(NodeID, Profile, Error)))
        {
            return false;
        }

        const double Radians =
            FMath::DegreesToRadians(
                static_cast<double>(Angles[Index])
            );

        FMachineDamageRequest Request;

        Request.NodeID = NodeID;
        Request.RawDamage = 40.0f;
        Request.bHasImpactData = true;

        Request.ImpactNormal = FVector::UpVector;

        Request.ImpactDirection = FVector(
            FMath::Sin(Radians),
            0.0,
            -FMath::Cos(Radians)
        );

        FMachineDamageResult Result;

        if (!TestTrue(
            TEXT("Directional damage applied"),
            Component->ApplyDamage(Request, Result, Error)))
        {
            return false;
        }

        TestTrue(
            TEXT("Impact angle evaluated"),
            Result.bImpactAngleEvaluated
        );

        TestTrue(
            TEXT("Correct impact angle"),
            FMath::IsNearlyEqual(
                Result.ImpactAngleDegrees,
                Angles[Index],
                0.01f
            )
        );

        TestTrue(
            TEXT("Correct angle multiplier"),
            FMath::IsNearlyEqual(
                Result.AngleDamageMultiplier,
                ExpectedMultipliers[Index],
                0.001f
            )
        );

        TestTrue(
            TEXT("Correct effective damage"),
            FMath::IsNearlyEqual(
                Result.EffectiveDamage,
                40.0f * ExpectedMultipliers[Index],
                0.001f
            )
        );

        TestFalse(
            TEXT("Ricochet disabled"),
            Result.bRicochet
        );
    }

    return true;
}

// ------------------------------------------------------------
// Ricochet
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRuntimeRicochetTest,
    "MachineBuilder.RuntimeDamage.Ricochet",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRuntimeRicochetTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineRuntimeDamageTestHelpers;

    UMachineDamageComponent* Component = CreateComponent();

    FMachineDamageProfile Profile = MakeDefaultProfile();

    Profile.bUseImpactAngle = true;
    Profile.bCanRicochet = true;
    Profile.RicochetAngleDegrees = 70.0f;
    Profile.RicochetDamageMultiplier = 0.05f;
    Profile.PenetrationResistance = 0.20f;

    const float Angles[] =
    {
        69.0f,
        70.0f,
        71.0f,
        80.0f
    };

    FString Error;

    for (int32 Index = 0; Index < 4; ++Index)
    {
        const FGuid NodeID = FGuid::NewGuid();

        if (!TestTrue(
            TEXT("Part registered"),
            Component->RegisterPart(NodeID, Profile, Error)))
        {
            return false;
        }

        const double Radians =
            FMath::DegreesToRadians(
                static_cast<double>(Angles[Index])
            );

        FMachineDamageRequest Request;

        Request.NodeID = NodeID;
        Request.RawDamage = 100.0f;
        Request.bHasImpactData = true;

        Request.ImpactNormal = FVector::UpVector;

        Request.ImpactDirection = FVector(
            FMath::Sin(Radians),
            0.0,
            -FMath::Cos(Radians)
        );

        FMachineDamageResult Result;

        if (!TestTrue(
            TEXT("Impact processed"),
            Component->ApplyDamage(Request, Result, Error)))
        {
            return false;
        }

        const bool bExpectedRicochet =
            Angles[Index] >= Profile.RicochetAngleDegrees;

        TestEqual(
            TEXT("Expected ricochet state"),
            Result.bRicochet,
            bExpectedRicochet
        );

        if (bExpectedRicochet)
        {
            TestTrue(
                TEXT("Ricochet multiplier applied"),
                FMath::IsNearlyEqual(
                    Result.AngleDamageMultiplier,
                    0.05f,
                    0.001f
                )
            );

            TestTrue(
                TEXT("Ricochet damage reduced by resistance"),
                FMath::IsNearlyEqual(
                    Result.EffectiveDamage,
                    4.0f,
                    0.001f
                )
            );

            TestTrue(
                TEXT("Remaining durability after ricochet"),
                FMath::IsNearlyEqual(
                    Result.NewDurability,
                    96.0f,
                    0.001f
                )
            );
        }
    }

    return true;
}

// ------------------------------------------------------------
// ElectricalIgnoresAngle
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRuntimeElectricalAngleTest,
    "MachineBuilder.RuntimeDamage.ElectricalIgnoresAngle",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRuntimeElectricalAngleTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineRuntimeDamageTestHelpers;

    UMachineDamageComponent* Component = CreateComponent();

    FMachineDamageProfile Profile = MakeDefaultProfile();

    Profile.bUseImpactAngle = true;
    Profile.bCanRicochet = true;
    Profile.ElectricalResistance = 0.25f;

    const FGuid NodeID = FGuid::NewGuid();

    FString Error;

    if (!TestTrue(
        TEXT("Part registered"),
        Component->RegisterPart(NodeID, Profile, Error)))
    {
        return false;
    }

    FMachineDamageRequest Request;

    Request.NodeID = NodeID;
    Request.RawDamage = 40.0f;
    Request.DamageType = EMachineDamageType::Electrical;

    Request.bHasImpactData = true;
    Request.ImpactDirection = FVector::ForwardVector;
    Request.ImpactNormal = FVector::UpVector;

    FMachineDamageResult Result;

    if (!TestTrue(
        TEXT("Electrical damage applied"),
        Component->ApplyDamage(Request, Result, Error)))
    {
        return false;
    }

    TestFalse(
        TEXT("Electrical damage ignores impact angle"),
        Result.bImpactAngleEvaluated
    );

    TestFalse(
        TEXT("Electrical damage cannot ricochet"),
        Result.bRicochet
    );

    TestEqual(
        TEXT("Default angle multiplier preserved"),
        Result.AngleDamageMultiplier,
        1.0f
    );

    TestEqual(
        TEXT("Electrical resistance applied"),
        Result.EffectiveDamage,
        30.0f
    );

    TestEqual(
        TEXT("Remaining durability"),
        Result.NewDurability,
        70.0f
    );

    return true;
}

// ------------------------------------------------------------
// MissingImpactData
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRuntimeMissingImpactDataTest,
    "MachineBuilder.RuntimeDamage.MissingImpactData",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRuntimeMissingImpactDataTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineRuntimeDamageTestHelpers;

    UMachineDamageComponent* Component = CreateComponent();

    FMachineDamageProfile Profile = MakeDefaultProfile();

    Profile.bUseImpactAngle = true;
    Profile.bCanRicochet = true;

    const FGuid NodeID = FGuid::NewGuid();

    FString Error;

    if (!TestTrue(
        TEXT("Part registered"),
        Component->RegisterPart(NodeID, Profile, Error)))
    {
        return false;
    }

    FMachineDamageRequest Request;

    Request.NodeID = NodeID;
    Request.RawDamage = 30.0f;

    Request.bHasImpactData = false;
    Request.ImpactDirection = FVector::ZeroVector;
    Request.ImpactNormal = FVector::ZeroVector;

    FMachineDamageResult Result;

    if (!TestTrue(
        TEXT("Damage without impact data accepted"),
        Component->ApplyDamage(Request, Result, Error)))
    {
        return false;
    }

    TestFalse(
        TEXT("Impact angle not evaluated"),
        Result.bImpactAngleEvaluated
    );

    TestFalse(
        TEXT("No ricochet"),
        Result.bRicochet
    );

    TestEqual(
        TEXT("Default multiplier"),
        Result.AngleDamageMultiplier,
        1.0f
    );

    TestEqual(
        TEXT("Full damage applied"),
        Result.AppliedDamage,
        30.0f
    );

    TestEqual(
        TEXT("Remaining durability"),
        Result.NewDurability,
        70.0f
    );

    return true;
}

// ------------------------------------------------------------
// RejectInvalidImpact
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineRuntimeInvalidImpactTest,
    "MachineBuilder.RuntimeDamage.RejectInvalidImpact",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineRuntimeInvalidImpactTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineRuntimeDamageTestHelpers;

    UMachineDamageComponent* Component = CreateComponent();

    FMachineDamageProfile Profile = MakeDefaultProfile();

    Profile.bUseImpactAngle = true;
    Profile.bCanRicochet = true;

    const FGuid NodeID = FGuid::NewGuid();

    FString Error;

    if (!TestTrue(
        TEXT("Part registered"),
        Component->RegisterPart(NodeID, Profile, Error)))
    {
        return false;
    }

    FMachineDamageRequest Request;

    Request.NodeID = NodeID;
    Request.RawDamage = 30.0f;
    Request.bHasImpactData = true;

    FMachineDamageResult Result;

    // Invalid incoming direction.
    Request.ImpactDirection = FVector::ZeroVector;
    Request.ImpactNormal = FVector::UpVector;

    TestFalse(
        TEXT("Zero impact direction rejected"),
        Component->ApplyDamage(Request, Result, Error)
    );

    // Invalid surface normal.
    Request.ImpactDirection = -FVector::UpVector;
    Request.ImpactNormal = FVector::ZeroVector;

    TestFalse(
        TEXT("Zero surface normal rejected"),
        Component->ApplyDamage(Request, Result, Error)
    );

    // Direction pointing away from the surface.
    Request.ImpactDirection = FVector::UpVector;
    Request.ImpactNormal = FVector::UpVector;

    TestFalse(
        TEXT("Outgoing direction rejected"),
        Component->ApplyDamage(Request, Result, Error)
    );

    FMachinePartDamageState State;

    if (!TestTrue(
        TEXT("Damage state retrieved"),
        Component->GetPartDamageState(NodeID, State)))
    {
        return false;
    }

    TestEqual(
        TEXT("Invalid impacts do not change durability"),
        State.CurrentDurability,
        100.0f
    );

    TestTrue(
        TEXT("Damage stage preserved"),
        State.DamageStage == EMachineDamageStage::Pristine
    );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

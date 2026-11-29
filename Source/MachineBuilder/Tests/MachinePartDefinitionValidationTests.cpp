
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Data/MachinePartDefinition.h"
#include "Catalogue/MachinePartRegistry.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/StrongObjectPtr.h"

#include <limits>

namespace MachinePartDefinitionValidationTests
{
    struct FFixture
    {
        TStrongObjectPtr<UMachinePartDefinition> Definition;

        FString Error;

        FFixture()
            : Definition(
                NewObject<UMachinePartDefinition>(
                    GetTransientPackage(),
                    NAME_None,
                    RF_Transient
                )
            )
        {
            Definition->PartID =
                FName(TEXT("ValidationTestPart"));

            Definition->MassKg = 10.0f;

            Definition->Category =
                EMachinePartCategory::Structural;

            FMachineAttachmentPoint Point;

            Point.SocketName =
                FName(TEXT("MountA"));

            Point.ConnectionType =
                EConnectionType::Structural;

            Point.LocalTransform =
                FTransform::Identity;

            Point.SnapRadius = 25.0f;

            Definition->AttachmentPoints.Add(Point);

            Definition->InitializeDefinitionIdentity();
        }

        bool Validate()
        {
            return Definition->ValidateDefinition(Error);
        }

        void ExpectInvalid(
            FAutomationTestBase& Test,
            const TCHAR* ExpectedError
        )
        {
            Test.TestFalse(
                TEXT("Invalid definition is rejected"),
                Validate()
            );

            Test.TestTrue(
                TEXT("Expected validation error is returned"),
                Error.Contains(ExpectedError)
            );
        }
    };
}

#define MB_DEFINITION_VALIDATION_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineDefinitionValidation##TestName##Test, \
        "MachineBuilder.DefinitionValidation." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineDefinitionValidation##TestName##Test::RunTest( \
        const FString& Parameters \
    )

#define MB_DEFINITION_FIXTURE() \
    MachinePartDefinitionValidationTests::FFixture Fixture

// =========================================================
// VALID DEFINITION
// =========================================================

MB_DEFINITION_VALIDATION_TEST(ValidDefinition)
{
    MB_DEFINITION_FIXTURE();

    Fixture.Error = TEXT("Previous error");

    TestTrue(
        TEXT("Default valid definition passes validation"),
        Fixture.Validate()
    );

    TestTrue(
        TEXT("Successful validation clears error"),
        Fixture.Error.IsEmpty()
    );

    // Impact angle boundary values.

    Fixture.Definition->DamageProfile.RicochetAngleDegrees =
        0.0f;

    TestTrue(
        TEXT("Zero degrees is valid"),
        Fixture.Validate()
    );

    Fixture.Definition->DamageProfile.RicochetAngleDegrees =
        90.0f;

    TestTrue(
        TEXT("Ninety degrees is valid"),
        Fixture.Validate()
    );

    // Multiplier boundary values.

    Fixture.Definition->DamageProfile.RicochetDamageMultiplier =
        0.0f;

    Fixture.Definition->DamageProfile.MinimumAngleDamageMultiplier =
        1.0f;

    TestTrue(
        TEXT("Multiplier boundaries are valid"),
        Fixture.Validate()
    );

    // A mesh is not required for design-only data.

    TestNull(
        TEXT("Definition has no visual mesh"),
        Fixture.Definition->Mesh.Get()
    );

    TestTrue(
        TEXT("Meshless definition remains valid"),
        Fixture.Validate()
    );

    return true;
}

// =========================================================
// CATEGORY VALIDATION
// =========================================================

MB_DEFINITION_VALIDATION_TEST(RejectInvalidCategory)
{
    MB_DEFINITION_FIXTURE();

    Fixture.Definition->Category =
        static_cast<EMachinePartCategory>(255);

    Fixture.ExpectInvalid(
        *this,
        TEXT("category")
    );

    FMachinePartRegistry Registry;

    FString RegistryError;

    TestFalse(
        TEXT("Registry rejects invalid category"),
        Registry.RegisterDefinition(
            Fixture.Definition.Get(),
            RegistryError
        )
    );

    TestEqual(
        TEXT("Invalid definition is not registered"),
        Registry.GetRegisteredDefinitionCount(),
        0
    );

    Fixture.Definition->Category =
        EMachinePartCategory::Mechanical;

    TestTrue(
        TEXT("Corrected category is accepted"),
        Fixture.Validate()
    );

    return true;
}

// =========================================================
// CONNECTION TYPE VALIDATION
// =========================================================

MB_DEFINITION_VALIDATION_TEST(RejectInvalidConnectionType)
{
    MB_DEFINITION_FIXTURE();

    Fixture.Definition->AttachmentPoints[0].ConnectionType =
        static_cast<EConnectionType>(255);

    Fixture.ExpectInvalid(
        *this,
        TEXT("Invalid connection type")
    );

    Fixture.Definition->AttachmentPoints[0].ConnectionType =
        EConnectionType::Fixed;

    TestTrue(
        TEXT("Corrected connection type is accepted"),
        Fixture.Validate()
    );

    return true;
}

// =========================================================
// ATTACHMENT TRANSFORM VALIDATION
// =========================================================

MB_DEFINITION_VALIDATION_TEST(RejectInvalidAttachmentTransform)
{
    MB_DEFINITION_FIXTURE();

    FTransform& Transform =
        Fixture.Definition->AttachmentPoints[0].LocalTransform;

    Transform.SetScale3D(
        FVector(0.0, 1.0, 1.0)
    );

    Fixture.ExpectInvalid(
        *this,
        TEXT("Invalid local transform")
    );

    Transform.SetScale3D(
        FVector(1.0, -1.0, 1.0)
    );

    Fixture.ExpectInvalid(
        *this,
        TEXT("Invalid local transform")
    );

    Transform = FTransform::Identity;

    Transform.SetRotation(
        FQuat(0.0, 0.0, 0.0, 2.0)
    );

    Fixture.ExpectInvalid(
        *this,
        TEXT("Invalid local transform")
    );

    Transform = FTransform::Identity;

    TestTrue(
        TEXT("Restored attachment transform is accepted"),
        Fixture.Validate()
    );

    return true;
}

// =========================================================
// RICOCHET ANGLE
// =========================================================

MB_DEFINITION_VALIDATION_TEST(RejectInvalidRicochetAngle)
{
    MB_DEFINITION_FIXTURE();

    FMachineDamageProfile& Profile =
        Fixture.Definition->DamageProfile;

    Profile.bUseImpactAngle = false;
    Profile.bCanRicochet = false;

    Profile.RicochetAngleDegrees = -1.0f;

    Fixture.ExpectInvalid(
        *this,
        TEXT("RicochetAngleDegrees")
    );

    Profile.RicochetAngleDegrees = 91.0f;

    Fixture.ExpectInvalid(
        *this,
        TEXT("RicochetAngleDegrees")
    );

    Profile.RicochetAngleDegrees = 70.0f;

    TestTrue(
        TEXT("Corrected angle is accepted"),
        Fixture.Validate()
    );

    return true;
}

// =========================================================
// RICOCHET DAMAGE MULTIPLIER
// =========================================================

MB_DEFINITION_VALIDATION_TEST(RejectInvalidRicochetMultiplier)
{
    MB_DEFINITION_FIXTURE();

    FMachineDamageProfile& Profile =
        Fixture.Definition->DamageProfile;

    Profile.RicochetDamageMultiplier = -0.1f;

    Fixture.ExpectInvalid(
        *this,
        TEXT("RicochetDamageMultiplier")
    );

    Profile.RicochetDamageMultiplier = 1.1f;

    Fixture.ExpectInvalid(
        *this,
        TEXT("RicochetDamageMultiplier")
    );

    Profile.RicochetDamageMultiplier = 0.05f;

    TestTrue(
        TEXT("Corrected multiplier is accepted"),
        Fixture.Validate()
    );

    return true;
}

// =========================================================
// MINIMUM ANGLE DAMAGE MULTIPLIER
// =========================================================

MB_DEFINITION_VALIDATION_TEST(RejectInvalidMinimumAngleMultiplier)
{
    MB_DEFINITION_FIXTURE();

    FMachineDamageProfile& Profile =
        Fixture.Definition->DamageProfile;

    Profile.MinimumAngleDamageMultiplier = -0.1f;

    Fixture.ExpectInvalid(
        *this,
        TEXT("MinimumAngleDamageMultiplier")
    );

    Profile.MinimumAngleDamageMultiplier = 1.1f;

    Fixture.ExpectInvalid(
        *this,
        TEXT("MinimumAngleDamageMultiplier")
    );

    Profile.MinimumAngleDamageMultiplier = 0.25f;

    TestTrue(
        TEXT("Corrected multiplier is accepted"),
        Fixture.Validate()
    );

    return true;
}

// =========================================================
// ANGLE DAMAGE EXPONENT
// =========================================================

MB_DEFINITION_VALIDATION_TEST(RejectInvalidAngleExponent)
{
    MB_DEFINITION_FIXTURE();

    FMachineDamageProfile& Profile =
        Fixture.Definition->DamageProfile;

    Profile.AngleDamageExponent = 0.0f;

    Fixture.ExpectInvalid(
        *this,
        TEXT("AngleDamageExponent")
    );

    Profile.AngleDamageExponent = -1.0f;

    Fixture.ExpectInvalid(
        *this,
        TEXT("AngleDamageExponent")
    );

    Profile.AngleDamageExponent = 2.0f;

    TestTrue(
        TEXT("Positive exponent is accepted"),
        Fixture.Validate()
    );

    return true;
}

// =========================================================
// NON-FINITE NUMERIC VALUES
// =========================================================

MB_DEFINITION_VALIDATION_TEST(RejectNonFiniteValues)
{
    MB_DEFINITION_FIXTURE();

    const float NaN =
        std::numeric_limits<float>::quiet_NaN();

    const float Infinity =
        std::numeric_limits<float>::infinity();

    const float InvalidValues[] =
    {
        NaN,
        Infinity,
        -Infinity
    };

    FMachineDamageProfile& Profile =
        Fixture.Definition->DamageProfile;

    struct FNumericField
    {
        float* Value;
        const TCHAR* ExpectedError;
    };

    const FNumericField Fields[] =
    {
        {
            &Fixture.Definition->MassKg,
            TEXT("MassKg")
        },
        {
            &Profile.MaxDurability,
            TEXT("MaxDurability")
        },
        {
            &Profile.PenetrationResistance,
            TEXT("Damage resistances")
        },
        {
            &Profile.FragmentationResistance,
            TEXT("Damage resistances")
        },
        {
            &Profile.ElectricalResistance,
            TEXT("Damage resistances")
        },
        {
            &Profile.LightDamageThreshold,
            TEXT("Damage thresholds")
        },
        {
            &Profile.HeavyDamageThreshold,
            TEXT("Damage thresholds")
        },
        {
            &Profile.RicochetAngleDegrees,
            TEXT("RicochetAngleDegrees")
        },
        {
            &Profile.RicochetDamageMultiplier,
            TEXT("RicochetDamageMultiplier")
        },
        {
            &Profile.MinimumAngleDamageMultiplier,
            TEXT("MinimumAngleDamageMultiplier")
        },
        {
            &Profile.AngleDamageExponent,
            TEXT("AngleDamageExponent")
        },
        {
            &Fixture.Definition->AttachmentPoints[0].SnapRadius,
            TEXT("Invalid SnapRadius")
        }
    };

    for (const FNumericField& Field : Fields)
    {
        const float OriginalValue = *Field.Value;

        for (float InvalidValue : InvalidValues)
        {
            *Field.Value = InvalidValue;

            Fixture.ExpectInvalid(
                *this,
                Field.ExpectedError
            );
        }

        *Field.Value = OriginalValue;
    }

    TestTrue(
        TEXT("Restored numeric values are valid"),
        Fixture.Validate()
    );

    return true;
}

// =========================================================
// TEMPLATE IDENTITY PROTECTION
// =========================================================

MB_DEFINITION_VALIDATION_TEST(ProtectTemplateIdentity)
{
    UMachinePartDefinition* DefaultObject =
        GetMutableDefault<UMachinePartDefinition>();

    if (!TestNotNull(
        TEXT("Class default object exists"),
        DefaultObject))
    {
        return false;
    }

    if (!TestTrue(
        TEXT("Class default object is a template"),
        DefaultObject->IsTemplate()))
    {
        return false;
    }

    const FMachinePartDefinitionIdentity Before =
        DefaultObject->GetDefinitionIdentity();

    if (!TestFalse(
        TEXT("Class default object has no persistent identity"),
        Before.IsValid()))
    {
        return false;
    }

    DefaultObject->InitializeDefinitionIdentity();

    TestTrue(
        TEXT("Initialization does not modify template identity"),
        DefaultObject->GetDefinitionIdentity() == Before
    );

    DefaultObject->CreateIndependentDefinitionIdentity();

    TestTrue(
        TEXT("Independent identity creation does not modify template"),
        DefaultObject->GetDefinitionIdentity() == Before
    );

    DefaultObject->AdvanceDefinitionVersion();

    TestTrue(
        TEXT("Version advancement does not modify template"),
        DefaultObject->GetDefinitionIdentity() == Before
    );

    MB_DEFINITION_FIXTURE();

    TestTrue(
        TEXT("Regular definition can still initialize identity"),
        Fixture.Definition->HasValidDefinitionIdentity()
    );

    TestFalse(
        TEXT("Regular definition is not a template"),
        Fixture.Definition->IsTemplate()
    );

    return true;
}

#undef MB_DEFINITION_FIXTURE
#undef MB_DEFINITION_VALIDATION_TEST

#endif

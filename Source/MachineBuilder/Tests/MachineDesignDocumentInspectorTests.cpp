#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Persistence/MachineDesignDocumentInspector.h"
#include "Persistence/MachineDesignSerializer.h"
#include "Persistence/MachineDesignRestoration.h"
#include "Persistence/MachineDesignUtf8Codec.h"
#include "Persistence/MachineDesignJsonSchema.h"

#include "Design/MachineDesign.h"
#include "Catalogue/MachinePartRegistry.h"

namespace MachineDesignDocumentInspectorTests
{
    using FInspector =
        FMachineDesignDocumentInspector;

    using FInspection =
        FMachineDesignDocumentInspection;

    using FResult =
        FMachineDesignPersistenceResult;

    using ECondition =
        EMachineDesignDocumentCondition;

    using EStatus =
        EMachineDesignPersistenceStatus;

    using FSchema =
        FMachineDesignJsonSchema;

    // =================================================
    // TEST FIXTURE
    // =================================================

    struct FFixture
    {
        FMachinePartRegistry Registry;

        FMachineDesign Design;

        FString Json;
        FString Error;

        TArray<uint8> Bytes;

        bool bReady = false;

        explicit FFixture(
            bool bUnresolved = false,
            bool bUnicode = false)
        {
            FMachineDesignRestorationData Data;

            Data.SchemaVersion =
                FMachineDesign::CurrentSchemaVersion;

            Data.Identity.MachineDesignID =
                FGuid::NewGuid();

            Data.Identity.RevisionID =
                FGuid::NewGuid();

            Data.DisplayName =
                TEXT("Document Inspector Test");

            Data.Description =
                TEXT("Persistence hardening verification.");

            if (bUnicode)
            {
                Data.DisplayName =
                    TEXT("Za\u017C\u00F3\u0142\u0107");

                Data.Description =
                    TEXT("Polish: \u0141\u00F3d\u017A\n")
                    TEXT("Japanese: \u65E5\u672C\u8A9E\n")
                    TEXT("Emoji: \U0001F680");
            }

            if (bUnresolved)
            {
                // The definition deliberately does not
                // exist in the inspection catalogue.

                FMachineDesignNode Node;

                Node.DesignNodeID =
                    FGuid::NewGuid();

                Node.DefinitionIdentity.PartDefinitionID =
                    FGuid::NewGuid();

                Node.DefinitionIdentity.DefinitionVersion =
                    1;

                Node.RelativeTransform =
                    FTransform::Identity;

                Data.Nodes.Add(Node);
            }

            const FResult RestoreResult =
                FMachineDesignRestoration::Restore(
                    Data,
                    Registry,
                    Design
                );

            if (!RestoreResult.IsSuccess())
            {
                Error =
                    RestoreResult.Message.ToString();

                return;
            }

            const FResult SerializeResult =
                FMachineDesignSerializer::Serialize(
                    Design,
                    Registry,
                    Json
                );

            if (!SerializeResult.IsSuccess())
            {
                Error =
                    SerializeResult.Message.ToString();

                return;
            }

            bReady = Encode();
        }

        bool Encode()
        {
            const FResult Result =
                FMachineDesignUtf8Codec::Encode(
                    Json,
                    Bytes
                );

            if (!Result.IsSuccess())
            {
                Error =
                    Result.Message.ToString();

                return false;
            }

            return true;
        }

        FInspection Inspect() const
        {
            return FInspector::Inspect(Bytes);
        }
    };

    // =================================================
    // ASSERTION HELPERS
    // =================================================

    static bool CheckInspection(
        FAutomationTestBase& Test,
        const FInspection& Inspection,
        ECondition Expected)
    {
        const bool bMatches =
            Inspection.Condition == Expected;

        Test.TestTrue(
            TEXT("Expected document condition"),
            bMatches
        );

        if (!bMatches)
        {
            Test.AddError(
                FString::Printf(
                    TEXT("Expected condition %d, received %d. Status: %d. Diagnostic: %s"),
                    static_cast<int32>(Expected),
                    static_cast<int32>(
                        Inspection.Condition
                    ),
                    static_cast<int32>(
                        Inspection.Diagnostic.Status
                    ),
                    *Inspection.Diagnostic.Message.ToString()
                )
            );
        }

        const bool bExpectedValid =
            Expected == ECondition::Valid;

        const bool bExpectedCorrupted =
            Expected == ECondition::Corrupted;

        const bool bExpectedProtected =
            Expected == ECondition::Unsupported ||
            Expected == ECondition::Indeterminate;

        Test.TestEqual(
            TEXT("Validity helper is consistent"),
            Inspection.IsValidDocument(),
            bExpectedValid
        );

        Test.TestEqual(
            TEXT("Corruption helper is consistent"),
            Inspection.IsCorrupted(),
            bExpectedCorrupted
        );

        Test.TestEqual(
            TEXT("Protection helper is consistent"),
            Inspection.RequiresProtection(),
            bExpectedProtected
        );

        Test.TestEqual(
            TEXT("Diagnostic success matches condition"),
            Inspection.Diagnostic.IsSuccess(),
            bExpectedValid
        );

        Test.TestFalse(
            TEXT("Inspection provides a diagnostic"),
            Inspection.Diagnostic.Message.IsEmpty()
        );

        return bMatches;
    }
}

#define MB_INSPECTOR_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineDocumentInspector##TestName##Test, \
        "MachineBuilder.Persistence.DocumentInspector." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineDocumentInspector##TestName##Test::RunTest( \
        const FString& Parameters)

#define MB_INSPECTOR_FIXTURE(Unresolved, Unicode) \
    using namespace MachineDesignDocumentInspectorTests; \
    FFixture Fixture(Unresolved, Unicode); \
    if (!Fixture.bReady) \
    { \
        AddError(Fixture.Error); \
        return false; \
    }

#define MB_INSPECTOR_REQUIRE(Expression) \
    if (!TestTrue(TEXT(#Expression), (Expression))) \
    { \
        if (!Fixture.Error.IsEmpty()) \
        { \
            AddError(Fixture.Error); \
        } \
        return false; \
    }

// =========================================================
// 01 - VALID EMPTY DESIGN
// =========================================================

MB_INSPECTOR_TEST(AcceptValidEmptyDesign)
{
    MB_INSPECTOR_FIXTURE(false, false);

    const FInspection Inspection =
        Fixture.Inspect();

    CheckInspection(
        *this,
        Inspection,
        ECondition::Valid
    );

    TestEqual(
        TEXT("Empty design has zero nodes"),
        Inspection.Diagnostic.NodeCount,
        0
    );

    TestEqual(
        TEXT("Empty design has zero connections"),
        Inspection.Diagnostic.ConnectionCount,
        0
    );

    return true;
}

// =========================================================
// 02 - UNRESOLVED DESIGN
// =========================================================

MB_INSPECTOR_TEST(AcceptUnresolvedDesign)
{
    MB_INSPECTOR_FIXTURE(true, false);

    const FInspection Inspection =
        Fixture.Inspect();

    CheckInspection(
        *this,
        Inspection,
        ECondition::Valid
    );

    TestTrue(
        TEXT("Missing definitions produce warnings"),
        Inspection.Diagnostic.Status ==
            EStatus::SuccessWithWarnings
    );

    TestTrue(
        TEXT("Missing definition diagnostic is preserved"),
        Inspection.Diagnostic.ValidationReport.HasIssue(
            EMachineDesignValidationCode::MissingPartDefinition
        )
    );

    TestEqual(
        TEXT("Unresolved node is preserved"),
        Inspection.Diagnostic.NodeCount,
        1
    );

    return true;
}

// =========================================================
// 03 - UNICODE DOCUMENT
// =========================================================

MB_INSPECTOR_TEST(AcceptUnicodeDocument)
{
    MB_INSPECTOR_FIXTURE(false, true);

    const FInspection Inspection =
        Fixture.Inspect();

    CheckInspection(
        *this,
        Inspection,
        ECondition::Valid
    );

    TestEqual(
        TEXT("UTF-8 payload size is preserved"),
        Inspection.Diagnostic.JsonSizeBytes,
        static_cast<int64>(
            Fixture.Bytes.Num()
        )
    );

    return true;
}

// =========================================================
// 04 - OPTIONAL UTF-8 BOM
// =========================================================

MB_INSPECTOR_TEST(AcceptDocumentWithUtf8Bom)
{
    MB_INSPECTOR_FIXTURE(false, true);

    TArray<uint8> WithBom =
    {
        0xEF,
        0xBB,
        0xBF
    };

    WithBom.Append(Fixture.Bytes);

    const FInspection Inspection =
        FInspector::Inspect(WithBom);

    CheckInspection(
        *this,
        Inspection,
        ECondition::Valid
    );

    TestEqual(
        TEXT("Logical JSON byte count excludes BOM"),
        Inspection.Diagnostic.JsonSizeBytes,
        static_cast<int64>(
            Fixture.Bytes.Num()
        )
    );

    return true;
}

// =========================================================
// 05 - EMPTY DOCUMENT
// =========================================================

MB_INSPECTOR_TEST(RejectEmptyDocument)
{
    using namespace MachineDesignDocumentInspectorTests;

    const TArray<uint8> Empty;

    const FInspection Inspection =
        FInspector::Inspect(Empty);

    CheckInspection(
        *this,
        Inspection,
        ECondition::Corrupted
    );

    TestTrue(
        TEXT("Empty document reports InvalidJson"),
        Inspection.Diagnostic.Status ==
            EStatus::InvalidJson
    );

    return true;
}

// =========================================================
// 06 - INVALID UTF-8
// =========================================================

MB_INSPECTOR_TEST(RejectInvalidUtf8)
{
    using namespace MachineDesignDocumentInspectorTests;

    const TArray<TArray<uint8>> Cases =
    {
        {0xC0, 0xAF},
        {0xED, 0xA0, 0x80},
        {0xF0, 0x9F, 0x9A},
        {0xF4, 0x90, 0x80, 0x80},
        {0x7B, 0x7D, 0x00}
    };

    for (const TArray<uint8>& Bytes : Cases)
    {
        const FInspection Inspection =
            FInspector::Inspect(Bytes);

        CheckInspection(
            *this,
            Inspection,
            ECondition::Corrupted
        );

        TestTrue(
            TEXT("Invalid encoding is reported"),
            Inspection.Diagnostic.Status ==
                EStatus::InvalidEncoding
        );
    }

    return true;
}

// =========================================================
// 07 - MALFORMED JSON
// =========================================================

MB_INSPECTOR_TEST(RejectMalformedJson)
{
    MB_INSPECTOR_FIXTURE(false, false);

    Fixture.Json =
        TEXT("{\"design\":");

    MB_INSPECTOR_REQUIRE(
        Fixture.Encode()
    );

    const FInspection Inspection =
        Fixture.Inspect();

    CheckInspection(
        *this,
        Inspection,
        ECondition::Corrupted
    );

    TestTrue(
        TEXT("Malformed JSON reports InvalidJson"),
        Inspection.Diagnostic.Status ==
            EStatus::InvalidJson
    );

    return true;
}

// =========================================================
// 08 - DUPLICATE JSON FIELD
// =========================================================

MB_INSPECTOR_TEST(RejectDuplicateJsonField)
{
    MB_INSPECTOR_FIXTURE(false, false);

    Fixture.Json =
        TEXT("{")
        TEXT("\"schemaVersion\":1,")
        TEXT("\"schemaVersion\":1")
        TEXT("}");

    MB_INSPECTOR_REQUIRE(
        Fixture.Encode()
    );

    const FInspection Inspection =
        Fixture.Inspect();

    CheckInspection(
        *this,
        Inspection,
        ECondition::Corrupted
    );

    TestTrue(
        TEXT("Duplicate field is explicitly reported"),
        Inspection.Diagnostic.Status ==
            EStatus::DuplicateField
    );

    return true;
}

// =========================================================
// 09 - UNSUPPORTED FORMAT
// =========================================================

MB_INSPECTOR_TEST(ProtectUnsupportedFormat)
{
    MB_INSPECTOR_FIXTURE(false, false);

    const int32 Replacements =
        Fixture.Json.ReplaceInline(
            TEXT("MachineBuilder.MachineDesign"),
            TEXT("OtherApplication.MachineDesign"),
            ESearchCase::CaseSensitive
        );

    MB_INSPECTOR_REQUIRE(
        Replacements == 1
    );

    MB_INSPECTOR_REQUIRE(
        Fixture.Encode()
    );

    const FInspection Inspection =
        Fixture.Inspect();

    CheckInspection(
        *this,
        Inspection,
        ECondition::Unsupported
    );

    TestTrue(
        TEXT("Unknown format reports InvalidFormat"),
        Inspection.Diagnostic.Status ==
            EStatus::InvalidFormat
    );

    return true;
}

// =========================================================
// 10 - UNSUPPORTED SCHEMA
// =========================================================

MB_INSPECTOR_TEST(ProtectUnsupportedSchema)
{
    MB_INSPECTOR_FIXTURE(false, false);

    const int32 Replacements =
        Fixture.Json.ReplaceInline(
            TEXT("\"schemaVersion\": 1"),
            TEXT("\"schemaVersion\": 999"),
            ESearchCase::CaseSensitive
        );

    MB_INSPECTOR_REQUIRE(
        Replacements == 2
    );

    MB_INSPECTOR_REQUIRE(
        Fixture.Encode()
    );

    const FInspection Inspection =
        Fixture.Inspect();

    CheckInspection(
        *this,
        Inspection,
        ECondition::Unsupported
    );

    TestTrue(
        TEXT("Future schema version is protected"),
        Inspection.Diagnostic.Status ==
            EStatus::UnsupportedSchemaVersion
    );

    return true;
}

// =========================================================
// 11 - OVERSIZED DOCUMENT
// =========================================================

MB_INSPECTOR_TEST(ProtectOversizedDocument)
{
    using namespace MachineDesignDocumentInspectorTests;

    TArray<uint8> Oversized;

    Oversized.Init(
        0x20,
        static_cast<int32>(
            FSchema::MaxJsonSizeBytes + 1
        )
    );

    const FInspection Inspection =
        FInspector::Inspect(Oversized);

    CheckInspection(
        *this,
        Inspection,
        ECondition::Indeterminate
    );

    TestTrue(
        TEXT("Size limit is explicitly reported"),
        Inspection.Diagnostic.Status ==
            EStatus::LimitExceeded
    );

    return true;
}

// =========================================================
// 12 - INPUT BYTE PRESERVATION
// =========================================================

MB_INSPECTOR_TEST(PreserveInputBytes)
{
    MB_INSPECTOR_FIXTURE(true, true);

    const TArray<uint8> Original =
        Fixture.Bytes;

    const FInspection First =
        Fixture.Inspect();

    const FInspection Second =
        Fixture.Inspect();

    CheckInspection(
        *this,
        First,
        ECondition::Valid
    );

    CheckInspection(
        *this,
        Second,
        ECondition::Valid
    );

    TestTrue(
        TEXT("Input bytes are not modified"),
        Fixture.Bytes == Original
    );

    TestTrue(
        TEXT("Repeated inspection is consistent"),
        First.Condition == Second.Condition &&
        First.Diagnostic.Status ==
            Second.Diagnostic.Status &&
        First.Diagnostic.NodeCount ==
            Second.Diagnostic.NodeCount
    );

    const TArray<uint8> InvalidOriginal =
    {
        0xFF,
        0x00
    };

    TArray<uint8> InvalidBytes =
        InvalidOriginal;

    const FInspection Invalid =
        FInspector::Inspect(InvalidBytes);

    CheckInspection(
        *this,
        Invalid,
        ECondition::Corrupted
    );

    TestTrue(
        TEXT("Invalid input bytes are not modified"),
        InvalidBytes == InvalidOriginal
    );

    return true;
}

#undef MB_INSPECTOR_REQUIRE
#undef MB_INSPECTOR_FIXTURE
#undef MB_INSPECTOR_TEST

#endif
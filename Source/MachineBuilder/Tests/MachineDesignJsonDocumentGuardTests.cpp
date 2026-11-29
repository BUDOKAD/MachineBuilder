
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Persistence/MachineDesignJsonDocumentGuard.h"
#include "Persistence/MachineDesignJsonSchema.h"
#include "Persistence/MachineDesignSerializer.h"

#include "Design/MachineDesign.h"
#include "Design/MachineDesignOperations.h"

#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"

#include "Containers/StringConv.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/StrongObjectPtr.h"

namespace MachineDesignJsonDocumentGuardTests
{
    using FGuard = FMachineDesignJsonDocumentGuard;
    using FSchema = FMachineDesignJsonSchema;
    using FResult = FMachineDesignPersistenceResult;

    using EStatus = EMachineDesignPersistenceStatus;

    // =================================================
    // TEST HELPERS
    // =================================================

    static bool ExpectStatus(
        FAutomationTestBase& Test,
        const FString& Json,
        EStatus ExpectedStatus,
        const FString& Label
    )
    {
        const FResult Result =
            FGuard::Validate(Json);

        const bool bMatches =
            Test.TestTrue(
                Label,
                Result.Status == ExpectedStatus
            );

        if (!bMatches)
        {
            Test.AddError(
                FString::Printf(
                    TEXT("Expected status %d, received %d. %s"),
                    static_cast<int32>(ExpectedStatus),
                    static_cast<int32>(Result.Status),
                    *Result.Message.ToString()
                )
            );
        }

        const bool bExpectedSuccess =
            ExpectedStatus == EStatus::Success ||
            ExpectedStatus == EStatus::SuccessWithWarnings;

        Test.TestTrue(
            Label + TEXT(" - success classification"),
            Result.IsSuccess() == bExpectedSuccess
        );

        if (!bExpectedSuccess)
        {
            Test.TestFalse(
                Label + TEXT(" - diagnostic message"),
                Result.Message.IsEmpty()
            );
        }

        return bMatches;
    }

    static FString MakeNestedArrayDocument(
        int32 ContainerDepth
    )
    {
        // Root object counts as depth 1.
        FString Json = TEXT("{\"value\":");

        for (int32 Index = 1;
             Index < ContainerDepth;
             ++Index)
        {
            Json.AppendChar(TEXT('['));
        }

        Json += TEXT("0");

        for (int32 Index = 1;
             Index < ContainerDepth;
             ++Index)
        {
            Json.AppendChar(TEXT(']'));
        }

        Json.AppendChar(TEXT('}'));

        return Json;
    }

    static FString MakeNestedObjectDocument(
        int32 ContainerDepth
    )
    {
        FString Json;

        for (int32 Index = 0;
             Index < ContainerDepth;
             ++Index)
        {
            Json += TEXT("{\"value\":");
        }

        Json += TEXT("0");

        for (int32 Index = 0;
             Index < ContainerDepth;
             ++Index)
        {
            Json.AppendChar(TEXT('}'));
        }

        return Json;
    }
}

#define MB_JSON_GUARD_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineJsonGuard##TestName##Test, \
        "MachineBuilder.Persistence.DocumentGuard." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineJsonGuard##TestName##Test::RunTest( \
        const FString& Parameters \
    )

// =========================================================
// VALID DOCUMENTS
// =========================================================

MB_JSON_GUARD_TEST(ValidDocument)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    const FString Json =
        TEXT("{")
        TEXT("\"format\":\"MachineBuilder.MachineDesign\",")
        TEXT("\"schemaVersion\":1,")
        TEXT("\"design\":{")
        TEXT("\"nodes\":[],")
        TEXT("\"connections\":[],")
        TEXT("\"enabled\":true,")
        TEXT("\"disabled\":false,")
        TEXT("\"parentRevisionId\":null")
        TEXT("}")
        TEXT("}");

    const FResult Result =
        FGuard::Validate(Json);

    TestTrue(
        TEXT("Valid document passes guard"),
        Result.IsSuccess()
    );

    TestTrue(
        TEXT("Valid document produces Success status"),
        Result.Status == EStatus::Success
    );

    TestFalse(
        TEXT("Valid document produces no warnings"),
        Result.HasWarnings()
    );

    const FTCHARToUTF8 Utf8(
        *Json,
        Json.Len()
    );

    TestEqual(
        TEXT("Reported UTF-8 size is correct"),
        Result.JsonSizeBytes,
        static_cast<int64>(Utf8.Length())
    );

    ExpectStatus(
        *this,
        TEXT("{}"),
        EStatus::Success,
        TEXT("Empty object is structurally valid")
    );

    ExpectStatus(
        *this,
        TEXT(" \t\r\n { \"value\" : 1 } \r\n\t "),
        EStatus::Success,
        TEXT("Standard JSON whitespace is accepted")
    );

    return true;
}

// =========================================================
// EMPTY INPUT
// =========================================================

MB_JSON_GUARD_TEST(RejectEmptyDocument)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    ExpectStatus(
        *this,
        TEXT(""),
        EStatus::InvalidJson,
        TEXT("Empty string is rejected")
    );

    ExpectStatus(
        *this,
        TEXT(" \t\r\n "),
        EStatus::InvalidJson,
        TEXT("Whitespace-only document is rejected")
    );

    return true;
}

// =========================================================
// INVALID ROOT TYPES
// =========================================================

MB_JSON_GUARD_TEST(RejectInvalidRoot)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    const TCHAR* InvalidRoots[] =
    {
        TEXT("[]"),
        TEXT("[1,2,3]"),
        TEXT("\"text\""),
        TEXT("123"),
        TEXT("true"),
        TEXT("false"),
        TEXT("null")
    };

    for (const TCHAR* Json : InvalidRoots)
    {
        ExpectStatus(
            *this,
            Json,
            EStatus::InvalidFormat,
            FString::Printf(
                TEXT("Reject non-object root: %s"),
                Json
            )
        );
    }

    return true;
}

// =========================================================
// DUPLICATE OBJECT KEYS
// =========================================================

MB_JSON_GUARD_TEST(RejectDuplicateKeys)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    const TCHAR* Cases[] =
    {
        TEXT("{\"id\":1,\"id\":2}"),

        TEXT("{\"id\":1,\"id\":1}"),

        TEXT("{\"design\":{\"version\":1,\"version\":2}}"),

        TEXT("{\"nodes\":[{\"id\":1,\"id\":2}]}"),

        TEXT("{\"\":1,\"\":2}"),

        TEXT("{\"a\":{},\"a\":[]}")
    };

    for (const TCHAR* Json : Cases)
    {
        ExpectStatus(
            *this,
            Json,
            EStatus::DuplicateField,
            FString::Printf(
                TEXT("Reject duplicate keys: %s"),
                Json
            )
        );
    }

    return true;
}

// =========================================================
// CASE-CONFLICTING KEYS
// =========================================================

MB_JSON_GUARD_TEST(RejectCaseConflictingKeys)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    const TCHAR* Cases[] =
    {
        TEXT("{\"id\":1,\"ID\":2}"),

        TEXT("{\"version\":1,\"Version\":2}"),

        TEXT("{\"schemaVersion\":1,\"schemaversion\":2}"),

        TEXT("{\"design\":{\"name\":1,\"NAME\":2}}")
    };

    for (const TCHAR* Json : Cases)
    {
        ExpectStatus(
            *this,
            Json,
            EStatus::DuplicateField,
            FString::Printf(
                TEXT("Reject case-conflicting keys: %s"),
                Json
            )
        );
    }

    return true;
}

// =========================================================
// ESCAPED DUPLICATE KEYS
// =========================================================

MB_JSON_GUARD_TEST(RejectEscapedDuplicateKeys)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    const TCHAR* Cases[] =
    {
        TEXT("{\"id\":1,\"\\u0069d\":2}"),

        TEXT("{\"version\":1,\"\\u0076ersion\":2}"),

        TEXT("{\"id\":1,\"\\u0049D\":2}"),

        TEXT("{\"a\":1,\"\\u0061\":2}"),

        TEXT("{\"\\u0061\":1,\"\\u0061\":2}"),

        TEXT("{\"a/b\":1,\"a\\/b\":2}"),

        TEXT("{\"a\\n\":1,\"a\\u000A\":2}"),

        TEXT("{\"\U0001F680\":1,")
        TEXT("\"\\uD83D\\uDE80\":2}")
    };

    for (const TCHAR* Json : Cases)
    {
        ExpectStatus(
            *this,
            Json,
            EStatus::DuplicateField,
            FString::Printf(
                TEXT("Reject escaped duplicate keys: %s"),
                Json
            )
        );
    }

    return true;
}

// =========================================================
// INDEPENDENT OBJECT KEY SCOPES
// =========================================================

MB_JSON_GUARD_TEST(IndependentObjectKeys)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    const TCHAR* Cases[] =
    {
        TEXT("{\"a\":{\"id\":1},\"b\":{\"id\":2}}"),

        TEXT("{\"id\":1,\"nested\":{\"id\":2}}"),

        TEXT("{\"nodes\":[{\"id\":1},{\"id\":2}]}"),

        TEXT("{\"a\":{\"id\":1},\"b\":{\"ID\":2}}"),

        TEXT("{\"text\":\"id\",\"id\":\"id\"}")
    };

    for (const TCHAR* Json : Cases)
    {
        ExpectStatus(
            *this,
            Json,
            EStatus::Success,
            FString::Printf(
                TEXT("Independent key scopes are valid: %s"),
                Json
            )
        );
    }

    return true;
}

// =========================================================
// NESTING DEPTH LIMIT
// =========================================================

MB_JSON_GUARD_TEST(NestingDepthBoundary)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    const int32 Limit =
        FSchema::MaxJsonNestingDepth;

    ExpectStatus(
        *this,
        MakeNestedArrayDocument(Limit - 1),
        EStatus::Success,
        TEXT("Array depth below limit is accepted")
    );

    ExpectStatus(
        *this,
        MakeNestedArrayDocument(Limit),
        EStatus::Success,
        TEXT("Maximum array depth is accepted")
    );

    ExpectStatus(
        *this,
        MakeNestedArrayDocument(Limit + 1),
        EStatus::LimitExceeded,
        TEXT("Array depth above limit is rejected")
    );

    ExpectStatus(
        *this,
        MakeNestedObjectDocument(Limit),
        EStatus::Success,
        TEXT("Maximum object depth is accepted")
    );

    ExpectStatus(
        *this,
        MakeNestedObjectDocument(Limit + 1),
        EStatus::LimitExceeded,
        TEXT("Object depth above limit is rejected")
    );

    return true;
}

// =========================================================
// DOCUMENT SIZE LIMIT
// =========================================================

MB_JSON_GUARD_TEST(RejectOversizedDocument)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    const int32 Limit =
        static_cast<int32>(
            FSchema::MaxJsonSizeBytes
        );

    // ASCII document exceeding the initial
    // TCHAR length limit.
    {
        const FString Oversized =
            FString::ChrN(
                Limit + 1,
                TEXT(' ')
            );

        ExpectStatus(
            *this,
            Oversized,
            EStatus::LimitExceeded,
            TEXT("Oversized input is rejected immediately")
        );
    }

    // Exact UTF-8 byte limit.
    {
        const FString Prefix =
            TEXT("{\"value\":\"");

        const FString Suffix =
            TEXT("\"}");

        const int32 PayloadLength =
            Limit - Prefix.Len() - Suffix.Len();

        FString Boundary;

        Boundary.Reserve(Limit);

        Boundary += Prefix;

        Boundary += FString::ChrN(
            PayloadLength,
            TEXT('A')
        );

        Boundary += Suffix;

        const FResult Result =
            FGuard::Validate(Boundary);

        TestTrue(
            TEXT("Exact UTF-8 byte limit is accepted"),
            Result.IsSuccess()
        );

        TestEqual(
            TEXT("Boundary document contains exactly 32 MiB"),
            Result.JsonSizeBytes,
            FSchema::MaxJsonSizeBytes
        );
    }

    // U+00E9 occupies one UTF-16 code unit
    // but two UTF-8 bytes.
    {
        FString Multibyte =
            TEXT("{\"value\":\"");

        Multibyte += FString::ChrN(
            Limit / 2,
            TEXT('\u00E9')
        );

        Multibyte += TEXT("\"}");

        TestTrue(
            TEXT("TCHAR length remains below byte limit"),
            static_cast<int64>(Multibyte.Len()) <
                FSchema::MaxJsonSizeBytes
        );

        ExpectStatus(
            *this,
            Multibyte,
            EStatus::LimitExceeded,
            TEXT("Multibyte UTF-8 size above limit is rejected")
        );
    }

    return true;
}

// =========================================================
// INVALID NUMBER SYNTAX
// =========================================================

MB_JSON_GUARD_TEST(RejectInvalidNumbers)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    const TCHAR* InvalidNumbers[] =
    {
        TEXT("01"),
        TEXT("-01"),
        TEXT("+1"),
        TEXT("-"),
        TEXT(".5"),
        TEXT("-.5"),
        TEXT("1."),
        TEXT("1e"),
        TEXT("1e+"),
        TEXT("1e-"),
        TEXT("1e.2"),
        TEXT("1.2.3"),
        TEXT("1_000"),
        TEXT("0xFF"),
        TEXT("NaN"),
        TEXT("Infinity"),
        TEXT("-Infinity")
    };

    for (const TCHAR* Number : InvalidNumbers)
    {
        const FString Json =
            FString::Printf(
                TEXT("{\"value\":%s}"),
                Number
            );

        ExpectStatus(
            *this,
            Json,
            EStatus::InvalidJson,
            FString::Printf(
                TEXT("Reject invalid number: %s"),
                Number
            )
        );
    }

    return true;
}

// =========================================================
// VALID NUMBER SYNTAX
// =========================================================

MB_JSON_GUARD_TEST(AcceptValidNumbers)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    const TCHAR* ValidNumbers[] =
    {
        TEXT("0"),
        TEXT("-0"),
        TEXT("1"),
        TEXT("-1"),
        TEXT("123456789"),
        TEXT("0.0"),
        TEXT("-0.5"),
        TEXT("123.456789"),
        TEXT("1e3"),
        TEXT("1E3"),
        TEXT("1e+3"),
        TEXT("1e-3"),
        TEXT("-1.25E-10"),
        TEXT("1e999")
    };

    for (const TCHAR* Number : ValidNumbers)
    {
        const FString Json =
            FString::Printf(
                TEXT("{\"value\":%s}"),
                Number
            );

        ExpectStatus(
            *this,
            Json,
            EStatus::Success,
            FString::Printf(
                TEXT("Accept valid number syntax: %s"),
                Number
            )
        );
    }

    // Number range validation belongs to the
    // strict field reader, not the lexical guard.

    return true;
}

// =========================================================
// INVALID STRING ESCAPES
// =========================================================

MB_JSON_GUARD_TEST(RejectInvalidEscapes)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    const TCHAR* Cases[] =
    {
        TEXT("{\"value\":\"\\x41\"}"),

        TEXT("{\"value\":\"\\q\"}"),

        TEXT("{\"value\":\"\\v\"}"),

        TEXT("{\"value\":\"\\a\"}"),

        TEXT("{\"value\":\"\\0\"}"),

        TEXT("{\"value\":\"\\u123\"}"),

        TEXT("{\"value\":\"\\uZZZZ\"}"),

        TEXT("{\"value\":\"\\U0001F680\"}"),

        TEXT("{\"value\":\"unfinished\\")
    };

    for (const TCHAR* Json : Cases)
    {
        ExpectStatus(
            *this,
            Json,
            EStatus::InvalidJson,
            FString::Printf(
                TEXT("Reject invalid escape: %s"),
                Json
            )
        );
    }

    return true;
}

// =========================================================
// INVALID UNICODE
// =========================================================

MB_JSON_GUARD_TEST(RejectInvalidUnicode)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    const TCHAR* Cases[] =
    {
        TEXT("{\"value\":\"\\uD800\"}"),

        TEXT("{\"value\":\"\\uDBFF\"}"),

        TEXT("{\"value\":\"\\uDC00\"}"),

        TEXT("{\"value\":\"\\uDFFF\"}"),

        TEXT("{\"value\":\"\\uD800\\u0041\"}"),

        TEXT("{\"value\":\"\\uD800\\uD800\"}"),

        TEXT("{\"value\":\"\\uDC00\\uD800\"}"),

        TEXT("{\"\\uD800\":1}")
    };

    for (const TCHAR* Json : Cases)
    {
        ExpectStatus(
            *this,
            Json,
            EStatus::InvalidJson,
            FString::Printf(
                TEXT("Reject invalid Unicode escape: %s"),
                Json
            )
        );
    }

    // Invalid raw surrogate values inside FString.

    {
        FString InvalidHigh =
            TEXT("{\"value\":\"");

        InvalidHigh.AppendChar(
            static_cast<TCHAR>(0xD800)
        );

        InvalidHigh += TEXT("\"}");

        ExpectStatus(
            *this,
            InvalidHigh,
            EStatus::InvalidJson,
            TEXT("Reject raw unpaired high surrogate")
        );
    }

    {
        FString InvalidLow =
            TEXT("{\"value\":\"");

        InvalidLow.AppendChar(
            static_cast<TCHAR>(0xDC00)
        );

        InvalidLow += TEXT("\"}");

        ExpectStatus(
            *this,
            InvalidLow,
            EStatus::InvalidJson,
            TEXT("Reject raw unpaired low surrogate")
        );
    }

    return true;
}

// =========================================================
// VALID UNICODE
// =========================================================

MB_JSON_GUARD_TEST(AcceptUnicode)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    const TCHAR* Cases[] =
    {
        TEXT("{\"value\":\"")
        TEXT("Za\u017C\u00F3\u0142\u0107")
        TEXT("\"}"),

        TEXT("{\"value\":\"\u65E5\u672C\u8A9E\"}"),

        TEXT("{\"value\":\"\U0001F680\"}"),

        TEXT("{\"value\":\"\\u0141\\u00F3d\\u017A\"}"),

        TEXT("{\"value\":\"\\uD83D\\uDE80\"}"),

        TEXT("{\"\\uD83D\\uDE80\":1}"),

        TEXT("{\"value\":\"")
        TEXT("\\\"\\\\\\/\\b\\f\\n\\r\\t")
        TEXT("\"}")
    };

    for (const TCHAR* Json : Cases)
    {
        const FResult Result =
            FGuard::Validate(Json);

        TestTrue(
            FString::Printf(
                TEXT("Valid Unicode is accepted: %s"),
                Json
            ),
            Result.IsSuccess()
        );

        const FTCHARToUTF8 Utf8(Json);

        TestEqual(
            TEXT("Unicode document byte count is correct"),
            Result.JsonSizeBytes,
            static_cast<int64>(Utf8.Length())
        );
    }

    return true;
}

// =========================================================
// EMBEDDED NULL CHARACTERS
// =========================================================

MB_JSON_GUARD_TEST(RejectEmbeddedNull)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    ExpectStatus(
        *this,
        TEXT("{\"value\":\"\\u0000\"}"),
        EStatus::InvalidJson,
        TEXT("Escaped null value is rejected")
    );

    ExpectStatus(
        *this,
        TEXT("{\"a\\u0000b\":1}"),
        EStatus::InvalidJson,
        TEXT("Escaped null in object key is rejected")
    );

    // Insert a raw NUL before the FString terminator.
    {
        FString Json =
            TEXT("{\"value\":\"AB\"}");

        const int32 OriginalLength =
            Json.Len();

        Json.GetCharArray().Insert(
            TCHAR(0),
            11
        );

        TestEqual(
            TEXT("Embedded NUL is part of input length"),
            Json.Len(),
            OriginalLength + 1
        );

        ExpectStatus(
            *this,
            Json,
            EStatus::InvalidJson,
            TEXT("Raw embedded null is rejected")
        );
    }

    // A NUL after a complete root object must not
    // be interpreted as the end of the document.
    {
        FString Json = TEXT("{}");

        Json.GetCharArray().Insert(
            TCHAR(0),
            Json.Len()
        );

        ExpectStatus(
            *this,
            Json,
            EStatus::InvalidJson,
            TEXT("Trailing embedded null is rejected")
        );
    }

    return true;
}

// =========================================================
// TRAILING DATA
// =========================================================

MB_JSON_GUARD_TEST(RejectTrailingData)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    const TCHAR* Cases[] =
    {
        TEXT("{}{}"),

        TEXT("{} []"),

        TEXT("{} true"),

        TEXT("{} null"),

        TEXT("{} 123"),

        TEXT("{} garbage"),

        TEXT("{} // comment"),

        TEXT("{} /* comment */"),

        TEXT("{};")
    };

    for (const TCHAR* Json : Cases)
    {
        ExpectStatus(
            *this,
            Json,
            EStatus::InvalidJson,
            FString::Printf(
                TEXT("Reject trailing data: %s"),
                Json
            )
        );
    }

    ExpectStatus(
        *this,
        TEXT("{} \t\r\n"),
        EStatus::Success,
        TEXT("Trailing JSON whitespace is accepted")
    );

    return true;
}

// =========================================================
// MALFORMED CONTAINERS
// =========================================================

MB_JSON_GUARD_TEST(RejectMalformedContainers)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    const TCHAR* Cases[] =
    {
        TEXT("{"),

        TEXT("{\"a\"}"),

        TEXT("{\"a\":}"),

        TEXT("{\"a\":1"),

        TEXT("{\"a\":1,}"),

        TEXT("{,\"a\":1}"),

        TEXT("{\"a\":1 \"b\":2}"),

        TEXT("{\"a\" 1}"),

        TEXT("{a:1}"),

        TEXT("{'a':1}"),

        TEXT("{\"a\":[1,2,]}"),

        TEXT("{\"a\":[,1]}"),

        TEXT("{\"a\":[1,,2]}"),

        TEXT("{\"a\":[1 2]}"),

        TEXT("{\"a\":[1,2}"),

        TEXT("{\"a\":{\"b\":1]}}"),

        TEXT("{\"a\":\"unterminated}"),

        TEXT("{\"a\":tru}"),

        TEXT("{\"a\":TRUE}"),

        TEXT("{\"a\":undefined}"),

        TEXT("{/* comment */\"a\":1}"),

        TEXT("{\"a\":// comment\n1}"),

        TEXT("{\"a\":\"raw\nnewline\"}"),

        TEXT("{\"a\":\"raw\ttab\"}"),

        TEXT("{\"a\":\"raw\rreturn\"}")
    };

    for (const TCHAR* Json : Cases)
    {
        ExpectStatus(
            *this,
            Json,
            EStatus::InvalidJson,
            FString::Printf(
                TEXT("Reject malformed container: %s"),
                Json
            )
        );
    }

    return true;
}

// =========================================================
// SERIALIZER INTEGRATION
// =========================================================

MB_JSON_GUARD_TEST(AcceptSerializerOutput)
{
    using namespace MachineDesignJsonDocumentGuardTests;

    FMachinePartRegistry Registry;

    FMachineDesign Design =
        FMachineDesign::CreateNew(
            TEXT("Document Guard Integration")
        );

    FString Json;

    // Verify an empty serialized design.

    const FResult EmptyResult =
        FMachineDesignSerializer::Serialize(
            Design,
            Registry,
            Json
        );

    if (!TestTrue(
        TEXT("Empty design serialization succeeds"),
        EmptyResult.IsSuccess()))
    {
        AddError(EmptyResult.Message.ToString());

        return false;
    }

    ExpectStatus(
        *this,
        Json,
        EStatus::Success,
        TEXT("Guard accepts serialized empty design")
    );

    // Create a real catalogue definition.

    TStrongObjectPtr<UMachinePartDefinition> Definition(
        NewObject<UMachinePartDefinition>(
            GetTransientPackage(),
            NAME_None,
            RF_Transient
        )
    );

    Definition->PartID =
        FName(TEXT("DocumentGuardTestPart"));

    Definition->MassKg = 10.0f;

    FMachineAttachmentPoint SocketA;

    SocketA.SocketName =
        FName(TEXT("MountA"));

    SocketA.ConnectionType =
        EConnectionType::Structural;

    FMachineAttachmentPoint SocketB =
        SocketA;

    SocketB.SocketName =
        FName(TEXT("MountB"));

    Definition->AttachmentPoints.Add(SocketA);
    Definition->AttachmentPoints.Add(SocketB);

    Definition->InitializeDefinitionIdentity();

    FString Error;

    if (!Registry.RegisterDefinition(
        Definition.Get(),
        Error))
    {
        AddError(Error);

        return false;
    }

    using FCommand = FMachineDesignCommand;

    const FCommand AddA =
        FCommand::MakeAddNode(
            Definition->GetDefinitionIdentity(),
            FTransform::Identity
        );

    const FCommand AddB =
        FCommand::MakeAddNode(
            Definition->GetDefinitionIdentity(),
            FTransform(
                FRotator(15.0, 30.0, 45.0),
                FVector(100.5, -20.25, 0.125),
                FVector(1.0, 1.5, 2.0)
            )
        );

    const FCommand Connect =
        FCommand::MakeAddConnection(
            AddA.Node.DesignNodeID,
            FName(TEXT("MountA")),
            AddB.Node.DesignNodeID,
            FName(TEXT("MountB")),
            EConnectionType::Structural
        );

    const TArray<FCommand> Commands =
    {
        AddA,
        AddB,
        Connect,

        FCommand::MakeSetDescription(
            TEXT("Unicode: \u0141\u00F3d\u017A ")
            TEXT("\U0001F680\n")
            TEXT("Quotes: \"Test\"\t")
            TEXT("Path: C:\\Machines")
        )
    };

    const FMachineDesignOperationResult SetupResult =
        FMachineDesignOperations::ExecuteTransaction(
            Design,
            Commands,
            Registry
        );

    if (!TestTrue(
        TEXT("Populated design setup succeeds"),
        SetupResult.IsSuccess()))
    {
        AddError(SetupResult.Message.ToString());

        return false;
    }

    const FResult SerializationResult =
        FMachineDesignSerializer::Serialize(
            Design,
            Registry,
            Json
        );

    if (!TestTrue(
        TEXT("Populated design serialization succeeds"),
        SerializationResult.IsSuccess()))
    {
        AddError(
            SerializationResult.Message.ToString()
        );

        return false;
    }

    const FResult GuardResult =
        FGuard::Validate(Json);

    TestTrue(
        TEXT("Guard accepts populated serializer output"),
        GuardResult.IsSuccess()
    );

    TestEqual(
        TEXT("Guard and serializer agree on UTF-8 size"),
        GuardResult.JsonSizeBytes,
        SerializationResult.JsonSizeBytes
    );

    TestEqual(
        TEXT("Source design retains both nodes"),
        Design.GetNodeCount(),
        2
    );

    TestEqual(
        TEXT("Source design retains its connection"),
        Design.GetConnectionCount(),
        1
    );

    // The guard validates structure, not catalogue
    // availability. Unresolved designs remain valid.

    if (!TestTrue(
        TEXT("Definition can be unregistered"),
        Registry.UnregisterDefinition(
            Definition->GetDefinitionIdentity()
        )))
    {
        return false;
    }

    const FResult UnresolvedResult =
        FMachineDesignSerializer::Serialize(
            Design,
            Registry,
            Json
        );

    TestTrue(
        TEXT("Unresolved design serializes with warnings"),
        UnresolvedResult.Status ==
            EStatus::SuccessWithWarnings
    );

    if (!UnresolvedResult.IsSuccess())
    {
        AddError(
            UnresolvedResult.Message.ToString()
        );

        return false;
    }

    ExpectStatus(
        *this,
        Json,
        EStatus::Success,
        TEXT("Guard accepts unresolved design document")
    );

    return true;
}

#undef MB_JSON_GUARD_TEST

#endif

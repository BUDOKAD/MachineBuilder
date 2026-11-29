
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Persistence/MachineDesignJsonFieldReader.h"
#include "Persistence/MachineDesignJsonSchema.h"
#include "Persistence/MachineDesignPersistenceTypes.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#include <limits>

namespace MachineDesignJsonFieldReaderTests
{
    using FReader = FMachineDesignJsonFieldReader;
    using FSchema = FMachineDesignJsonSchema;
    using FResult = FMachineDesignPersistenceResult;
    using EStatus = EMachineDesignPersistenceStatus;

    // =================================================
    // TEST HELPERS
    // =================================================

    static TSharedPtr<FJsonObject> ParseObject(
        const FString& Json
    )
    {
        TSharedPtr<FJsonObject> Object;

        const TSharedRef<TJsonReader<>> Reader =
            TJsonReaderFactory<>::Create(Json);

        if (!FJsonSerializer::Deserialize(
            Reader,
            Object))
        {
            return nullptr;
        }

        return Object;
    }

    static void ExpectFailure(
        FAutomationTestBase& Test,
        const FReader& Reader,
        EStatus ExpectedStatus,
        const FString& ExpectedPath
    )
    {
        const FResult& Result = Reader.GetResult();

        Test.TestTrue(
            TEXT("Reader reports failure"),
            Reader.HasFailed()
        );

        Test.TestFalse(
            TEXT("Failure is not successful"),
            Result.IsSuccess()
        );

        Test.TestTrue(
            TEXT("Expected failure status"),
            Result.Status == ExpectedStatus
        );

        Test.TestEqual(
            TEXT("Expected field path"),
            Result.FieldPath,
            ExpectedPath
        );

        Test.TestFalse(
            TEXT("Failure contains diagnostic message"),
            Result.Message.IsEmpty()
        );
    }

    static TSharedRef<FJsonObject> MakeStringObject(
        const TCHAR* Field,
        const FString& Value
    )
    {
        TSharedRef<FJsonObject> Object =
            MakeShared<FJsonObject>();

        Object->SetStringField(Field, Value);

        return Object;
    }

    static TSharedRef<FJsonObject> MakeNumberObject(
        const TCHAR* Field,
        double Value
    )
    {
        TSharedRef<FJsonObject> Object =
            MakeShared<FJsonObject>();

        Object->SetNumberField(Field, Value);

        return Object;
    }

    static TSharedRef<FJsonObject> MakeNumberArrayObject(
        const TCHAR* Field,
        const TArray<double>& Numbers
    )
    {
        TSharedRef<FJsonObject> Object =
            MakeShared<FJsonObject>();

        TArray<TSharedPtr<FJsonValue>> Values;

        for (double Number : Numbers)
        {
            Values.Add(
                MakeShared<FJsonValueNumber>(Number)
            );
        }

        Object->SetArrayField(Field, Values);

        return Object;
    }

    static TSharedRef<FJsonObject> MakeTransformObject(
        const TArray<double>& Translation,
        const TArray<double>& Rotation,
        const TArray<double>& Scale
    )
    {
        TSharedRef<FJsonObject> Transform =
            MakeShared<FJsonObject>();

        const auto TranslationObject =
            MakeNumberArrayObject(
                TEXT("translation"),
                Translation
            );

        const auto RotationObject =
            MakeNumberArrayObject(
                TEXT("rotation"),
                Rotation
            );

        const auto ScaleObject =
            MakeNumberArrayObject(
                TEXT("scale"),
                Scale
            );

        Transform->SetArrayField(
            TEXT("translation"),
            TranslationObject->GetArrayField(
                TEXT("translation")
            )
        );

        Transform->SetArrayField(
            TEXT("rotation"),
            RotationObject->GetArrayField(
                TEXT("rotation")
            )
        );

        Transform->SetArrayField(
            TEXT("scale"),
            ScaleObject->GetArrayField(
                TEXT("scale")
            )
        );

        TSharedRef<FJsonObject> Root =
            MakeShared<FJsonObject>();

        Root->SetObjectField(
            TEXT("transform"),
            Transform
        );

        return Root;
    }
}

#define MB_FIELD_READER_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineJsonFieldReader##TestName##Test, \
        "MachineBuilder.Persistence.FieldReader." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineJsonFieldReader##TestName##Test::RunTest( \
        const FString& Parameters \
    )

// =========================================================
// 01 - VALID OBJECT
// =========================================================

MB_FIELD_READER_TEST(ReadValidObject)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const auto Root = ParseObject(
        TEXT("{\"design\":{\"version\":1}}")
    );

    if (!TestTrue(
        TEXT("Test JSON parsed"),
        Root.IsValid()))
    {
        return false;
    }

    FReader Reader;

    TSharedPtr<FJsonObject> Value;

    if (!TestTrue(
        TEXT("Required object is read"),
        Reader.ReadObject(
            *Root,
            TEXT("design"),
            TEXT("$"),
            Value
        )))
    {
        return false;
    }

    TestTrue(
        TEXT("Returned object is valid"),
        Value.IsValid()
    );

    int32 Version = 0;

    if (Value.IsValid())
    {
        TestTrue(
            TEXT("Nested integer can be read"),
            Reader.ReadInt32(
                *Value,
                TEXT("version"),
                TEXT("$.design"),
                1,
                MAX_int32,
                Version
            )
        );
    }

    TestEqual(TEXT("Version is preserved"), Version, 1);

    TestFalse(
        TEXT("Reader has no failure"),
        Reader.HasFailed()
    );

    return true;
}

// =========================================================
// 02 - VALID ARRAY
// =========================================================

MB_FIELD_READER_TEST(ReadValidArray)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const auto Root = ParseObject(
        TEXT("{\"nodes\":[1,2,3],\"empty\":[]}")
    );

    if (!Root.IsValid())
    {
        AddError(TEXT("Test JSON parsing failed."));
        return false;
    }

    FReader Reader;

    TArray<TSharedPtr<FJsonValue>> Values;

    TestTrue(
        TEXT("Array at exact limit is accepted"),
        Reader.ReadArray(
            *Root,
            TEXT("nodes"),
            TEXT("$.design"),
            3,
            Values
        )
    );

    TestEqual(
        TEXT("Array contains three elements"),
        Values.Num(),
        3
    );

    TestTrue(
        TEXT("Empty array is accepted"),
        Reader.ReadArray(
            *Root,
            TEXT("empty"),
            TEXT("$.design"),
            0,
            Values
        )
    );

    TestEqual(
        TEXT("Output is replaced with empty array"),
        Values.Num(),
        0
    );

    return true;
}

// =========================================================
// 03 - MISSING REQUIRED FIELD
// =========================================================

MB_FIELD_READER_TEST(RejectMissingField)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const auto Root = MakeShared<FJsonObject>();

    FReader Reader;

    FString Output = TEXT("Original");

    TestFalse(
        TEXT("Missing field is rejected"),
        Reader.ReadString(
            *Root,
            TEXT("displayName"),
            TEXT("$.design"),
            128,
            Output
        )
    );

    ExpectFailure(
        *this,
        Reader,
        EStatus::MissingRequiredField,
        TEXT("$.design.displayName")
    );

    TestEqual(
        TEXT("Output remains unchanged"),
        Output,
        FString(TEXT("Original"))
    );

    return true;
}

// =========================================================
// 04 - INCORRECT FIELD CASE
// =========================================================

MB_FIELD_READER_TEST(RejectIncorrectFieldCase)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const auto Root = MakeStringObject(
        TEXT("DisplayName"),
        TEXT("Test")
    );

    FReader Reader;

    FString Output;

    TestFalse(
        TEXT("Incorrect field case is rejected"),
        Reader.ReadString(
            *Root,
            TEXT("displayName"),
            TEXT("$.design"),
            128,
            Output
        )
    );

    ExpectFailure(
        *this,
        Reader,
        EStatus::MissingRequiredField,
        TEXT("$.design.displayName")
    );

    return true;
}

// =========================================================
// 05 - STRICT FIELD TYPES
// =========================================================

MB_FIELD_READER_TEST(RejectIncorrectFieldType)
{
    using namespace MachineDesignJsonFieldReaderTests;

    {
        const auto Root = MakeStringObject(
            TEXT("version"),
            TEXT("1")
        );

        FReader Reader;
        int32 Output = 42;

        TestFalse(
            TEXT("String is not converted into integer"),
            Reader.ReadInt32(
                *Root,
                TEXT("version"),
                TEXT("$.definition"),
                1,
                MAX_int32,
                Output
            )
        );

        ExpectFailure(
            *this,
            Reader,
            EStatus::InvalidFieldType,
            TEXT("$.definition.version")
        );

        TestEqual(TEXT("Integer unchanged"), Output, 42);
    }

    {
        const auto Root = MakeNumberObject(
            TEXT("name"),
            123.0
        );

        FReader Reader;
        FString Output;

        TestFalse(
            TEXT("Number is not converted into string"),
            Reader.ReadString(
                *Root,
                TEXT("name"),
                TEXT("$"),
                128,
                Output
            )
        );

        ExpectFailure(
            *this,
            Reader,
            EStatus::InvalidFieldType,
            TEXT("$.name")
        );
    }

    {
        const auto Root = ParseObject(
            TEXT("{\"value\":true}")
        );

        if (!Root.IsValid())
        {
            AddError(TEXT("Test JSON parsing failed."));
            return false;
        }

        FReader Reader;
        int32 Output = 0;

        TestFalse(
            TEXT("Boolean is not converted into integer"),
            Reader.ReadInt32(
                *Root,
                TEXT("value"),
                TEXT("$"),
                0,
                10,
                Output
            )
        );

        ExpectFailure(
            *this,
            Reader,
            EStatus::InvalidFieldType,
            TEXT("$.value")
        );
    }

    {
        const auto Root = ParseObject(
            TEXT("{\"value\":[]}")
        );

        if (!Root.IsValid())
        {
            AddError(TEXT("Test JSON parsing failed."));
            return false;
        }

        FReader Reader;
        TSharedPtr<FJsonObject> Output;

        TestFalse(
            TEXT("Array is not accepted as object"),
            Reader.ReadObject(
                *Root,
                TEXT("value"),
                TEXT("$"),
                Output
            )
        );

        ExpectFailure(
            *this,
            Reader,
            EStatus::InvalidFieldType,
            TEXT("$.value")
        );
    }

    {
        const auto Root = ParseObject(
            TEXT("{\"value\":{}}")
        );

        if (!Root.IsValid())
        {
            AddError(TEXT("Test JSON parsing failed."));
            return false;
        }

        FReader Reader;
        TArray<TSharedPtr<FJsonValue>> Output;

        TestFalse(
            TEXT("Object is not accepted as array"),
            Reader.ReadArray(
                *Root,
                TEXT("value"),
                TEXT("$"),
                10,
                Output
            )
        );

        ExpectFailure(
            *this,
            Reader,
            EStatus::InvalidFieldType,
            TEXT("$.value")
        );
    }

    return true;
}

// =========================================================
// 06 - ARRAY SIZE LIMIT
// =========================================================

MB_FIELD_READER_TEST(RejectArrayLimit)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const auto Root = MakeNumberArrayObject(
        TEXT("nodes"),
        {1.0, 2.0, 3.0}
    );

    FReader Reader;

    TArray<TSharedPtr<FJsonValue>> Output;

    Output.Add(
        MakeShared<FJsonValueNumber>(99.0)
    );

    TestFalse(
        TEXT("Array exceeding limit is rejected"),
        Reader.ReadArray(
            *Root,
            TEXT("nodes"),
            TEXT("$.design"),
            2,
            Output
        )
    );

    ExpectFailure(
        *this,
        Reader,
        EStatus::LimitExceeded,
        TEXT("$.design.nodes")
    );

    TestEqual(
        TEXT("Previous array remains unchanged"),
        Output.Num(),
        1
    );

    if (Output.Num() == 1)
    {
        TestTrue(
            TEXT("Previous array value is preserved"),
            Output[0]->AsNumber() == 99.0
        );
    }

    return true;
}

// =========================================================
// 07 - VALID STRING AND UNICODE
// =========================================================

MB_FIELD_READER_TEST(ReadValidString)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const FString Expected =
        TEXT("Za\u017C\u00F3\u0142\u0107 ")
        TEXT("\u65E5\u672C\u8A9E ")
        TEXT("\U0001F680\n")
        TEXT("\"Test\"\tC:\\Machines");

    const auto Root = MakeStringObject(
        TEXT("description"),
        Expected
    );

    FReader Reader;

    FString Output;

    TestTrue(
        TEXT("Unicode string is accepted"),
        Reader.ReadString(
            *Root,
            TEXT("description"),
            TEXT("$.design"),
            Expected.Len(),
            Output
        )
    );

    TestTrue(
        TEXT("Exact Unicode content is preserved"),
        Output.Equals(
            Expected,
            ESearchCase::CaseSensitive
        )
    );

    Root->SetStringField(
        TEXT("description"),
        TEXT("")
    );

    TestTrue(
        TEXT("Empty description is accepted"),
        Reader.ReadString(
            *Root,
            TEXT("description"),
            TEXT("$.design"),
            0,
            Output
        )
    );

    TestTrue(
        TEXT("Output is empty"),
        Output.IsEmpty()
    );

    return true;
}

// =========================================================
// 08 - STRING LENGTH LIMIT
// =========================================================

MB_FIELD_READER_TEST(RejectStringLimit)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const FString Boundary = FString::ChrN(
        FSchema::MaxDisplayNameLength,
        TEXT('A')
    );

    const auto Root = MakeStringObject(
        TEXT("displayName"),
        Boundary
    );

    FString Output;

    FReader ValidReader;

    TestTrue(
        TEXT("Exact string limit is accepted"),
        ValidReader.ReadString(
            *Root,
            TEXT("displayName"),
            TEXT("$.design"),
            FSchema::MaxDisplayNameLength,
            Output
        )
    );

    Root->SetStringField(
        TEXT("displayName"),
        Boundary + TEXT("A")
    );

    FReader InvalidReader;

    TestFalse(
        TEXT("Oversized string is rejected"),
        InvalidReader.ReadString(
            *Root,
            TEXT("displayName"),
            TEXT("$.design"),
            FSchema::MaxDisplayNameLength,
            Output
        )
    );

    ExpectFailure(
        *this,
        InvalidReader,
        EStatus::LimitExceeded,
        TEXT("$.design.displayName")
    );

    TestEqual(
        TEXT("Previous string is preserved"),
        Output,
        Boundary
    );

    return true;
}

// =========================================================
// 09 - INVALID TEXT
// =========================================================

MB_FIELD_READER_TEST(RejectInvalidText)
{
    using namespace MachineDesignJsonFieldReaderTests;

    TArray<FString> InvalidValues;

    FString EmbeddedNull = TEXT("AB");

    EmbeddedNull.GetCharArray().Insert(
        TCHAR(0),
        1
    );

    InvalidValues.Add(EmbeddedNull);

    FString HighSurrogate;

    HighSurrogate.AppendChar(
        static_cast<TCHAR>(0xD800)
    );

    InvalidValues.Add(HighSurrogate);

    FString LowSurrogate;

    LowSurrogate.AppendChar(
        static_cast<TCHAR>(0xDC00)
    );

    InvalidValues.Add(LowSurrogate);

    for (const FString& Invalid : InvalidValues)
    {
        const auto Root = MakeStringObject(
            TEXT("description"),
            Invalid
        );

        FReader Reader;

        FString Output = TEXT("Original");

        TestFalse(
            TEXT("Invalid Unicode or NUL is rejected"),
            Reader.ReadString(
                *Root,
                TEXT("description"),
                TEXT("$.design"),
                8192,
                Output
            )
        );

        ExpectFailure(
            *this,
            Reader,
            EStatus::InvalidFieldValue,
            TEXT("$.design.description")
        );

        TestEqual(
            TEXT("Previous text is preserved"),
            Output,
            FString(TEXT("Original"))
        );
    }

    return true;
}

// =========================================================
// 10 - VALID INTEGERS
// =========================================================

MB_FIELD_READER_TEST(ReadValidInteger)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const int32 Cases[] =
    {
        MIN_int32,
        -100,
        -1,
        0,
        1,
        100,
        MAX_int32
    };

    for (int32 Expected : Cases)
    {
        const auto Root = MakeNumberObject(
            TEXT("value"),
            static_cast<double>(Expected)
        );

        FReader Reader;

        int32 Output = 123;

        TestTrue(
            TEXT("Valid int32 is accepted"),
            Reader.ReadInt32(
                *Root,
                TEXT("value"),
                TEXT("$"),
                MIN_int32,
                MAX_int32,
                Output
            )
        );

        TestEqual(
            TEXT("Integer value is preserved"),
            Output,
            Expected
        );
    }

    const auto Root = MakeNumberObject(
        TEXT("version"),
        1.0
    );

    FReader Reader;

    int32 Version = 0;

    TestTrue(
        TEXT("Integral JSON number is accepted"),
        Reader.ReadInt32(
            *Root,
            TEXT("version"),
            TEXT("$"),
            1,
            MAX_int32,
            Version
        )
    );

    TestEqual(TEXT("Version equals one"), Version, 1);

    return true;
}

// =========================================================
// 11 - FRACTIONAL INTEGER
// =========================================================

MB_FIELD_READER_TEST(RejectFractionalInteger)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const double Cases[] =
    {
        0.5,
        -0.5,
        1.5,
        -1.5,
        1.000001,
        2147483646.5
    };

    for (double Number : Cases)
    {
        const auto Root = MakeNumberObject(
            TEXT("version"),
            Number
        );

        FReader Reader;
        int32 Output = 42;

        TestFalse(
            TEXT("Fractional value is rejected"),
            Reader.ReadInt32(
                *Root,
                TEXT("version"),
                TEXT("$.definition"),
                MIN_int32,
                MAX_int32,
                Output
            )
        );

        ExpectFailure(
            *this,
            Reader,
            EStatus::InvalidFieldValue,
            TEXT("$.definition.version")
        );

        TestEqual(TEXT("Output unchanged"), Output, 42);
    }

    return true;
}

// =========================================================
// 12 - INTEGER OVERFLOW AND NON-FINITE VALUES
// =========================================================

MB_FIELD_READER_TEST(RejectIntegerOverflow)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const double Cases[] =
    {
        2147483648.0,
        -2147483649.0,
        1.0e100,
        -1.0e100,

        std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity(),
        std::numeric_limits<double>::quiet_NaN()
    };

    for (double Number : Cases)
    {
        const auto Root = MakeNumberObject(
            TEXT("value"),
            Number
        );

        FReader Reader;
        int32 Output = 42;

        TestFalse(
            TEXT("Out-of-range integer is rejected"),
            Reader.ReadInt32(
                *Root,
                TEXT("value"),
                TEXT("$"),
                MIN_int32,
                MAX_int32,
                Output
            )
        );

        ExpectFailure(
            *this,
            Reader,
            EStatus::InvalidFieldValue,
            TEXT("$.value")
        );

        TestEqual(TEXT("Output unchanged"), Output, 42);
    }

    const auto Root = MakeNumberObject(
        TEXT("version"),
        0.0
    );

    FReader Reader;
    int32 Output = 42;

    TestFalse(
        TEXT("Version below minimum is rejected"),
        Reader.ReadInt32(
            *Root,
            TEXT("version"),
            TEXT("$.definition"),
            1,
            MAX_int32,
            Output
        )
    );

    ExpectFailure(
        *this,
        Reader,
        EStatus::InvalidFieldValue,
        TEXT("$.definition.version")
    );

    return true;
}

// =========================================================
// 13 - VALID GUID
// =========================================================

MB_FIELD_READER_TEST(ReadValidGuid)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const FGuid Expected = FGuid::NewGuid();

    const FString Canonical = Expected.ToString(
        EGuidFormats::DigitsWithHyphens
    );

    const FString Cases[] =
    {
        Canonical.ToLower(),
        Canonical.ToUpper()
    };

    for (const FString& Text : Cases)
    {
        const auto Root = MakeStringObject(
            TEXT("nodeId"),
            Text
        );

        FReader Reader;

        FGuid Output;

        TestTrue(
            TEXT("Canonical GUID is accepted"),
            Reader.ReadGuid(
                *Root,
                TEXT("nodeId"),
                TEXT("$.design.nodes[0]"),
                Output
            )
        );

        TestTrue(
            TEXT("Exact GUID is restored"),
            Output == Expected
        );
    }

    return true;
}

// =========================================================
// 14 - INVALID GUID
// =========================================================

MB_FIELD_READER_TEST(RejectInvalidGuid)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const TCHAR* Cases[] =
    {
        TEXT(""),
        TEXT("not-a-guid"),
        TEXT("00000000-0000-0000-0000-000000000000"),
        TEXT("a0000000000000000000000000000001"),
        TEXT("{a0000000-0000-0000-0000-000000000001}"),
        TEXT("g0000000-0000-0000-0000-000000000001"),
        TEXT("a0000000-0000-0000-0000-00000000000"),
        TEXT("a0000000-0000-0000-0000-000000000001 ")
    };

    for (const TCHAR* Text : Cases)
    {
        const auto Root = MakeStringObject(
            TEXT("nodeId"),
            Text
        );

        FReader Reader;

        const FGuid Original = FGuid::NewGuid();

        FGuid Output = Original;

        TestFalse(
            TEXT("Invalid GUID is rejected"),
            Reader.ReadGuid(
                *Root,
                TEXT("nodeId"),
                TEXT("$.design.nodes[0]"),
                Output
            )
        );

        ExpectFailure(
            *this,
            Reader,
            EStatus::InvalidFieldValue,
            TEXT("$.design.nodes[0].nodeId")
        );

        TestTrue(
            TEXT("Previous GUID remains unchanged"),
            Output == Original
        );
    }

    return true;
}

// =========================================================
// 15 - NULLABLE GUID
// =========================================================

MB_FIELD_READER_TEST(ReadNullableGuid)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const auto Root = MakeShared<FJsonObject>();

    Root->SetField(
        TEXT("parentRevisionId"),
        MakeShared<FJsonValueNull>()
    );

    FReader Reader;

    FGuid Output = FGuid::NewGuid();

    TestTrue(
        TEXT("Null parent revision is accepted"),
        Reader.ReadNullableGuid(
            *Root,
            TEXT("parentRevisionId"),
            TEXT("$.design"),
            Output
        )
    );

    TestFalse(
        TEXT("Null is restored as invalid GUID"),
        Output.IsValid()
    );

    const FGuid ParentID = FGuid::NewGuid();

    Root->SetStringField(
        TEXT("parentRevisionId"),
        ParentID.ToString(
            EGuidFormats::DigitsWithHyphens
        )
    );

    TestTrue(
        TEXT("Valid parent revision is accepted"),
        Reader.ReadNullableGuid(
            *Root,
            TEXT("parentRevisionId"),
            TEXT("$.design"),
            Output
        )
    );

    TestTrue(
        TEXT("Parent identity is preserved"),
        Output == ParentID
    );

    Root->SetStringField(
        TEXT("parentRevisionId"),
        TEXT("00000000-0000-0000-0000-000000000000")
    );

    TestFalse(
        TEXT("Zero GUID string is not equivalent to null"),
        Reader.ReadNullableGuid(
            *Root,
            TEXT("parentRevisionId"),
            TEXT("$.design"),
            Output
        )
    );

    ExpectFailure(
        *this,
        Reader,
        EStatus::InvalidFieldValue,
        TEXT("$.design.parentRevisionId")
    );

    TestTrue(
        TEXT("Previous parent identity is preserved"),
        Output == ParentID
    );

    return true;
}

// =========================================================
// 16 - VALID NUMBER ARRAY
// =========================================================

MB_FIELD_READER_TEST(ReadValidNumberArray)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const TArray<double> Expected =
    {
        123.456789,
        -234.567891,
        0.000001
    };

    const auto Root = MakeNumberArrayObject(
        TEXT("translation"),
        Expected
    );

    FReader Reader;

    TArray<double> Output;

    TestTrue(
        TEXT("Numeric array is accepted"),
        Reader.ReadNumberArray(
            *Root,
            TEXT("translation"),
            TEXT("$.transform"),
            3,
            Output
        )
    );

    TestTrue(
        TEXT("Numeric values are preserved"),
        Output == Expected
    );

    return true;
}

// =========================================================
// 17 - INVALID NUMBER ARRAYS
// =========================================================

MB_FIELD_READER_TEST(RejectInvalidNumberArray)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const TCHAR* WrongSizes[] =
    {
        TEXT("{\"value\":[]}"),
        TEXT("{\"value\":[1,2]}"),
        TEXT("{\"value\":[1,2,3,4]}")
    };

    for (const TCHAR* Json : WrongSizes)
    {
        const auto Root = ParseObject(Json);

        if (!Root.IsValid())
        {
            AddError(TEXT("Test JSON parsing failed."));
            return false;
        }

        FReader Reader;
        TArray<double> Output = {99.0};

        TestFalse(
            TEXT("Incorrect component count is rejected"),
            Reader.ReadNumberArray(
                *Root,
                TEXT("value"),
                TEXT("$"),
                3,
                Output
            )
        );

        ExpectFailure(
            *this,
            Reader,
            EStatus::InvalidFieldValue,
            TEXT("$.value")
        );

        TestTrue(
            TEXT("Previous array is preserved"),
            Output == TArray<double>{99.0}
        );
    }

    const TCHAR* WrongTypes[] =
    {
        TEXT("{\"value\":[1,\"2\",3]}"),
        TEXT("{\"value\":[1,true,3]}"),
        TEXT("{\"value\":[1,null,3]}"),
        TEXT("{\"value\":[1,{},3]}"),
        TEXT("{\"value\":[1,[],3]}")
    };

    for (const TCHAR* Json : WrongTypes)
    {
        const auto Root = ParseObject(Json);

        if (!Root.IsValid())
        {
            AddError(TEXT("Test JSON parsing failed."));
            return false;
        }

        FReader Reader;
        TArray<double> Output;

        TestFalse(
            TEXT("Non-numeric element is rejected"),
            Reader.ReadNumberArray(
                *Root,
                TEXT("value"),
                TEXT("$"),
                3,
                Output
            )
        );

        ExpectFailure(
            *this,
            Reader,
            EStatus::InvalidFieldType,
            TEXT("$.value[1]")
        );
    }

    const double NonFiniteValues[] =
    {
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity()
    };

    for (double Number : NonFiniteValues)
    {
        const auto Root = MakeNumberArrayObject(
            TEXT("value"),
            {1.0, Number, 3.0}
        );

        FReader Reader;
        TArray<double> Output;

        TestFalse(
            TEXT("Non-finite number is rejected"),
            Reader.ReadNumberArray(
                *Root,
                TEXT("value"),
                TEXT("$"),
                3,
                Output
            )
        );

        ExpectFailure(
            *this,
            Reader,
            EStatus::InvalidFieldValue,
            TEXT("$.value[1]")
        );
    }

    return true;
}

// =========================================================
// 18 - VALID TRANSFORM
// =========================================================

MB_FIELD_READER_TEST(ReadValidTransform)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const FQuat Rotation =
        FRotator(12.5, 37.25, -18.75).Quaternion();

    const FVector Position(
        123.456789,
        -234.567891,
        345.678912
    );

    const FVector Scale(
        1.25,
        0.75,
        2.5
    );

    const FTransform Expected(
        Rotation,
        Position,
        Scale
    );

    const auto Root = MakeTransformObject(
        {
            Position.X,
            Position.Y,
            Position.Z
        },
        {
            Rotation.X,
            Rotation.Y,
            Rotation.Z,
            Rotation.W
        },
        {
            Scale.X,
            Scale.Y,
            Scale.Z
        }
    );

    FReader Reader;

    FTransform Output = FTransform::Identity;

    TestTrue(
        TEXT("Valid transform is accepted"),
        Reader.ReadTransform(
            *Root,
            TEXT("transform"),
            TEXT("$.design.nodes[0]"),
            Output
        )
    );

    TestTrue(
        TEXT("Transform values are preserved"),
        Output.Equals(Expected, 1.0e-9)
    );

    TestTrue(
        TEXT("Rotation remains normalized"),
        Output.IsRotationNormalized()
    );

    return true;
}

// =========================================================
// 19 - INVALID QUATERNION
// =========================================================

MB_FIELD_READER_TEST(RejectInvalidQuaternion)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const TArray<TArray<double>> Cases =
    {
        {0.0, 0.0, 0.0, 0.0},
        {0.0, 0.0, 0.0, 0.5},
        {0.0, 0.0, 0.0, 2.0},
        {1.0, 1.0, 1.0, 1.0}
    };

    const FTransform Original(
        FQuat::Identity,
        FVector(42.0, 10.0, 5.0),
        FVector::OneVector
    );

    for (const TArray<double>& Rotation : Cases)
    {
        const auto Root = MakeTransformObject(
            {0.0, 0.0, 0.0},
            Rotation,
            {1.0, 1.0, 1.0}
        );

        FReader Reader;

        FTransform Output = Original;

        TestFalse(
            TEXT("Non-normalized quaternion is rejected"),
            Reader.ReadTransform(
                *Root,
                TEXT("transform"),
                TEXT("$.design.nodes[0]"),
                Output
            )
        );

        ExpectFailure(
            *this,
            Reader,
            EStatus::InvalidFieldValue,
            TEXT("$.design.nodes[0].transform.rotation")
        );

        TestTrue(
            TEXT("Previous transform remains unchanged"),
            Output.Equals(Original, 0.0)
        );
    }

    const auto Root = MakeTransformObject(
        {0.0, 0.0, 0.0},
        {1.0e100, 0.0, 0.0, 1.0},
        {1.0, 1.0, 1.0}
    );

    FReader Reader;
    FTransform Output = Original;

    TestFalse(
        TEXT("Oversized quaternion component is rejected"),
        Reader.ReadTransform(
            *Root,
            TEXT("transform"),
            TEXT("$.design.nodes[0]"),
            Output
        )
    );

    ExpectFailure(
        *this,
        Reader,
        EStatus::InvalidFieldValue,
        TEXT("$.design.nodes[0].transform.rotation[0]")
    );

    return true;
}

// =========================================================
// 20 - INVALID SCALE
// =========================================================

MB_FIELD_READER_TEST(RejectInvalidScale)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const double InvalidValues[] =
    {
        0.0,
        -0.001,
        -1.0,
        -100.0
    };

    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        for (double Invalid : InvalidValues)
        {
            TArray<double> Scale =
            {
                1.0,
                1.0,
                1.0
            };

            Scale[Axis] = Invalid;

            const auto Root = MakeTransformObject(
                {0.0, 0.0, 0.0},
                {0.0, 0.0, 0.0, 1.0},
                Scale
            );

            FReader Reader;

            FTransform Output = FTransform::Identity;

            TestFalse(
                TEXT("Non-positive scale is rejected"),
                Reader.ReadTransform(
                    *Root,
                    TEXT("transform"),
                    TEXT("$.design.nodes[3]"),
                    Output
                )
            );

            ExpectFailure(
                *this,
                Reader,
                EStatus::InvalidFieldValue,
                FString::Printf(
                    TEXT("$.design.nodes[3].transform.scale[%d]"),
                    Axis
                )
            );
        }
    }

    return true;
}

// =========================================================
// 21 - DEFINITION IDENTITY
// =========================================================

MB_FIELD_READER_TEST(ReadDefinitionIdentity)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const FGuid DefinitionID = FGuid::NewGuid();

    const auto Definition = MakeShared<FJsonObject>();

    Definition->SetStringField(
        TEXT("id"),
        DefinitionID.ToString(
            EGuidFormats::DigitsWithHyphens
        )
    );

    Definition->SetNumberField(
        TEXT("version"),
        5.0
    );

    const auto Root = MakeShared<FJsonObject>();

    Root->SetObjectField(
        TEXT("definition"),
        Definition
    );

    FReader Reader;

    FMachinePartDefinitionIdentity Output;

    TestTrue(
        TEXT("Valid definition identity is accepted"),
        Reader.ReadDefinitionIdentity(
            *Root,
            TEXT("definition"),
            TEXT("$.design.nodes[0]"),
            Output
        )
    );

    TestTrue(
        TEXT("Definition GUID is preserved"),
        Output.PartDefinitionID == DefinitionID
    );

    TestEqual(
        TEXT("Definition version is preserved"),
        Output.DefinitionVersion,
        5
    );

    TestTrue(
        TEXT("Definition identity is valid"),
        Output.IsValid()
    );

    const FMachinePartDefinitionIdentity Before =
        Output;

    Definition->SetNumberField(
        TEXT("version"),
        0.0
    );

    TestFalse(
        TEXT("Zero definition version is rejected"),
        Reader.ReadDefinitionIdentity(
            *Root,
            TEXT("definition"),
            TEXT("$.design.nodes[0]"),
            Output
        )
    );

    ExpectFailure(
        *this,
        Reader,
        EStatus::InvalidFieldValue,
        TEXT("$.design.nodes[0].definition.version")
    );

    TestTrue(
        TEXT("Previous definition identity is preserved"),
        Output == Before
    );

    return true;
}

// =========================================================
// 22 - SOCKET NAMES
// =========================================================

MB_FIELD_READER_TEST(ReadSocketName)
{
    using namespace MachineDesignJsonFieldReaderTests;

    {
        const auto Root = MakeStringObject(
            TEXT("socketA"),
            TEXT("MountA")
        );

        FReader Reader;

        FName Output = NAME_None;

        TestTrue(
            TEXT("Valid socket name is accepted"),
            Reader.ReadSocketName(
                *Root,
                TEXT("socketA"),
                TEXT("$.design.connections[0]"),
                Output
            )
        );

        TestEqual(
            TEXT("Socket identity is preserved"),
            Output,
            FName(TEXT("MountA"))
        );
    }

    const TCHAR* InvalidNames[] =
    {
        TEXT(""),
        TEXT("None"),
        TEXT("none"),
        TEXT("NONE")
    };

    for (const TCHAR* Name : InvalidNames)
    {
        const auto Root = MakeStringObject(
            TEXT("socketA"),
            Name
        );

        FReader Reader;

        FName Output(TEXT("OriginalSocket"));

        TestFalse(
            TEXT("Invalid socket name is rejected"),
            Reader.ReadSocketName(
                *Root,
                TEXT("socketA"),
                TEXT("$.design.connections[0]"),
                Output
            )
        );

        ExpectFailure(
            *this,
            Reader,
            EStatus::InvalidFieldValue,
            TEXT("$.design.connections[0].socketA")
        );

        TestEqual(
            TEXT("Previous socket is preserved"),
            Output,
            FName(TEXT("OriginalSocket"))
        );
    }

    {
        const auto Root = MakeStringObject(
            TEXT("socketA"),
            FString::ChrN(
                FSchema::MaxSocketNameLength,
                TEXT('S')
            )
        );

        FReader Reader;
        FName Output;

        TestTrue(
            TEXT("Maximum socket length is accepted"),
            Reader.ReadSocketName(
                *Root,
                TEXT("socketA"),
                TEXT("$"),
                Output
            )
        );

        Root->SetStringField(
            TEXT("socketA"),
            FString::ChrN(
                FSchema::MaxSocketNameLength + 1,
                TEXT('S')
            )
        );

        TestFalse(
            TEXT("Oversized socket name is rejected"),
            Reader.ReadSocketName(
                *Root,
                TEXT("socketA"),
                TEXT("$"),
                Output
            )
        );

        ExpectFailure(
            *this,
            Reader,
            EStatus::LimitExceeded,
            TEXT("$.socketA")
        );
    }

    return true;
}

// =========================================================
// 23 - CONNECTION TYPE MAPPINGS
// =========================================================

MB_FIELD_READER_TEST(ReadConnectionTypes)
{
    using namespace MachineDesignJsonFieldReaderTests;

    struct FCase
    {
        const TCHAR* Token;
        EConnectionType Expected;
    };

    const FCase Cases[] =
    {
        {TEXT("Structural"), EConnectionType::Structural},
        {TEXT("Fixed"), EConnectionType::Fixed},
        {TEXT("Revolute"), EConnectionType::Revolute},
        {TEXT("Prismatic"), EConnectionType::Prismatic},
        {TEXT("BallSocket"), EConnectionType::BallSocket},
        {TEXT("Electrical"), EConnectionType::Electrical},
        {TEXT("Data"), EConnectionType::Data}
    };

    for (const FCase& Case : Cases)
    {
        const auto Root = MakeStringObject(
            TEXT("type"),
            Case.Token
        );

        FReader Reader;

        EConnectionType Output =
            static_cast<EConnectionType>(255);

        TestTrue(
            TEXT("Known connection token is accepted"),
            Reader.ReadConnectionType(
                *Root,
                TEXT("type"),
                TEXT("$.design.connections[0]"),
                Output
            )
        );

        TestTrue(
            TEXT("Connection enum is restored"),
            Output == Case.Expected
        );
    }

    return true;
}

// =========================================================
// 24 - UNKNOWN CONNECTION TYPE
// =========================================================

MB_FIELD_READER_TEST(RejectUnknownConnectionType)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const TCHAR* Cases[] =
    {
        TEXT(""),
        TEXT("Unknown"),
        TEXT("structural"),
        TEXT("STRUCTURAL"),
        TEXT("Structural "),
        TEXT("Hydraulic"),
        TEXT("0")
    };

    for (const TCHAR* Token : Cases)
    {
        const auto Root = MakeStringObject(
            TEXT("type"),
            Token
        );

        FReader Reader;

        EConnectionType Output =
            EConnectionType::Electrical;

        TestFalse(
            TEXT("Unknown token is rejected"),
            Reader.ReadConnectionType(
                *Root,
                TEXT("type"),
                TEXT("$.design.connections[0]"),
                Output
            )
        );

        ExpectFailure(
            *this,
            Reader,
            EStatus::InvalidFieldValue,
            TEXT("$.design.connections[0].type")
        );

        TestTrue(
            TEXT("Previous enum is preserved"),
            Output == EConnectionType::Electrical
        );
    }

    return true;
}

// =========================================================
// 25 - FIRST ERROR PRESERVATION
// =========================================================

MB_FIELD_READER_TEST(PreserveFirstError)
{
    using namespace MachineDesignJsonFieldReaderTests;

    const auto Root = MakeNumberObject(
        TEXT("valid"),
        7.0
    );

    FReader Reader;

    FString Name = TEXT("Original");

    TestFalse(
        TEXT("First missing field fails"),
        Reader.ReadString(
            *Root,
            TEXT("missingName"),
            TEXT("$.design"),
            128,
            Name
        )
    );

    const FResult FirstError =
        Reader.GetResult();

    int32 Output = 42;

    TestFalse(
        TEXT("Further reads are blocked"),
        Reader.ReadInt32(
            *Root,
            TEXT("valid"),
            TEXT("$.design"),
            0,
            10,
            Output
        )
    );

    TestEqual(
        TEXT("Valid field does not modify output after failure"),
        Output,
        42
    );

    TestFalse(
        TEXT("Further invalid reads are blocked"),
        Reader.ReadInt32(
            *Root,
            TEXT("anotherMissingField"),
            TEXT("$.design"),
            0,
            10,
            Output
        )
    );

    TestTrue(
        TEXT("First status is preserved"),
        Reader.GetResult().Status ==
            FirstError.Status
    );

    TestEqual(
        TEXT("First field path is preserved"),
        Reader.GetResult().FieldPath,
        FirstError.FieldPath
    );

    TestEqual(
        TEXT("First diagnostic message is preserved"),
        Reader.GetResult().Message.ToString(),
        FirstError.Message.ToString()
    );

    ExpectFailure(
        *this,
        Reader,
        EStatus::MissingRequiredField,
        TEXT("$.design.missingName")
    );

    return true;
}

// =========================================================
// 26 - OUTPUT ATOMICITY
// =========================================================

MB_FIELD_READER_TEST(PreserveOutputOnFailure)
{
    using namespace MachineDesignJsonFieldReaderTests;

    // Object output.

    {
        const auto Root = MakeNumberObject(
            TEXT("design"),
            42.0
        );

        const auto Original = MakeShared<FJsonObject>();

        Original->SetStringField(
            TEXT("marker"),
            TEXT("Original")
        );

        TSharedPtr<FJsonObject> Output = Original;

        FReader Reader;

        TestFalse(
            TEXT("Invalid object read fails"),
            Reader.ReadObject(
                *Root,
                TEXT("design"),
                TEXT("$"),
                Output
            )
        );

        TestTrue(
            TEXT("Original object pointer is preserved"),
            Output.Get() == &Original.Get()
        );
    }

    // Transform output after a late validation failure.

    {
        const auto Root = MakeTransformObject(
            {100.0, 200.0, 300.0},
            {0.0, 0.0, 0.0, 1.0},
            {1.0, 1.0, -1.0}
        );

        const FTransform Original(
            FRotator(15.0, 25.0, 35.0),
            FVector(10.0, 20.0, 30.0),
            FVector(2.0, 3.0, 4.0)
        );

        FTransform Output = Original;

        FReader Reader;

        TestFalse(
            TEXT("Late transform validation fails"),
            Reader.ReadTransform(
                *Root,
                TEXT("transform"),
                TEXT("$.design.nodes[0]"),
                Output
            )
        );

        TestTrue(
            TEXT("Entire original transform is preserved"),
            Output.Equals(Original, 0.0)
        );
    }

    // Definition identity after successful GUID parsing
    // followed by an invalid version.

    {
        const FGuid NewID = FGuid::NewGuid();

        const auto Definition =
            MakeShared<FJsonObject>();

        Definition->SetStringField(
            TEXT("id"),
            NewID.ToString(
                EGuidFormats::DigitsWithHyphens
            )
        );

        Definition->SetNumberField(
            TEXT("version"),
            -1.0
        );

        const auto Root = MakeShared<FJsonObject>();

        Root->SetObjectField(
            TEXT("definition"),
            Definition
        );

        FMachinePartDefinitionIdentity Original;

        Original.PartDefinitionID =
            FGuid::NewGuid();

        Original.DefinitionVersion = 7;

        FMachinePartDefinitionIdentity Output =
            Original;

        FReader Reader;

        TestFalse(
            TEXT("Late definition validation fails"),
            Reader.ReadDefinitionIdentity(
                *Root,
                TEXT("definition"),
                TEXT("$.design.nodes[0]"),
                Output
            )
        );

        TestTrue(
            TEXT("Entire original definition identity is preserved"),
            Output == Original
        );
    }

    // Numeric array after two successfully read values.

    {
        const auto Root = ParseObject(
            TEXT("{\"value\":[1,2,\"invalid\"]}")
        );

        if (!Root.IsValid())
        {
            AddError(TEXT("Test JSON parsing failed."));
            return false;
        }

        const TArray<double> Original =
        {
            99.0,
            100.0
        };

        TArray<double> Output = Original;

        FReader Reader;

        TestFalse(
            TEXT("Late numeric array validation fails"),
            Reader.ReadNumberArray(
                *Root,
                TEXT("value"),
                TEXT("$"),
                3,
                Output
            )
        );

        TestTrue(
            TEXT("Entire original numeric array is preserved"),
            Output == Original
        );
    }

    return true;
}

#undef MB_FIELD_READER_TEST

#endif

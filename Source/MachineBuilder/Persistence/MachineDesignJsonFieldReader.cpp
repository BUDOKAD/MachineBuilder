
#include "Persistence/MachineDesignJsonFieldReader.h"

#include "Persistence/MachineDesignJsonSchema.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

#include <cmath>

namespace MachineDesignJsonFieldReading
{
    using FSchema = FMachineDesignJsonSchema;
    using EStatus = EMachineDesignPersistenceStatus;
}

// =====================================================
// CONSTRUCTION AND RESULT
// =====================================================

FMachineDesignJsonFieldReader::
FMachineDesignJsonFieldReader()
{
    Result.Status =
        EMachineDesignPersistenceStatus::Success;
}

const FMachineDesignPersistenceResult&
FMachineDesignJsonFieldReader::GetResult() const
{
    return Result;
}

bool FMachineDesignJsonFieldReader::HasFailed() const
{
    return !Result.IsSuccess();
}

// =====================================================
// ERROR HANDLING
// =====================================================

bool FMachineDesignJsonFieldReader::Reject(
    EMachineDesignPersistenceStatus Status,
    const FString& Message,
    const FString& FieldPath
)
{
    // Preserve the first failure.
    if (!HasFailed())
    {
        Result =
            FMachineDesignPersistenceResult::MakeFailure(
                Status,
                FText::FromString(Message),
                FieldPath
            );
    }

    return false;
}

FString FMachineDesignJsonFieldReader::MakeFieldPath(
    const FString& ObjectPath,
    const TCHAR* Field
)
{
    return ObjectPath + TEXT(".") + Field;
}

// =====================================================
// REQUIRED FIELD LOOKUP
// =====================================================

bool FMachineDesignJsonFieldReader::ReadRequiredField(
    const FJsonObject& Object,
    const TCHAR* Field,
    const FString& ObjectPath,
    TSharedPtr<FJsonValue>& OutValue
)
{
    using namespace MachineDesignJsonFieldReading;

    if (HasFailed())
    {
        return false;
    }

    const FString FieldPath =
        MakeFieldPath(ObjectPath, Field);

    // JSON field names are case-sensitive.
    // Do not rely on implicit FString key comparison.
    for (const auto& Pair : Object.Values)
    {
        if (!Pair.Key.Equals(
            Field,
            ESearchCase::CaseSensitive))
        {
            continue;
        }

        if (!Pair.Value.IsValid())
        {
            return Reject(
                EStatus::InvalidFieldValue,
                TEXT("JSON field contains an invalid value."),
                FieldPath
            );
        }

        OutValue = Pair.Value;

        return true;
    }

    return Reject(
        EStatus::MissingRequiredField,
        TEXT("Required JSON field is missing."),
        FieldPath
    );
}

// =====================================================
// OBJECT READER
// =====================================================

bool FMachineDesignJsonFieldReader::ReadObject(
    const FJsonObject& Object,
    const TCHAR* Field,
    const FString& ObjectPath,
    TSharedPtr<FJsonObject>& OutValue
)
{
    using namespace MachineDesignJsonFieldReading;

    TSharedPtr<FJsonValue> Value;

    if (!ReadRequiredField(
        Object,
        Field,
        ObjectPath,
        Value))
    {
        return false;
    }

    if (Value->Type != EJson::Object)
    {
        return Reject(
            EStatus::InvalidFieldType,
            TEXT("Expected a JSON object."),
            MakeFieldPath(ObjectPath, Field)
        );
    }

    const TSharedPtr<FJsonObject> Candidate =
        Value->AsObject();

    if (!Candidate.IsValid())
    {
        return Reject(
            EStatus::InvalidFieldValue,
            TEXT("JSON object is invalid."),
            MakeFieldPath(ObjectPath, Field)
        );
    }

    OutValue = Candidate;

    return true;
}

// =====================================================
// ARRAY READER
// =====================================================

bool FMachineDesignJsonFieldReader::ReadArray(
    const FJsonObject& Object,
    const TCHAR* Field,
    const FString& ObjectPath,
    int32 MaxCount,
    TArray<TSharedPtr<FJsonValue>>& OutValue
)
{
    using namespace MachineDesignJsonFieldReading;

    TSharedPtr<FJsonValue> Value;

    if (!ReadRequiredField(
        Object,
        Field,
        ObjectPath,
        Value))
    {
        return false;
    }

    const FString FieldPath =
        MakeFieldPath(ObjectPath, Field);

    if (Value->Type != EJson::Array)
    {
        return Reject(
            EStatus::InvalidFieldType,
            TEXT("Expected a JSON array."),
            FieldPath
        );
    }

    const TArray<TSharedPtr<FJsonValue>>& Values =
        Value->AsArray();

    if (MaxCount < 0)
    {
        return Reject(
            EStatus::InvalidFieldValue,
            TEXT("Invalid array reader limit."),
            FieldPath
        );
    }

    if (Values.Num() > MaxCount)
    {
        return Reject(
            EStatus::LimitExceeded,
            TEXT("Maximum array element count exceeded."),
            FieldPath
        );
    }

    OutValue = Values;

    return true;
}

// =====================================================
// TEXT VALIDATION
// =====================================================

bool FMachineDesignJsonFieldReader::IsValidText(
    const FString& Value
)
{
    for (int32 Index = 0;
         Index < Value.Len();
         ++Index)
    {
        const uint32 Code =
            static_cast<uint32>(Value[Index]);

        if (Code == 0)
        {
            return false;
        }

        if constexpr (sizeof(TCHAR) == 2)
        {
            if (Code >= 0xD800 &&
                Code <= 0xDBFF)
            {
                if (Index + 1 >= Value.Len())
                {
                    return false;
                }

                const uint32 Low =
                    static_cast<uint32>(
                        Value[Index + 1]
                    );

                if (Low < 0xDC00 ||
                    Low > 0xDFFF)
                {
                    return false;
                }

                ++Index;
            }
            else if (Code >= 0xDC00 &&
                     Code <= 0xDFFF)
            {
                return false;
            }
        }
        else
        {
            if (Code > 0x10FFFF ||
                (Code >= 0xD800 &&
                 Code <= 0xDFFF))
            {
                return false;
            }
        }
    }

    return true;
}

// =====================================================
// STRING READER
// =====================================================

bool FMachineDesignJsonFieldReader::ReadString(
    const FJsonObject& Object,
    const TCHAR* Field,
    const FString& ObjectPath,
    int32 MaxLength,
    FString& OutValue
)
{
    using namespace MachineDesignJsonFieldReading;

    TSharedPtr<FJsonValue> Value;

    if (!ReadRequiredField(
        Object,
        Field,
        ObjectPath,
        Value))
    {
        return false;
    }

    const FString FieldPath =
        MakeFieldPath(ObjectPath, Field);

    if (Value->Type != EJson::String)
    {
        return Reject(
            EStatus::InvalidFieldType,
            TEXT("Expected a JSON string."),
            FieldPath
        );
    }

    const FString Candidate =
        Value->AsString();

    if (MaxLength < 0)
    {
        return Reject(
            EStatus::InvalidFieldValue,
            TEXT("Invalid string reader limit."),
            FieldPath
        );
    }

    if (Candidate.Len() > MaxLength)
    {
        return Reject(
            EStatus::LimitExceeded,
            TEXT("Maximum string length exceeded."),
            FieldPath
        );
    }

    if (!IsValidText(Candidate))
    {
        return Reject(
            EStatus::InvalidFieldValue,
            TEXT("String contains invalid Unicode or null characters."),
            FieldPath
        );
    }

    OutValue = Candidate;

    return true;
}

// =====================================================
// INTEGER READER
// =====================================================

bool FMachineDesignJsonFieldReader::ReadInt32(
    const FJsonObject& Object,
    const TCHAR* Field,
    const FString& ObjectPath,
    int32 Minimum,
    int32 Maximum,
    int32& OutValue
)
{
    using namespace MachineDesignJsonFieldReading;

    TSharedPtr<FJsonValue> Value;

    if (!ReadRequiredField(
        Object,
        Field,
        ObjectPath,
        Value))
    {
        return false;
    }

    const FString FieldPath =
        MakeFieldPath(ObjectPath, Field);

    if (Value->Type != EJson::Number)
    {
        return Reject(
            EStatus::InvalidFieldType,
            TEXT("Expected a JSON number."),
            FieldPath
        );
    }

    const double Number =
        Value->AsNumber();

    // Validate before conversion to int32.
    if (!FMath::IsFinite(Number) ||
        Number < static_cast<double>(Minimum) ||
        Number > static_cast<double>(Maximum) ||
        std::trunc(Number) != Number)
    {
        return Reject(
            EStatus::InvalidFieldValue,
            TEXT("Expected an integer within the permitted range."),
            FieldPath
        );
    }

    OutValue = static_cast<int32>(Number);

    return true;
}

// =====================================================
// GUID VALIDATION
// =====================================================

bool FMachineDesignJsonFieldReader::ParseGuidValue(
    const FString& Value,
    const FString& FieldPath,
    FGuid& OutValue
)
{
    using namespace MachineDesignJsonFieldReading;

    if (Value.Len() != FSchema::GuidStringLength)
    {
        return Reject(
            EStatus::InvalidFieldValue,
            TEXT("GUID must use the hyphenated 36-character format."),
            FieldPath
        );
    }

    FGuid Candidate;

    if (!FGuid::ParseExact(
            Value,
            EGuidFormats::DigitsWithHyphens,
            Candidate) ||
        !Candidate.IsValid())
    {
        return Reject(
            EStatus::InvalidFieldValue,
            TEXT("GUID is invalid or zero."),
            FieldPath
        );
    }

    // Verify the full canonical representation.
    // Both uppercase and lowercase hex are accepted.
    if (!Candidate.ToString(
            EGuidFormats::DigitsWithHyphens
        ).Equals(
            Value,
            ESearchCase::IgnoreCase))
    {
        return Reject(
            EStatus::InvalidFieldValue,
            TEXT("GUID representation is invalid."),
            FieldPath
        );
    }

    OutValue = Candidate;

    return true;
}

bool FMachineDesignJsonFieldReader::ReadGuid(
    const FJsonObject& Object,
    const TCHAR* Field,
    const FString& ObjectPath,
    FGuid& OutValue
)
{
    using namespace MachineDesignJsonFieldReading;

    TSharedPtr<FJsonValue> Value;

    if (!ReadRequiredField(
        Object,
        Field,
        ObjectPath,
        Value))
    {
        return false;
    }

    const FString FieldPath =
        MakeFieldPath(ObjectPath, Field);

    if (Value->Type != EJson::String)
    {
        return Reject(
            EStatus::InvalidFieldType,
            TEXT("Expected a GUID string."),
            FieldPath
        );
    }

    return ParseGuidValue(
        Value->AsString(),
        FieldPath,
        OutValue
    );
}

bool FMachineDesignJsonFieldReader::ReadNullableGuid(
    const FJsonObject& Object,
    const TCHAR* Field,
    const FString& ObjectPath,
    FGuid& OutValue
)
{
    using namespace MachineDesignJsonFieldReading;

    TSharedPtr<FJsonValue> Value;

    if (!ReadRequiredField(
        Object,
        Field,
        ObjectPath,
        Value))
    {
        return false;
    }

    const FString FieldPath =
        MakeFieldPath(ObjectPath, Field);

    if (Value->Type == EJson::Null)
    {
        OutValue = FGuid();

        return true;
    }

    if (Value->Type != EJson::String)
    {
        return Reject(
            EStatus::InvalidFieldType,
            TEXT("Expected a GUID string or null."),
            FieldPath
        );
    }

    return ParseGuidValue(
        Value->AsString(),
        FieldPath,
        OutValue
    );
}

// =====================================================
// NUMERIC ARRAY READER
// =====================================================

bool FMachineDesignJsonFieldReader::ReadNumberArray(
    const FJsonObject& Object,
    const TCHAR* Field,
    const FString& ObjectPath,
    int32 ExpectedCount,
    TArray<double>& OutValue
)
{
    using namespace MachineDesignJsonFieldReading;

    TSharedPtr<FJsonValue> Value;

    if (!ReadRequiredField(
        Object,
        Field,
        ObjectPath,
        Value))
    {
        return false;
    }

    const FString FieldPath =
        MakeFieldPath(ObjectPath, Field);

    if (Value->Type != EJson::Array)
    {
        return Reject(
            EStatus::InvalidFieldType,
            TEXT("Expected a numeric JSON array."),
            FieldPath
        );
    }

    const TArray<TSharedPtr<FJsonValue>>& Values =
        Value->AsArray();

    if (Values.Num() != ExpectedCount ||
        ExpectedCount < 0)
    {
        return Reject(
            EStatus::InvalidFieldValue,
            FString::Printf(
                TEXT("Expected exactly %d numeric components."),
                ExpectedCount
            ),
            FieldPath
        );
    }

    TArray<double> Candidate;

    Candidate.Reserve(ExpectedCount);

    for (int32 Index = 0;
         Index < Values.Num();
         ++Index)
    {
        const FString ElementPath =
            FString::Printf(
                TEXT("%s[%d]"),
                *FieldPath,
                Index
            );

        const TSharedPtr<FJsonValue>& Element =
            Values[Index];

        if (!Element.IsValid() ||
            Element->Type != EJson::Number)
        {
            return Reject(
                EStatus::InvalidFieldType,
                TEXT("Expected a numeric array element."),
                ElementPath
            );
        }

        const double Number =
            Element->AsNumber();

        if (!FMath::IsFinite(Number))
        {
            return Reject(
                EStatus::InvalidFieldValue,
                TEXT("Numeric value must be finite."),
                ElementPath
            );
        }

        Candidate.Add(Number);
    }

    OutValue = MoveTemp(Candidate);

    return true;
}

// =====================================================
// TRANSFORM READER
// =====================================================

bool FMachineDesignJsonFieldReader::ReadTransform(
    const FJsonObject& Object,
    const TCHAR* Field,
    const FString& ObjectPath,
    FTransform& OutValue
)
{
    using namespace MachineDesignJsonFieldReading;

    TSharedPtr<FJsonObject> TransformObject;

    if (!ReadObject(
        Object,
        Field,
        ObjectPath,
        TransformObject))
    {
        return false;
    }

    const FString TransformPath =
        MakeFieldPath(ObjectPath, Field);

    TArray<double> Translation;
    TArray<double> Rotation;
    TArray<double> Scale;

    if (!ReadNumberArray(
            *TransformObject,
            FSchema::Translation,
            TransformPath,
            FSchema::TranslationComponentCount,
            Translation) ||
        !ReadNumberArray(
            *TransformObject,
            FSchema::Rotation,
            TransformPath,
            FSchema::RotationComponentCount,
            Rotation) ||
        !ReadNumberArray(
            *TransformObject,
            FSchema::Scale,
            TransformPath,
            FSchema::ScaleComponentCount,
            Scale))
    {
        return false;
    }

    // Validate raw components before constructing
    // Unreal math objects.

    for (int32 Index = 0;
         Index < Rotation.Num();
         ++Index)
    {
        if (FMath::Abs(Rotation[Index]) > 2.0)
        {
            return Reject(
                EStatus::InvalidFieldValue,
                TEXT("Quaternion component is invalid."),
                FString::Printf(
                    TEXT("%s.rotation[%d]"),
                    *TransformPath,
                    Index
                )
            );
        }
    }

    for (int32 Index = 0;
         Index < Scale.Num();
         ++Index)
    {
        if (Scale[Index] <= 0.0)
        {
            return Reject(
                EStatus::InvalidFieldValue,
                TEXT("Scale components must be positive."),
                FString::Printf(
                    TEXT("%s.scale[%d]"),
                    *TransformPath,
                    Index
                )
            );
        }
    }

    const FQuat Quaternion(
        Rotation[0],
        Rotation[1],
        Rotation[2],
        Rotation[3]
    );

    if (!Quaternion.IsNormalized())
    {
        return Reject(
            EStatus::InvalidFieldValue,
            TEXT("Rotation quaternion must be normalized."),
            TransformPath + TEXT(".rotation")
        );
    }

    const FVector Position(
        Translation[0],
        Translation[1],
        Translation[2]
    );

    const FVector ScaleVector(
        Scale[0],
        Scale[1],
        Scale[2]
    );

    const FTransform Candidate(
        Quaternion,
        Position,
        ScaleVector
    );

    if (Candidate.ContainsNaN() ||
        !Candidate.IsRotationNormalized())
    {
        return Reject(
            EStatus::InvalidFieldValue,
            TEXT("Constructed transform is invalid."),
            TransformPath
        );
    }

    // Never silently normalize or repair the input.
    OutValue = Candidate;

    return true;
}

// =====================================================
// PART DEFINITION IDENTITY READER
// =====================================================

bool FMachineDesignJsonFieldReader::ReadDefinitionIdentity(
    const FJsonObject& Object,
    const TCHAR* Field,
    const FString& ObjectPath,
    FMachinePartDefinitionIdentity& OutValue
)
{
    using namespace MachineDesignJsonFieldReading;

    TSharedPtr<FJsonObject> DefinitionObject;

    if (!ReadObject(
        Object,
        Field,
        ObjectPath,
        DefinitionObject))
    {
        return false;
    }

    const FString DefinitionPath =
        MakeFieldPath(ObjectPath, Field);

    FMachinePartDefinitionIdentity Candidate;

    if (!ReadGuid(
            *DefinitionObject,
            FSchema::DefinitionId,
            DefinitionPath,
            Candidate.PartDefinitionID) ||
        !ReadInt32(
            *DefinitionObject,
            FSchema::DefinitionVersion,
            DefinitionPath,
            1,
            MAX_int32,
            Candidate.DefinitionVersion))
    {
        return false;
    }

    if (!Candidate.IsValid())
    {
        return Reject(
            EStatus::InvalidFieldValue,
            TEXT("Part definition identity is invalid."),
            DefinitionPath
        );
    }

    OutValue = Candidate;

    return true;
}

// =====================================================
// SOCKET NAME READER
// =====================================================

bool FMachineDesignJsonFieldReader::ReadSocketName(
    const FJsonObject& Object,
    const TCHAR* Field,
    const FString& ObjectPath,
    FName& OutValue
)
{
    using namespace MachineDesignJsonFieldReading;

    FString TextValue;

    if (!ReadString(
        Object,
        Field,
        ObjectPath,
        FSchema::MaxSocketNameLength,
        TextValue))
    {
        return false;
    }

    const FString FieldPath =
        MakeFieldPath(ObjectPath, Field);

    if (TextValue.IsEmpty() ||
        TextValue.Equals(
            TEXT("None"),
            ESearchCase::IgnoreCase))
    {
        return Reject(
            EStatus::InvalidFieldValue,
            TEXT("Socket name must not be empty or None."),
            FieldPath
        );
    }

    const FName Candidate(*TextValue);

    if (Candidate.IsNone())
    {
        return Reject(
            EStatus::InvalidFieldValue,
            TEXT("Socket name is invalid."),
            FieldPath
        );
    }

    OutValue = Candidate;

    return true;
}

// =====================================================
// CONNECTION TYPE READER
// =====================================================

bool FMachineDesignJsonFieldReader::ReadConnectionType(
    const FJsonObject& Object,
    const TCHAR* Field,
    const FString& ObjectPath,
    EConnectionType& OutValue
)
{
    using namespace MachineDesignJsonFieldReading;

    FString Token;

    if (!ReadString(
        Object,
        Field,
        ObjectPath,
        FSchema::MaxSocketNameLength,
        Token))
    {
        return false;
    }

    struct FTokenMapping
    {
        const TCHAR* Token;
        EConnectionType Type;
    };

    const FTokenMapping Mappings[] =
    {
        {
            FSchema::StructuralToken,
            EConnectionType::Structural
        },
        {
            FSchema::FixedToken,
            EConnectionType::Fixed
        },
        {
            FSchema::RevoluteToken,
            EConnectionType::Revolute
        },
        {
            FSchema::PrismaticToken,
            EConnectionType::Prismatic
        },
        {
            FSchema::BallSocketToken,
            EConnectionType::BallSocket
        },
        {
            FSchema::ElectricalToken,
            EConnectionType::Electrical
        },
        {
            FSchema::DataToken,
            EConnectionType::Data
        }
    };

    for (const FTokenMapping& Mapping : Mappings)
    {
        if (Token.Equals(
            Mapping.Token,
            ESearchCase::CaseSensitive))
        {
            OutValue = Mapping.Type;

            return true;
        }
    }

    return Reject(
        EStatus::InvalidFieldValue,
        TEXT("Unknown connection type token."),
        MakeFieldPath(ObjectPath, Field)
    );
}

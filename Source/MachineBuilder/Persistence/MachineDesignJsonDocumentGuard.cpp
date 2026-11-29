
#include "Persistence/MachineDesignJsonDocumentGuard.h"

#include "Persistence/MachineDesignJsonSchema.h"
#include "Containers/StringConv.h"

namespace MachineDesignJsonGuard
{
    using FSchema = FMachineDesignJsonSchema;
    using FResult = FMachineDesignPersistenceResult;
    using EStatus = EMachineDesignPersistenceStatus;

    class FScanner
    {
    public:

        explicit FScanner(const FString& InJson)
            : Json(InJson)
        {
        }

        FResult Scan()
        {
            // UTF-8 cannot be smaller than the number
            // of valid UTF-16 code units in this input.

            if (static_cast<int64>(Json.Len()) >
                FSchema::MaxJsonSizeBytes)
            {
                Reject(
                    EStatus::LimitExceeded,
                    TEXT("Maximum JSON size exceeded.")
                );

                return Error;
            }

            SkipWhitespace();

            if (AtEnd())
            {
                Reject(
                    EStatus::InvalidJson,
                    TEXT("JSON document is empty.")
                );

                return Error;
            }

            // Machine design documents require
            // an object at the root.

            if (Peek() != TEXT('{'))
            {
                Reject(
                    EStatus::InvalidFormat,
                    TEXT("JSON root must be an object.")
                );

                return Error;
            }

            if (!ReadValue(0))
            {
                return Error;
            }

            SkipWhitespace();

            if (!AtEnd())
            {
                Reject(
                    EStatus::InvalidJson,
                    TEXT("Unexpected data after root object.")
                );

                return Error;
            }

            // Count UTF-8 bytes after Unicode validation.

            const FTCHARToUTF8 Utf8(
                *Json,
                Json.Len()
            );

            const int64 SizeBytes =
                static_cast<int64>(Utf8.Length());

            if (SizeBytes > FSchema::MaxJsonSizeBytes)
            {
                Reject(
                    EStatus::LimitExceeded,
                    TEXT("Maximum UTF-8 JSON size exceeded.")
                );

                return Error;
            }

            const FMachineDesignValidationReport Report;

            return FResult::MakeSuccess(
                0,
                0,
                SizeBytes,
                Report
            );
        }

    private:

        const FString& Json;

        int32 Position = 0;

        FResult Error;

        // =============================================
        // SCANNER BASICS
        // =============================================

        bool AtEnd() const
        {
            return Position >= Json.Len();
        }

        TCHAR Peek() const
        {
            return AtEnd()
                ? TCHAR(0)
                : Json[Position];
        }

        bool Consume(TCHAR Expected)
        {
            if (AtEnd() || Peek() != Expected)
            {
                return false;
            }

            ++Position;

            return true;
        }

        void SkipWhitespace()
        {
            while (!AtEnd())
            {
                const TCHAR C = Peek();

                if (C != TEXT(' ') &&
                    C != TEXT('\t') &&
                    C != TEXT('\r') &&
                    C != TEXT('\n'))
                {
                    break;
                }

                ++Position;
            }
        }

        bool Reject(
            EStatus Status,
            const FString& Message
        )
        {
            if (Error.Status == EStatus::NotExecuted)
            {
                Error = FResult::MakeFailure(
                    Status,
                    FText::FromString(
                        FString::Printf(
                            TEXT("%s Character offset: %d."),
                            *Message,
                            Position
                        )
                    )
                );
            }

            return false;
        }

        bool SyntaxError(const FString& Message)
        {
            return Reject(
                EStatus::InvalidJson,
                Message
            );
        }

        static bool IsDigit(TCHAR C)
        {
            return C >= TEXT('0') &&
                   C <= TEXT('9');
        }

        static bool IsHighSurrogate(uint32 Code)
        {
            return Code >= 0xD800 &&
                   Code <= 0xDBFF;
        }

        static bool IsLowSurrogate(uint32 Code)
        {
            return Code >= 0xDC00 &&
                   Code <= 0xDFFF;
        }

        // =============================================
        // VALUE DISPATCH
        // =============================================

        bool ReadValue(int32 Depth)
        {
            SkipWhitespace();

            if (AtEnd())
            {
                return SyntaxError(
                    TEXT("Expected JSON value.")
                );
            }

            const TCHAR C = Peek();

            if (C == TEXT('{') || C == TEXT('['))
            {
                if (Depth >= FSchema::MaxJsonNestingDepth)
                {
                    return Reject(
                        EStatus::LimitExceeded,
                        TEXT("Maximum JSON nesting depth exceeded.")
                    );
                }

                return C == TEXT('{')
                    ? ReadObject(Depth + 1)
                    : ReadArray(Depth + 1);
            }

            switch (C)
            {
                case TEXT('"'):
                    return ReadString(nullptr);

                case TEXT('t'):
                    return ReadLiteral(TEXT("true"));

                case TEXT('f'):
                    return ReadLiteral(TEXT("false"));

                case TEXT('n'):
                    return ReadLiteral(TEXT("null"));

                default:
                    if (C == TEXT('-') || IsDigit(C))
                    {
                        return ReadNumber();
                    }

                    return SyntaxError(
                        TEXT("Unexpected JSON value.")
                    );
            }
        }

        // =============================================
        // OBJECT VALIDATION
        // =============================================

        bool ReadObject(int32 Depth)
        {
            ++Position;

            SkipWhitespace();

            if (Consume(TEXT('}')))
            {
                return true;
            }

            // A separate key set is used for every
            // object. Identical keys in different
            // objects are allowed.
            //
            // Case-insensitive collisions are also
            // rejected to avoid ambiguous lookup in
            // Unreal string-keyed containers.

            TSet<FString> Keys;

            while (!AtEnd())
            {
                FString Key;

                if (!ReadString(&Key))
                {
                    return false;
                }

                const FString LookupKey = Key.ToLower();

                if (Keys.Contains(LookupKey))
                {
                    return Reject(
                        EStatus::DuplicateField,
                        TEXT("Duplicate or conflicting JSON field.")
                    );
                }

                Keys.Add(LookupKey);

                SkipWhitespace();

                if (!Consume(TEXT(':')))
                {
                    return SyntaxError(
                        TEXT("Expected colon after object key.")
                    );
                }

                if (!ReadValue(Depth))
                {
                    return false;
                }

                SkipWhitespace();

                if (Consume(TEXT('}')))
                {
                    return true;
                }

                if (!Consume(TEXT(',')))
                {
                    return SyntaxError(
                        TEXT("Expected comma or object end.")
                    );
                }

                SkipWhitespace();
            }

            return SyntaxError(
                TEXT("Unterminated JSON object.")
            );
        }

        // =============================================
        // ARRAY VALIDATION
        // =============================================

        bool ReadArray(int32 Depth)
        {
            ++Position;

            SkipWhitespace();

            if (Consume(TEXT(']')))
            {
                return true;
            }

            while (!AtEnd())
            {
                if (!ReadValue(Depth))
                {
                    return false;
                }

                SkipWhitespace();

                if (Consume(TEXT(']')))
                {
                    return true;
                }

                if (!Consume(TEXT(',')))
                {
                    return SyntaxError(
                        TEXT("Expected comma or array end.")
                    );
                }

                SkipWhitespace();
            }

            return SyntaxError(
                TEXT("Unterminated JSON array.")
            );
        }

        // =============================================
        // LITERAL VALIDATION
        // =============================================

        bool ReadLiteral(const TCHAR* Literal)
        {
            while (*Literal != TCHAR(0))
            {
                if (!Consume(*Literal))
                {
                    return SyntaxError(
                        TEXT("Invalid JSON literal.")
                    );
                }

                ++Literal;
            }

            return true;
        }

        // =============================================
        // NUMBER SYNTAX VALIDATION
        // =============================================

        bool ReadNumber()
        {
            Consume(TEXT('-'));

            if (Consume(TEXT('0')))
            {
                if (IsDigit(Peek()))
                {
                    return SyntaxError(
                        TEXT("Leading zero in JSON number.")
                    );
                }
            }
            else
            {
                if (Peek() < TEXT('1') ||
                    Peek() > TEXT('9'))
                {
                    return SyntaxError(
                        TEXT("Invalid JSON number.")
                    );
                }

                while (IsDigit(Peek()))
                {
                    ++Position;
                }
            }

            if (Consume(TEXT('.')))
            {
                if (!IsDigit(Peek()))
                {
                    return SyntaxError(
                        TEXT("Expected fractional digits.")
                    );
                }

                while (IsDigit(Peek()))
                {
                    ++Position;
                }
            }

            if (Peek() == TEXT('e') ||
                Peek() == TEXT('E'))
            {
                ++Position;

                if (Peek() == TEXT('+') ||
                    Peek() == TEXT('-'))
                {
                    ++Position;
                }

                if (!IsDigit(Peek()))
                {
                    return SyntaxError(
                        TEXT("Expected exponent digits.")
                    );
                }

                while (IsDigit(Peek()))
                {
                    ++Position;
                }
            }

            return true;
        }

        // =============================================
        // UNICODE HELPERS
        // =============================================

        static int32 HexDigit(TCHAR C)
        {
            if (C >= TEXT('0') && C <= TEXT('9'))
            {
                return C - TEXT('0');
            }

            if (C >= TEXT('a') && C <= TEXT('f'))
            {
                return 10 + C - TEXT('a');
            }

            if (C >= TEXT('A') && C <= TEXT('F'))
            {
                return 10 + C - TEXT('A');
            }

            return INDEX_NONE;
        }

        bool ReadHex4(uint32& OutCode)
        {
            OutCode = 0;

            for (int32 Index = 0; Index < 4; ++Index)
            {
                if (AtEnd())
                {
                    return SyntaxError(
                        TEXT("Incomplete Unicode escape.")
                    );
                }

                const int32 Digit =
                    HexDigit(Peek());

                if (Digit == INDEX_NONE)
                {
                    return SyntaxError(
                        TEXT("Invalid Unicode escape.")
                    );
                }

                OutCode =
                    (OutCode << 4) |
                    static_cast<uint32>(Digit);

                ++Position;
            }

            return true;
        }

        static void AppendCodePoint(
            FString* Output,
            uint32 Code
        )
        {
            if (Output == nullptr)
            {
                return;
            }

            if constexpr (sizeof(TCHAR) == 2)
            {
                if (Code > 0xFFFF)
                {
                    Code -= 0x10000;

                    Output->AppendChar(
                        static_cast<TCHAR>(
                            0xD800 + (Code >> 10)
                        )
                    );

                    Output->AppendChar(
                        static_cast<TCHAR>(
                            0xDC00 + (Code & 0x3FF)
                        )
                    );

                    return;
                }
            }

            Output->AppendChar(
                static_cast<TCHAR>(Code)
            );
        }

        bool ReadUnicodeEscape(FString* Output)
        {
            uint32 Code = 0;

            if (!ReadHex4(Code))
            {
                return false;
            }

            if (Code == 0)
            {
                return SyntaxError(
                    TEXT("Embedded null character is not allowed.")
                );
            }

            if (IsHighSurrogate(Code))
            {
                if (!Consume(TEXT('\\')) ||
                    !Consume(TEXT('u')))
                {
                    return SyntaxError(
                        TEXT("Expected low Unicode surrogate.")
                    );
                }

                uint32 Low = 0;

                if (!ReadHex4(Low))
                {
                    return false;
                }

                if (!IsLowSurrogate(Low))
                {
                    return SyntaxError(
                        TEXT("Invalid low Unicode surrogate.")
                    );
                }

                Code = 0x10000 +
                    ((Code - 0xD800) << 10) +
                    (Low - 0xDC00);
            }
            else if (IsLowSurrogate(Code))
            {
                return SyntaxError(
                    TEXT("Unexpected low Unicode surrogate.")
                );
            }

            AppendCodePoint(Output, Code);

            return true;
        }

        // =============================================
        // STRING ESCAPES
        // =============================================

        bool ReadEscape(FString* Output)
        {
            if (AtEnd())
            {
                return SyntaxError(
                    TEXT("Incomplete string escape.")
                );
            }

            const TCHAR Escape = Json[Position++];

            uint32 Code = 0;

            switch (Escape)
            {
                case TEXT('"'):
                    Code = TEXT('"');
                    break;

                case TEXT('\\'):
                    Code = TEXT('\\');
                    break;

                case TEXT('/'):
                    Code = TEXT('/');
                    break;

                case TEXT('b'):
                    Code = TEXT('\b');
                    break;

                case TEXT('f'):
                    Code = TEXT('\f');
                    break;

                case TEXT('n'):
                    Code = TEXT('\n');
                    break;

                case TEXT('r'):
                    Code = TEXT('\r');
                    break;

                case TEXT('t'):
                    Code = TEXT('\t');
                    break;

                case TEXT('u'):
                    return ReadUnicodeEscape(Output);

                default:
                    return SyntaxError(
                        TEXT("Unsupported JSON string escape.")
                    );
            }

            AppendCodePoint(Output, Code);

            return true;
        }

        // =============================================
        // STRING VALIDATION
        // =============================================

        bool ReadString(FString* Output)
        {
            if (!Consume(TEXT('"')))
            {
                return SyntaxError(
                    TEXT("Expected JSON string.")
                );
            }

            if (Output != nullptr)
            {
                Output->Reset();
            }

            while (!AtEnd())
            {
                const TCHAR C = Json[Position++];

                if (C == TEXT('"'))
                {
                    return true;
                }

                if (C == TEXT('\\'))
                {
                    if (!ReadEscape(Output))
                    {
                        return false;
                    }

                    continue;
                }

                uint32 Code =
                    static_cast<uint32>(C);

                if (Code < 0x20)
                {
                    return SyntaxError(
                        TEXT("Unescaped control character in string.")
                    );
                }

                if constexpr (sizeof(TCHAR) == 2)
                {
                    if (IsHighSurrogate(Code))
                    {
                        if (AtEnd())
                        {
                            return SyntaxError(
                                TEXT("Incomplete Unicode surrogate pair.")
                            );
                        }

                        const uint32 Low =
                            static_cast<uint32>(
                                Json[Position]
                            );

                        if (!IsLowSurrogate(Low))
                        {
                            return SyntaxError(
                                TEXT("Invalid Unicode surrogate pair.")
                            );
                        }

                        ++Position;

                        Code = 0x10000 +
                            ((Code - 0xD800) << 10) +
                            (Low - 0xDC00);
                    }
                    else if (IsLowSurrogate(Code))
                    {
                        return SyntaxError(
                            TEXT("Unexpected low Unicode surrogate.")
                        );
                    }
                }
                else
                {
                    if (Code > 0x10FFFF ||
                        IsHighSurrogate(Code) ||
                        IsLowSurrogate(Code))
                    {
                        return SyntaxError(
                            TEXT("Invalid Unicode code point.")
                        );
                    }
                }

                AppendCodePoint(Output, Code);
            }

            return SyntaxError(
                TEXT("Unterminated JSON string.")
            );
        }
    };
}

// =====================================================
// PUBLIC DOCUMENT GUARD API
// =====================================================

FMachineDesignPersistenceResult
FMachineDesignJsonDocumentGuard::Validate(
    const FString& Json
)
{
    MachineDesignJsonGuard::FScanner Scanner(Json);

    return Scanner.Scan();
}

#include "Persistence/MachineDesignUtf8Codec.h"

#include "Persistence/MachineDesignJsonSchema.h"

#include "Containers/StringConv.h"

namespace MachineDesignUtf8CodecPrivate
{
    using FResult = FMachineDesignPersistenceResult;
    using EStatus = EMachineDesignPersistenceStatus;
    using FSchema = FMachineDesignJsonSchema;

    static bool IsContinuationByte(uint8 Byte)
    {
        return (Byte & 0xC0u) == 0x80u;
    }

    static bool IsHighSurrogate(uint32 CodePoint)
    {
        return
            CodePoint >= 0xD800u &&
            CodePoint <= 0xDBFFu;
    }

    static bool IsLowSurrogate(uint32 CodePoint)
    {
        return
            CodePoint >= 0xDC00u &&
            CodePoint <= 0xDFFFu;
    }

    static bool IsSurrogate(uint32 CodePoint)
    {
        return
            CodePoint >= 0xD800u &&
            CodePoint <= 0xDFFFu;
    }

    static bool HasUtf8Bom(
        const uint8* Data,
        int32 Length)
    {
        return
            Length >= 3 &&
            Data[0] == 0xEFu &&
            Data[1] == 0xBBu &&
            Data[2] == 0xBFu;
    }

    static bool HasUnsupportedBom(
        const uint8* Data,
        int32 Length)
    {
        // UTF-32 LE and UTF-32 BE.

        if (Length >= 4)
        {
            if (
                (
                    Data[0] == 0xFFu &&
                    Data[1] == 0xFEu &&
                    Data[2] == 0x00u &&
                    Data[3] == 0x00u
                ) ||
                (
                    Data[0] == 0x00u &&
                    Data[1] == 0x00u &&
                    Data[2] == 0xFEu &&
                    Data[3] == 0xFFu
                ))
            {
                return true;
            }
        }

        // UTF-16 LE and UTF-16 BE.

        if (Length >= 2)
        {
            if (
                (
                    Data[0] == 0xFFu &&
                    Data[1] == 0xFEu
                ) ||
                (
                    Data[0] == 0xFEu &&
                    Data[1] == 0xFFu
                ))
            {
                return true;
            }
        }

        return false;
    }

    static FResult Fail(
        EStatus Status,
        const FString& Message)
    {
        return FResult::MakeFailure(
            Status,
            FText::FromString(Message)
        );
    }

    static FResult EncodingFailure(
        const FString& Message,
        int32 Offset,
        const TCHAR* OffsetType)
    {
        return Fail(
            EStatus::InvalidEncoding,
            FString::Printf(
                TEXT("%s (%s offset: %d)."),
                *Message,
                OffsetType,
                Offset
            )
        );
    }

    static FResult SizeFailure()
    {
        return Fail(
            EStatus::LimitExceeded,
            FString::Printf(
                TEXT("UTF-8 document exceeds the maximum size of %lld bytes."),
                static_cast<long long>(
                    FSchema::MaxJsonSizeBytes
                )
            )
        );
    }

    static FResult Success(int64 JsonSizeBytes)
    {
        FResult Result;

        Result.Status = EStatus::Success;

        Result.Message = FText::FromString(
            TEXT("UTF-8 conversion completed successfully.")
        );

        Result.JsonSizeBytes = JsonSizeBytes;

        return Result;
    }
}

// =========================================================
// STRICT UTF-8 BYTE VALIDATION
// =========================================================

bool FMachineDesignUtf8Codec::ValidateUtf8(
    const uint8* Data,
    int32 Length,
    int32& OutErrorOffset,
    FString& OutError)
{
    using namespace MachineDesignUtf8CodecPrivate;

    OutErrorOffset = INDEX_NONE;
    OutError.Reset();

    auto Reject = [&](
        int32 Offset,
        const TCHAR* Message)
    {
        OutErrorOffset = Offset;
        OutError = Message;

        return false;
    };

    if (Length < 0 ||
        (Length > 0 && Data == nullptr))
    {
        return Reject(
            0,
            TEXT("Invalid UTF-8 input buffer")
        );
    }

    int32 Index = 0;

    while (Index < Length)
    {
        const uint8 First = Data[Index];

        // ---------------------------------------------
        // ASCII: U+0001 through U+007F
        // ---------------------------------------------

        if (First <= 0x7Fu)
        {
            if (First == 0x00u)
            {
                return Reject(
                    Index,
                    TEXT("Embedded NUL character")
                );
            }

            ++Index;

            continue;
        }

        // ---------------------------------------------
        // MULTIBYTE SEQUENCE HEADER
        // ---------------------------------------------

        int32 SequenceLength = 0;

        uint32 CodePoint = 0;

        uint32 MinimumCodePoint = 0;

        if (First >= 0xC2u &&
            First <= 0xDFu)
        {
            SequenceLength = 2;
            CodePoint = First & 0x1Fu;
            MinimumCodePoint = 0x80u;
        }
        else if (
            First >= 0xE0u &&
            First <= 0xEFu)
        {
            SequenceLength = 3;
            CodePoint = First & 0x0Fu;
            MinimumCodePoint = 0x800u;
        }
        else if (
            First >= 0xF0u &&
            First <= 0xF4u)
        {
            SequenceLength = 4;
            CodePoint = First & 0x07u;
            MinimumCodePoint = 0x10000u;
        }
        else
        {
            return Reject(
                Index,
                TEXT("Invalid UTF-8 leading byte")
            );
        }

        // ---------------------------------------------
        // TRUNCATED SEQUENCE
        // ---------------------------------------------

        if (SequenceLength > Length - Index)
        {
            return Reject(
                Index,
                TEXT("Truncated UTF-8 sequence")
            );
        }

        // ---------------------------------------------
        // CONTINUATION BYTES
        // ---------------------------------------------

        for (int32 Offset = 1;
             Offset < SequenceLength;
             ++Offset)
        {
            const uint8 Byte =
                Data[Index + Offset];

            if (!IsContinuationByte(Byte))
            {
                return Reject(
                    Index + Offset,
                    TEXT("Invalid UTF-8 continuation byte")
                );
            }

            CodePoint =
                (CodePoint << 6u) |
                (Byte & 0x3Fu);
        }

        // ---------------------------------------------
        // UNICODE SCALAR VALIDATION
        // ---------------------------------------------

        if (CodePoint < MinimumCodePoint)
        {
            return Reject(
                Index,
                TEXT("Overlong UTF-8 encoding")
            );
        }

        if (IsSurrogate(CodePoint))
        {
            return Reject(
                Index,
                TEXT("UTF-8 encodes a surrogate code point")
            );
        }

        if (CodePoint > 0x10FFFFu)
        {
            return Reject(
                Index,
                TEXT("Unicode code point exceeds U+10FFFF")
            );
        }

        Index += SequenceLength;
    }

    return true;
}

// =========================================================
// UNREAL STRING VALIDATION
// =========================================================

bool FMachineDesignUtf8Codec::ValidateUnicodeString(
    const FString& Text,
    int64& OutUtf8Size,
    int32& OutErrorOffset,
    FString& OutError)
{
    using namespace MachineDesignUtf8CodecPrivate;

    OutUtf8Size = 0;
    OutErrorOffset = INDEX_NONE;
    OutError.Reset();

    auto Reject = [&](
        int32 Offset,
        const TCHAR* Message)
    {
        OutErrorOffset = Offset;
        OutError = Message;

        return false;
    };

    static_assert(
        sizeof(TCHAR) == 2 || sizeof(TCHAR) == 4,
        "Unsupported TCHAR representation."
    );

    const int32 Length = Text.Len();

    int32 Index = 0;

    while (Index < Length)
    {
        const int32 StartIndex = Index;

        uint32 CodePoint =
            static_cast<uint32>(Text[Index]);

        ++Index;

        // ---------------------------------------------
        // UTF-16 SURROGATE PAIRS
        // ---------------------------------------------

        if constexpr (sizeof(TCHAR) == 2)
        {
            if (IsHighSurrogate(CodePoint))
            {
                if (Index >= Length)
                {
                    return Reject(
                        StartIndex,
                        TEXT("Unpaired high surrogate")
                    );
                }

                const uint32 Low =
                    static_cast<uint32>(Text[Index]);

                if (!IsLowSurrogate(Low))
                {
                    return Reject(
                        StartIndex,
                        TEXT("Invalid UTF-16 surrogate pair")
                    );
                }

                CodePoint =
                    0x10000u +
                    ((CodePoint - 0xD800u) << 10u) +
                    (Low - 0xDC00u);

                ++Index;
            }
            else if (IsLowSurrogate(CodePoint))
            {
                return Reject(
                    StartIndex,
                    TEXT("Unpaired low surrogate")
                );
            }
        }

        // ---------------------------------------------
        // UNICODE SCALAR VALIDATION
        // ---------------------------------------------

        if (CodePoint == 0x00u)
        {
            return Reject(
                StartIndex,
                TEXT("Embedded NUL character")
            );
        }

        if (IsSurrogate(CodePoint))
        {
            return Reject(
                StartIndex,
                TEXT("Invalid surrogate code point")
            );
        }

        if (CodePoint > 0x10FFFFu)
        {
            return Reject(
                StartIndex,
                TEXT("Unicode code point exceeds U+10FFFF")
            );
        }

        // A leading BOM is not part of canonical
        // machine design JSON output.

        if (StartIndex == 0 &&
            CodePoint == 0xFEFFu)
        {
            return Reject(
                StartIndex,
                TEXT("Input text must not contain a leading BOM")
            );
        }

        // ---------------------------------------------
        // EXACT UTF-8 SIZE CALCULATION
        // ---------------------------------------------

        if (CodePoint <= 0x7Fu)
        {
            OutUtf8Size += 1;
        }
        else if (CodePoint <= 0x7FFu)
        {
            OutUtf8Size += 2;
        }
        else if (CodePoint <= 0xFFFFu)
        {
            OutUtf8Size += 3;
        }
        else
        {
            OutUtf8Size += 4;
        }
    }

    return true;
}

// =========================================================
// PUBLIC UTF-8 ENCODING API
// =========================================================

FMachineDesignPersistenceResult
FMachineDesignUtf8Codec::Encode(
    const FString& Text,
    TArray<uint8>& OutBytes)
{
    using namespace MachineDesignUtf8CodecPrivate;

    // Every valid Unicode scalar requires at least
    // one UTF-8 byte per TCHAR code unit.

    if (static_cast<int64>(Text.Len()) >
        FSchema::MaxJsonSizeBytes)
    {
        return SizeFailure();
    }

    int64 ExpectedSize = 0;

    int32 ErrorOffset = INDEX_NONE;

    FString Error;

    if (!ValidateUnicodeString(
            Text,
            ExpectedSize,
            ErrorOffset,
            Error))
    {
        return EncodingFailure(
            Error,
            ErrorOffset,
            TEXT("TCHAR")
        );
    }

    if (ExpectedSize > FSchema::MaxJsonSizeBytes)
    {
        return SizeFailure();
    }

    TArray<uint8> Candidate;

    // Empty text is valid at the encoding layer.
    // JSON syntax validation belongs to Document Guard.

    if (Text.IsEmpty())
    {
        OutBytes = MoveTemp(Candidate);

        return Success(0);
    }

    // Explicit length prevents NUL-terminated
    // conversion from truncating source data.

    const FTCHARToUTF8 Converted(
        *Text,
        Text.Len()
    );

    const int32 ActualSize =
        Converted.Length();

    if (static_cast<int64>(ActualSize) !=
        ExpectedSize)
    {
        return Fail(
            EStatus::InvalidEncoding,
            TEXT("UTF-8 conversion produced an unexpected byte count.")
        );
    }

    Candidate.Append(
        reinterpret_cast<const uint8*>(
            Converted.Get()
        ),
        ActualSize
    );

    // Verify the actual encoded output.

    if (!ValidateUtf8(
            Candidate.GetData(),
            Candidate.Num(),
            ErrorOffset,
            Error))
    {
        return EncodingFailure(
            Error,
            ErrorOffset,
            TEXT("byte")
        );
    }

    // No BOM or terminating NUL is included.

    OutBytes = MoveTemp(Candidate);

    return Success(ActualSize);
}

// =========================================================
// PUBLIC UTF-8 DECODING API
// =========================================================

FMachineDesignPersistenceResult
FMachineDesignUtf8Codec::Decode(
    const TArray<uint8>& Bytes,
    FString& OutText)
{
    using namespace MachineDesignUtf8CodecPrivate;

    const int32 Length = Bytes.Num();

    // Limit applies to the entire input buffer,
    // including an optional BOM.

    if (static_cast<int64>(Length) >
        FSchema::MaxJsonSizeBytes)
    {
        return SizeFailure();
    }

    if (Length == 0)
    {
        OutText.Reset();

        return Success(0);
    }

    const uint8* Data = Bytes.GetData();

    // ---------------------------------------------
    // BYTE ORDER MARK
    // ---------------------------------------------

    if (HasUnsupportedBom(Data, Length))
    {
        return Fail(
            EStatus::InvalidEncoding,
            TEXT("Only UTF-8 documents are supported.")
        );
    }

    const int32 BomSize =
        HasUtf8Bom(Data, Length) ? 3 : 0;

    const int32 PayloadLength =
        Length - BomSize;

    const uint8* Payload =
        Data + BomSize;

    // A second leading BOM is not supported.

    if (HasUtf8Bom(Payload, PayloadLength))
    {
        return EncodingFailure(
            TEXT("Repeated UTF-8 BOM"),
            BomSize,
            TEXT("byte")
        );
    }

    // ---------------------------------------------
    // STRICT VALIDATION BEFORE CONVERSION
    // ---------------------------------------------

    int32 ErrorOffset = INDEX_NONE;

    FString Error;

    if (!ValidateUtf8(
            Payload,
            PayloadLength,
            ErrorOffset,
            Error))
    {
        return EncodingFailure(
            Error,
            ErrorOffset + BomSize,
            TEXT("byte")
        );
    }

    // ---------------------------------------------
    // EMPTY PAYLOAD
    // ---------------------------------------------

    if (PayloadLength == 0)
    {
        OutText.Reset();

        return Success(0);
    }

    // ---------------------------------------------
    // UNREAL STRING CONVERSION
    // ---------------------------------------------

    const FUTF8ToTCHAR Converted(
        reinterpret_cast<const ANSICHAR*>(
            Payload
        ),
        PayloadLength
    );

    FString Candidate(
        Converted.Length(),
        Converted.Get()
    );

    // ---------------------------------------------
    // VERIFY CONVERSION
    // ---------------------------------------------

    int64 ExpectedSize = 0;

    if (!ValidateUnicodeString(
            Candidate,
            ExpectedSize,
            ErrorOffset,
            Error))
    {
        return EncodingFailure(
            Error,
            ErrorOffset,
            TEXT("TCHAR")
        );
    }

    if (ExpectedSize !=
        static_cast<int64>(PayloadLength))
    {
        return Fail(
            EStatus::InvalidEncoding,
            TEXT("Decoded Unicode does not match the UTF-8 payload size.")
        );
    }

    // Round-trip verification prevents silent
    // replacement or modification during conversion.

    const FTCHARToUTF8 Verification(
        *Candidate,
        Candidate.Len()
    );

    if (Verification.Length() != PayloadLength ||
        FMemory::Memcmp(
            Verification.Get(),
            Payload,
            PayloadLength
        ) != 0)
    {
        return Fail(
            EStatus::InvalidEncoding,
            TEXT("UTF-8 round-trip verification failed.")
        );
    }

    // ---------------------------------------------
    // ATOMIC OUTPUT PUBLICATION
    // ---------------------------------------------

    OutText = MoveTemp(Candidate);

    // Report JSON payload bytes, excluding BOM.

    return Success(PayloadLength);
}
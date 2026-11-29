#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Persistence/MachineDesignUtf8Codec.h"
#include "Persistence/MachineDesignJsonSchema.h"
#include "Persistence/MachineDesignPersistenceTypes.h"

namespace MachineDesignUtf8CodecTests
{
    using FCodec = FMachineDesignUtf8Codec;
    using FResult = FMachineDesignPersistenceResult;
    using FSchema = FMachineDesignJsonSchema;
    using EStatus = EMachineDesignPersistenceStatus;

    // =================================================
    // SUCCESS VERIFICATION
    // =================================================

    static void CheckSuccess(
        FAutomationTestBase& Test,
        const FResult& Result,
        int64 ExpectedSize)
    {
        Test.TestTrue(
            TEXT("Conversion succeeds"),
            Result.IsSuccess()
        );

        Test.TestTrue(
            TEXT("Expected Success status"),
            Result.Status == EStatus::Success
        );

        Test.TestEqual(
            TEXT("Expected UTF-8 payload size"),
            Result.JsonSizeBytes,
            ExpectedSize
        );

        Test.TestFalse(
            TEXT("Conversion has no warnings"),
            Result.HasWarnings()
        );
    }

    // =================================================
    // FAILURE VERIFICATION
    // =================================================

    static void CheckFailure(
        FAutomationTestBase& Test,
        const FResult& Result,
        EStatus ExpectedStatus)
    {
        Test.TestFalse(
            TEXT("Conversion fails"),
            Result.IsSuccess()
        );

        Test.TestTrue(
            TEXT("Expected failure status"),
            Result.Status == ExpectedStatus
        );

        Test.TestFalse(
            TEXT("Diagnostic message is provided"),
            Result.Message.IsEmpty()
        );

        Test.TestEqual(
            TEXT("No successful byte count is published"),
            Result.JsonSizeBytes,
            int64(0)
        );
    }

    // =================================================
    // ENCODING HELPERS
    // =================================================

    static void ExpectEncoded(
        FAutomationTestBase& Test,
        const FString& Text,
        const TArray<uint8>& Expected)
    {
        TArray<uint8> Output =
        {
            0xDE, 0xAD, 0xBE, 0xEF
        };

        const FResult Result =
            FCodec::Encode(Text, Output);

        CheckSuccess(
            Test,
            Result,
            static_cast<int64>(Expected.Num())
        );

        Test.TestEqual(
            TEXT("Exact encoded byte count"),
            Output.Num(),
            Expected.Num()
        );

        Test.TestTrue(
            TEXT("Exact expected UTF-8 bytes"),
            Output == Expected
        );
    }

    static void ExpectEncodeFailure(
        FAutomationTestBase& Test,
        const FString& Text,
        EStatus ExpectedStatus =
            EStatus::InvalidEncoding)
    {
        const TArray<uint8> Original =
        {
            0xDE, 0xAD, 0xBE, 0xEF
        };

        TArray<uint8> Output = Original;

        const FResult Result =
            FCodec::Encode(Text, Output);

        CheckFailure(
            Test,
            Result,
            ExpectedStatus
        );

        Test.TestTrue(
            TEXT("Previous byte buffer remains unchanged"),
            Output == Original
        );
    }

    // =================================================
    // DECODING HELPERS
    // =================================================

    static void ExpectDecoded(
        FAutomationTestBase& Test,
        const TArray<uint8>& Bytes,
        const FString& Expected,
        int64 ExpectedPayloadSize = -1)
    {
        FString Output =
            TEXT("Previous output");

        const FResult Result =
            FCodec::Decode(Bytes, Output);

        const int64 ExpectedSize =
            ExpectedPayloadSize >= 0
                ? ExpectedPayloadSize
                : static_cast<int64>(Bytes.Num());

        CheckSuccess(
            Test,
            Result,
            ExpectedSize
        );

        Test.TestTrue(
            TEXT("Exact Unicode text is restored"),
            Output.Equals(
                Expected,
                ESearchCase::CaseSensitive
            )
        );
    }

    static void ExpectDecodeFailure(
        FAutomationTestBase& Test,
        const TArray<uint8>& Bytes,
        EStatus ExpectedStatus =
            EStatus::InvalidEncoding)
    {
        const FString Original =
            TEXT("Previous valid output");

        FString Output = Original;

        const FResult Result =
            FCodec::Decode(Bytes, Output);

        CheckFailure(
            Test,
            Result,
            ExpectedStatus
        );

        Test.TestTrue(
            TEXT("Previous string remains unchanged"),
            Output.Equals(
                Original,
                ESearchCase::CaseSensitive
            )
        );
    }

    static FString MakeEmbeddedNullString()
    {
        FString Value = TEXT("AB");

        Value.GetCharArray().Insert(
            TCHAR(0),
            1
        );

        return Value;
    }
}

#define MB_UTF8_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachineUtf8##TestName##Test, \
        "MachineBuilder.Persistence.Utf8." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachineUtf8##TestName##Test::RunTest( \
        const FString& Parameters \
    )

// =========================================================
// 01 - ENCODE ASCII
// =========================================================

MB_UTF8_TEST(EncodeAscii)
{
    using namespace MachineDesignUtf8CodecTests;

    ExpectEncoded(
        *this,
        TEXT("Hello"),
        {
            0x48, 0x65, 0x6C, 0x6C, 0x6F
        }
    );

    ExpectEncoded(
        *this,
        TEXT("{}\n\t"),
        {
            0x7B, 0x7D, 0x0A, 0x09
        }
    );

    return true;
}

// =========================================================
// 02 - DECODE ASCII
// =========================================================

MB_UTF8_TEST(DecodeAscii)
{
    using namespace MachineDesignUtf8CodecTests;

    ExpectDecoded(
        *this,
        {
            0x48, 0x65, 0x6C, 0x6C, 0x6F
        },
        TEXT("Hello")
    );

    ExpectDecoded(
        *this,
        {
            0x7B, 0x7D, 0x0D, 0x0A
        },
        TEXT("{}\r\n")
    );

    return true;
}

// =========================================================
// 03 - ENCODE POLISH CHARACTERS
// =========================================================

MB_UTF8_TEST(EncodePolishCharacters)
{
    using namespace MachineDesignUtf8CodecTests;

    ExpectEncoded(
        *this,
        TEXT("\u0105\u0119\u0142\u017C\u00F3"),
        {
            0xC4, 0x85,
            0xC4, 0x99,
            0xC5, 0x82,
            0xC5, 0xBC,
            0xC3, 0xB3
        }
    );

    ExpectEncoded(
        *this,
        TEXT("\u0141\u00F3d\u017A"),
        {
            0xC5, 0x81,
            0xC3, 0xB3,
            0x64,
            0xC5, 0xBA
        }
    );

    return true;
}

// =========================================================
// 04 - DECODE POLISH CHARACTERS
// =========================================================

MB_UTF8_TEST(DecodePolishCharacters)
{
    using namespace MachineDesignUtf8CodecTests;

    ExpectDecoded(
        *this,
        {
            0xC4, 0x85,
            0xC4, 0x99,
            0xC5, 0x82,
            0xC5, 0xBC,
            0xC3, 0xB3
        },
        TEXT("\u0105\u0119\u0142\u017C\u00F3")
    );

    return true;
}

// =========================================================
// 05 - ENCODE JAPANESE CHARACTERS
// =========================================================

MB_UTF8_TEST(EncodeJapaneseCharacters)
{
    using namespace MachineDesignUtf8CodecTests;

    ExpectEncoded(
        *this,
        TEXT("\u65E5\u672C\u8A9E"),
        {
            0xE6, 0x97, 0xA5,
            0xE6, 0x9C, 0xAC,
            0xE8, 0xAA, 0x9E
        }
    );

    return true;
}

// =========================================================
// 06 - DECODE JAPANESE CHARACTERS
// =========================================================

MB_UTF8_TEST(DecodeJapaneseCharacters)
{
    using namespace MachineDesignUtf8CodecTests;

    ExpectDecoded(
        *this,
        {
            0xE6, 0x97, 0xA5,
            0xE6, 0x9C, 0xAC,
            0xE8, 0xAA, 0x9E
        },
        TEXT("\u65E5\u672C\u8A9E")
    );

    return true;
}

// =========================================================
// 07 - ENCODE SUPPLEMENTARY UNICODE
// =========================================================

MB_UTF8_TEST(EncodeSupplementaryUnicode)
{
    using namespace MachineDesignUtf8CodecTests;

    ExpectEncoded(
        *this,
        TEXT("\U0001F680"),
        {
            0xF0, 0x9F, 0x9A, 0x80
        }
    );

    ExpectEncoded(
        *this,
        TEXT("\U0001F600"),
        {
            0xF0, 0x9F, 0x98, 0x80
        }
    );

    ExpectEncoded(
        *this,
        TEXT("\U00010000"),
        {
            0xF0, 0x90, 0x80, 0x80
        }
    );

    return true;
}

// =========================================================
// 08 - DECODE SUPPLEMENTARY UNICODE
// =========================================================

MB_UTF8_TEST(DecodeSupplementaryUnicode)
{
    using namespace MachineDesignUtf8CodecTests;

    ExpectDecoded(
        *this,
        {
            0xF0, 0x9F, 0x9A, 0x80
        },
        TEXT("\U0001F680")
    );

    ExpectDecoded(
        *this,
        {
            0xF0, 0x90, 0x80, 0x80
        },
        TEXT("\U00010000")
    );

    return true;
}

// =========================================================
// 09 - COMPLETE UNICODE ROUND-TRIP
// =========================================================

MB_UTF8_TEST(UnicodeRoundTrip)
{
    using namespace MachineDesignUtf8CodecTests;

    const FString Original =
        TEXT("Machine Builder\n")
        TEXT("Za\u017C\u00F3\u0142\u0107 ")
        TEXT("g\u0119\u015Bl\u0105 ja\u017A\u0144\n")
        TEXT("\u65E5\u672C\u8A9E\n")
        TEXT("\U0001F680\U0001F600\n")
        TEXT("Quotes: \"Test\"\n")
        TEXT("C:\\Machines\\Test\tEnd");

    TArray<uint8> Bytes;

    const FResult EncodeResult =
        FCodec::Encode(Original, Bytes);

    if (!TestTrue(
        TEXT("Original text can be encoded"),
        EncodeResult.IsSuccess()))
    {
        AddError(
            EncodeResult.Message.ToString()
        );

        return false;
    }

    FString Restored;

    const FResult DecodeResult =
        FCodec::Decode(Bytes, Restored);

    if (!TestTrue(
        TEXT("Encoded text can be decoded"),
        DecodeResult.IsSuccess()))
    {
        AddError(
            DecodeResult.Message.ToString()
        );

        return false;
    }

    TestTrue(
        TEXT("Complete Unicode text is preserved"),
        Restored.Equals(
            Original,
            ESearchCase::CaseSensitive
        )
    );

    TestEqual(
        TEXT("Both conversions report the same byte count"),
        EncodeResult.JsonSizeBytes,
        DecodeResult.JsonSizeBytes
    );

    TArray<uint8> Reserialized;

    const FResult ReserializeResult =
        FCodec::Encode(
            Restored,
            Reserialized
        );

    TestTrue(
        TEXT("Restored text can be encoded again"),
        ReserializeResult.IsSuccess()
    );

    TestTrue(
        TEXT("Repeated encoding produces identical bytes"),
        Reserialized == Bytes
    );

    return true;
}

// =========================================================
// 10 - ENCODE WITHOUT BOM
// =========================================================

MB_UTF8_TEST(EncodeWithoutBom)
{
    using namespace MachineDesignUtf8CodecTests;

    ExpectEncoded(
        *this,
        TEXT("{}"),
        {
            0x7B, 0x7D
        }
    );

    // Leading BOM in source text is rejected.

    ExpectEncodeFailure(
        *this,
        TEXT("\uFEFF{}")
    );

    // U+FEFF inside text is not treated as
    // a document byte order mark.

    ExpectEncoded(
        *this,
        TEXT("A\uFEFFB"),
        {
            0x41,
            0xEF, 0xBB, 0xBF,
            0x42
        }
    );

    return true;
}

// =========================================================
// 11 - DECODE WITH UTF-8 BOM
// =========================================================

MB_UTF8_TEST(DecodeWithUtf8Bom)
{
    using namespace MachineDesignUtf8CodecTests;

    ExpectDecoded(
        *this,
        {
            0xEF, 0xBB, 0xBF,
            0x7B, 0x7D
        },
        TEXT("{}"),
        2
    );

    ExpectDecoded(
        *this,
        {
            0xEF, 0xBB, 0xBF,
            0xC5, 0x81
        },
        TEXT("\u0141"),
        2
    );

    ExpectDecoded(
        *this,
        {
            0x41,
            0xEF, 0xBB, 0xBF,
            0x42
        },
        TEXT("A\uFEFFB"),
        5
    );

    return true;
}

// =========================================================
// 12 - REPEATED BOM
// =========================================================

MB_UTF8_TEST(RejectRepeatedBom)
{
    using namespace MachineDesignUtf8CodecTests;

    ExpectDecodeFailure(
        *this,
        {
            0xEF, 0xBB, 0xBF,
            0xEF, 0xBB, 0xBF,
            0x7B, 0x7D
        }
    );

    ExpectDecodeFailure(
        *this,
        {
            0xEF, 0xBB, 0xBF,
            0xEF, 0xBB, 0xBF
        }
    );

    return true;
}

// =========================================================
// 13 - UNSUPPORTED UTF-16 BOM
// =========================================================

MB_UTF8_TEST(RejectUtf16Bom)
{
    using namespace MachineDesignUtf8CodecTests;

    // UTF-16 little endian.

    ExpectDecodeFailure(
        *this,
        {
            0xFF, 0xFE,
            0x7B, 0x00,
            0x7D, 0x00
        }
    );

    // UTF-16 big endian.

    ExpectDecodeFailure(
        *this,
        {
            0xFE, 0xFF,
            0x00, 0x7B,
            0x00, 0x7D
        }
    );

    return true;
}

// =========================================================
// 14 - UNSUPPORTED UTF-32 BOM
// =========================================================

MB_UTF8_TEST(RejectUtf32Bom)
{
    using namespace MachineDesignUtf8CodecTests;

    // UTF-32 little endian.

    ExpectDecodeFailure(
        *this,
        {
            0xFF, 0xFE, 0x00, 0x00,
            0x7B, 0x00, 0x00, 0x00
        }
    );

    // UTF-32 big endian.

    ExpectDecodeFailure(
        *this,
        {
            0x00, 0x00, 0xFE, 0xFF,
            0x00, 0x00, 0x00, 0x7B
        }
    );

    return true;
}

// =========================================================
// 15 - INVALID LEADING BYTE
// =========================================================

MB_UTF8_TEST(RejectInvalidLeadingByte)
{
    using namespace MachineDesignUtf8CodecTests;

    const uint8 InvalidBytes[] =
    {
        0xC0,
        0xC1,
        0xF5,
        0xF6,
        0xF7,
        0xF8,
        0xF9,
        0xFA,
        0xFB,
        0xFC,
        0xFD,
        0xFE,
        0xFF
    };

    for (uint8 Byte : InvalidBytes)
    {
        ExpectDecodeFailure(
            *this,
            {
                Byte,
                0x80,
                0x80,
                0x80
            }
        );
    }

    return true;
}

// =========================================================
// 16 - UNEXPECTED CONTINUATION BYTE
// =========================================================

MB_UTF8_TEST(RejectUnexpectedContinuation)
{
    using namespace MachineDesignUtf8CodecTests;

    for (int32 Byte = 0x80;
         Byte <= 0xBF;
         ++Byte)
    {
        ExpectDecodeFailure(
            *this,
            {
                static_cast<uint8>(Byte)
            }
        );
    }

    ExpectDecodeFailure(
        *this,
        {
            0x41, 0x80, 0x42
        }
    );

    return true;
}

// =========================================================
// 17 - INVALID CONTINUATION BYTE
// =========================================================

MB_UTF8_TEST(RejectInvalidContinuation)
{
    using namespace MachineDesignUtf8CodecTests;

    const TArray<TArray<uint8>> Cases =
    {
        {0xC4, 0x41},
        {0xE6, 0x41, 0xA5},
        {0xE6, 0x97, 0x41},
        {0xF0, 0x41, 0x9A, 0x80},
        {0xF0, 0x9F, 0x41, 0x80},
        {0xF0, 0x9F, 0x9A, 0x41},
        {0xC4, 0xC4},
        {0xE6, 0xFF, 0xA5}
    };

    for (const TArray<uint8>& Bytes : Cases)
    {
        ExpectDecodeFailure(
            *this,
            Bytes
        );
    }

    return true;
}

// =========================================================
// 18 - TRUNCATED TWO-BYTE SEQUENCE
// =========================================================

MB_UTF8_TEST(RejectTruncatedTwoByteSequence)
{
    using namespace MachineDesignUtf8CodecTests;

    ExpectDecodeFailure(
        *this,
        {
            0xC4
        }
    );

    ExpectDecodeFailure(
        *this,
        {
            0x41, 0xC5
        }
    );

    return true;
}

// =========================================================
// 19 - TRUNCATED THREE-BYTE SEQUENCE
// =========================================================

MB_UTF8_TEST(RejectTruncatedThreeByteSequence)
{
    using namespace MachineDesignUtf8CodecTests;

    ExpectDecodeFailure(
        *this,
        {
            0xE6
        }
    );

    ExpectDecodeFailure(
        *this,
        {
            0xE6, 0x97
        }
    );

    return true;
}

// =========================================================
// 20 - TRUNCATED FOUR-BYTE SEQUENCE
// =========================================================

MB_UTF8_TEST(RejectTruncatedFourByteSequence)
{
    using namespace MachineDesignUtf8CodecTests;

    ExpectDecodeFailure(
        *this,
        {
            0xF0
        }
    );

    ExpectDecodeFailure(
        *this,
        {
            0xF0, 0x9F
        }
    );

    ExpectDecodeFailure(
        *this,
        {
            0xF0, 0x9F, 0x9A
        }
    );

    return true;
}

// =========================================================
// 21 - OVERLONG UTF-8 ENCODING
// =========================================================

MB_UTF8_TEST(RejectOverlongEncoding)
{
    using namespace MachineDesignUtf8CodecTests;

    const TArray<TArray<uint8>> Cases =
    {
        {0xC0, 0x80},
        {0xC0, 0xAF},
        {0xC1, 0xBF},

        {0xE0, 0x80, 0x80},
        {0xE0, 0x81, 0x81},
        {0xE0, 0x9F, 0xBF},

        {0xF0, 0x80, 0x80, 0x80},
        {0xF0, 0x80, 0x81, 0x81},
        {0xF0, 0x8F, 0xBF, 0xBF}
    };

    for (const TArray<uint8>& Bytes : Cases)
    {
        ExpectDecodeFailure(
            *this,
            Bytes
        );
    }

    // Valid sequences at lower encoding boundaries.

    ExpectDecoded(
        *this,
        {0xC2, 0x80},
        TEXT("\u0080")
    );

    ExpectDecoded(
        *this,
        {0xE0, 0xA0, 0x80},
        TEXT("\u0800")
    );

    ExpectDecoded(
        *this,
        {0xF0, 0x90, 0x80, 0x80},
        TEXT("\U00010000")
    );

    return true;
}

// =========================================================
// 22 - UTF-8 ENCODED SURROGATES
// =========================================================

MB_UTF8_TEST(RejectEncodedSurrogate)
{
    using namespace MachineDesignUtf8CodecTests;

    const TArray<TArray<uint8>> Cases =
    {
        {0xED, 0xA0, 0x80},
        {0xED, 0xAF, 0xBF},
        {0xED, 0xB0, 0x80},
        {0xED, 0xBF, 0xBF},

        // CESU-8 encoded surrogate pair.
        {
            0xED, 0xA0, 0xBD,
            0xED, 0xBA, 0x80
        }
    };

    for (const TArray<uint8>& Bytes : Cases)
    {
        ExpectDecodeFailure(
            *this,
            Bytes
        );
    }

    // Valid Unicode immediately outside
    // the surrogate range.

    ExpectDecoded(
        *this,
        {0xED, 0x9F, 0xBF},
        TEXT("\uD7FF")
    );

    ExpectDecoded(
        *this,
        {0xEE, 0x80, 0x80},
        TEXT("\uE000")
    );

    return true;
}

// =========================================================
// 23 - CODE POINT ABOVE UNICODE LIMIT
// =========================================================

MB_UTF8_TEST(RejectCodePointAboveUnicodeLimit)
{
    using namespace MachineDesignUtf8CodecTests;

    const TArray<TArray<uint8>> Cases =
    {
        {0xF4, 0x90, 0x80, 0x80},
        {0xF4, 0xBF, 0xBF, 0xBF},
        {0xF5, 0x80, 0x80, 0x80},
        {0xF7, 0xBF, 0xBF, 0xBF}
    };

    for (const TArray<uint8>& Bytes : Cases)
    {
        ExpectDecodeFailure(
            *this,
            Bytes
        );
    }

    return true;
}

// =========================================================
// 24 - UNPAIRED SURROGATES
// =========================================================

MB_UTF8_TEST(RejectUnpairedSurrogates)
{
    using namespace MachineDesignUtf8CodecTests;

    FString HighSurrogate;

    HighSurrogate.AppendChar(
        static_cast<TCHAR>(0xD800)
    );

    ExpectEncodeFailure(
        *this,
        HighSurrogate
    );

    FString LowSurrogate;

    LowSurrogate.AppendChar(
        static_cast<TCHAR>(0xDC00)
    );

    ExpectEncodeFailure(
        *this,
        LowSurrogate
    );

    FString HighThenAscii =
        HighSurrogate + TEXT("A");

    ExpectEncodeFailure(
        *this,
        HighThenAscii
    );

    FString ReversedPair =
        LowSurrogate + HighSurrogate;

    ExpectEncodeFailure(
        *this,
        ReversedPair
    );

    FString DoubleHigh =
        HighSurrogate + HighSurrogate;

    ExpectEncodeFailure(
        *this,
        DoubleHigh
    );

    return true;
}

// =========================================================
// 25 - EMBEDDED NULL CHARACTERS
// =========================================================

MB_UTF8_TEST(RejectEmbeddedNull)
{
    using namespace MachineDesignUtf8CodecTests;

    ExpectDecodeFailure(
        *this,
        {
            0x00
        }
    );

    ExpectDecodeFailure(
        *this,
        {
            0x41, 0x00, 0x42
        }
    );

    ExpectDecodeFailure(
        *this,
        {
            0x7B, 0x7D, 0x00
        }
    );

    ExpectDecodeFailure(
        *this,
        {
            0xEF, 0xBB, 0xBF,
            0x41, 0x00, 0x42
        }
    );

    ExpectEncodeFailure(
        *this,
        MakeEmbeddedNullString()
    );

    return true;
}

// =========================================================
// 26 - ENCODING SIZE LIMIT
// =========================================================

MB_UTF8_TEST(EncodeSizeLimit)
{
    using namespace MachineDesignUtf8CodecTests;

    const int32 Limit =
        static_cast<int32>(
            FSchema::MaxJsonSizeBytes
        );

    // ASCII at the exact byte limit.

    {
        const FString Text =
            FString::ChrN(
                Limit,
                TEXT('A')
            );

        TArray<uint8> Bytes;

        const FResult Result =
            FCodec::Encode(Text, Bytes);

        CheckSuccess(
            *this,
            Result,
            static_cast<int64>(Limit)
        );

        TestEqual(
            TEXT("Exact size limit is accepted"),
            Bytes.Num(),
            Limit
        );

        bool bAllBytesMatch =
            Bytes.Num() == Limit;

        for (uint8 Byte : Bytes)
        {
            if (Byte != 0x41)
            {
                bAllBytesMatch = false;
                break;
            }
        }

        TestTrue(
            TEXT("All boundary document bytes are preserved"),
            bAllBytesMatch
        );
    }

    // ASCII exceeding the limit by one byte.

    {
        const FString Text =
            FString::ChrN(
                Limit + 1,
                TEXT('A')
            );

        ExpectEncodeFailure(
            *this,
            Text,
            EStatus::LimitExceeded
        );
    }

    // Character count is below the limit,
    // but actual UTF-8 byte count exceeds it.

    {
        const FString Text =
            FString::ChrN(
                Limit / 2 + 1,
                static_cast<TCHAR>(0x0105)
            );

        TestTrue(
            TEXT("TCHAR count is below byte limit"),
            Text.Len() < Limit
        );

        ExpectEncodeFailure(
            *this,
            Text,
            EStatus::LimitExceeded
        );
    }

    return true;
}

// =========================================================
// 27 - DECODING SIZE LIMIT
// =========================================================

MB_UTF8_TEST(DecodeSizeLimit)
{
    using namespace MachineDesignUtf8CodecTests;

    const int32 Limit =
        static_cast<int32>(
            FSchema::MaxJsonSizeBytes
        );

    // Exact byte limit without BOM.

    {
        TArray<uint8> Bytes;

        Bytes.Init(0x41, Limit);

        FString Output;

        const FResult Result =
            FCodec::Decode(Bytes, Output);

        CheckSuccess(
            *this,
            Result,
            static_cast<int64>(Limit)
        );

        TestEqual(
            TEXT("Exact byte limit is accepted"),
            Output.Len(),
            Limit
        );

        bool bAllCharactersMatch =
            Output.Len() == Limit;

        for (int32 Index = 0;
             Index < Output.Len();
             ++Index)
        {
            if (Output[Index] != TEXT('A'))
            {
                bAllCharactersMatch = false;
                break;
            }
        }

        TestTrue(
            TEXT("All decoded characters are preserved"),
            bAllCharactersMatch
        );
    }

    // One byte above the permitted size.

    {
        TArray<uint8> Bytes;

        Bytes.Init(
            0x41,
            Limit + 1
        );

        ExpectDecodeFailure(
            *this,
            Bytes,
            EStatus::LimitExceeded
        );
    }

    // BOM is included in the input buffer limit.

    {
        TArray<uint8> Bytes;

        Bytes.Init(
            0x41,
            Limit
        );

        Bytes[0] = 0xEF;
        Bytes[1] = 0xBB;
        Bytes[2] = 0xBF;

        FString Output;

        const FResult Result =
            FCodec::Decode(Bytes, Output);

        CheckSuccess(
            *this,
            Result,
            static_cast<int64>(Limit - 3)
        );

        TestEqual(
            TEXT("BOM is excluded from decoded payload"),
            Output.Len(),
            Limit - 3
        );

        Bytes.Add(0x41);

        ExpectDecodeFailure(
            *this,
            Bytes,
            EStatus::LimitExceeded
        );
    }

    return true;
}

// =========================================================
// 28 - EMPTY INPUT
// =========================================================

MB_UTF8_TEST(EmptyInput)
{
    using namespace MachineDesignUtf8CodecTests;

    ExpectEncoded(
        *this,
        FString(),
        {}
    );

    ExpectDecoded(
        *this,
        {},
        FString(),
        0
    );

    // A BOM-only buffer contains no JSON payload.

    ExpectDecoded(
        *this,
        {
            0xEF, 0xBB, 0xBF
        },
        FString(),
        0
    );

    return true;
}

// =========================================================
// 29 - ENCODING OUTPUT ATOMICITY
// =========================================================

MB_UTF8_TEST(EncodeOutputAtomicity)
{
    using namespace MachineDesignUtf8CodecTests;

    TArray<uint8> Bytes;

    const FResult InitialResult =
        FCodec::Encode(
            TEXT("Original"),
            Bytes
        );

    if (!TestTrue(
        TEXT("Initial encoding succeeds"),
        InitialResult.IsSuccess()))
    {
        return false;
    }

    const TArray<uint8> Before =
        Bytes;

    // Invalid Unicode after a valid prefix.

    FString Invalid =
        TEXT("A long valid text prefix");

    Invalid.AppendChar(
        static_cast<TCHAR>(0xD800)
    );

    const FResult FailedResult =
        FCodec::Encode(
            Invalid,
            Bytes
        );

    CheckFailure(
        *this,
        FailedResult,
        EStatus::InvalidEncoding
    );

    TestTrue(
        TEXT("Previous encoded bytes remain unchanged"),
        Bytes == Before
    );

    // Subsequent valid conversion can still succeed.

    const FResult RetryResult =
        FCodec::Encode(
            TEXT("New"),
            Bytes
        );

    CheckSuccess(
        *this,
        RetryResult,
        3
    );

    const TArray<uint8> Expected =
    {
        0x4E, 0x65, 0x77
    };

    TestTrue(
        TEXT("Successful retry replaces the previous buffer"),
        Bytes == Expected
    );

    return true;
}

// =========================================================
// 30 - DECODING OUTPUT ATOMICITY
// =========================================================

MB_UTF8_TEST(DecodeOutputAtomicity)
{
    using namespace MachineDesignUtf8CodecTests;

    FString Output;

    const TArray<uint8> Valid =
    {
        0x4F, 0x6C, 0x64
    };

    const FResult InitialResult =
        FCodec::Decode(
            Valid,
            Output
        );

    if (!TestTrue(
        TEXT("Initial decoding succeeds"),
        InitialResult.IsSuccess()))
    {
        return false;
    }

    const FString Before = Output;

    // Valid ASCII prefix followed by a truncated
    // supplementary Unicode character.

    const TArray<uint8> Invalid =
    {
        0x41, 0x42, 0x43,
        0xF0, 0x9F, 0x9A
    };

    const FResult FailedResult =
        FCodec::Decode(
            Invalid,
            Output
        );

    CheckFailure(
        *this,
        FailedResult,
        EStatus::InvalidEncoding
    );

    TestTrue(
        TEXT("Previous decoded text remains unchanged"),
        Output.Equals(
            Before,
            ESearchCase::CaseSensitive
        )
    );

    const TArray<uint8> Replacement =
    {
        0x4E, 0x65, 0x77
    };

    const FResult RetryResult =
        FCodec::Decode(
            Replacement,
            Output
        );

    CheckSuccess(
        *this,
        RetryResult,
        3
    );

    TestEqual(
        TEXT("Successful retry replaces previous output"),
        Output,
        FString(TEXT("New"))
    );

    return true;
}

#undef MB_UTF8_TEST

#endif
#pragma once

#include "CoreMinimal.h"
#include "Persistence/MachineDesignPersistenceTypes.h"

/**
 * Strict UTF-8 encoding and decoding for machine
 * design persistence documents.
 *
 * Encoding always produces UTF-8 without BOM.
 * Decoding accepts an optional leading UTF-8 BOM.
 *
 * Invalid Unicode, embedded NUL characters and
 * oversized documents are rejected.
 *
 * Does not validate JSON syntax.
 * Does not perform file operations.
 *
 * Output values remain unchanged on failure.
 */
class MACHINEBUILDER_API FMachineDesignUtf8Codec
{
public:

    /**
     * Converts a valid Unicode string into UTF-8 bytes.
     *
     * The output does not include a BOM or a
     * terminating NUL byte.
     */
    static FMachineDesignPersistenceResult Encode(
        const FString& Text,
        TArray<uint8>& OutBytes
    );

    /**
     * Converts strictly validated UTF-8 bytes
     * into an Unreal Engine string.
     *
     * An optional leading UTF-8 BOM is removed.
     */
    static FMachineDesignPersistenceResult Decode(
        const TArray<uint8>& Bytes,
        FString& OutText
    );

private:

    static bool ValidateUtf8(
        const uint8* Data,
        int32 Length,
        int32& OutErrorOffset,
        FString& OutError
    );

    static bool ValidateUnicodeString(
        const FString& Text,
        int64& OutUtf8Size,
        int32& OutErrorOffset,
        FString& OutError
    );
};
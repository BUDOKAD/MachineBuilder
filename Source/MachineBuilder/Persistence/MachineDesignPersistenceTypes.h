
#pragma once

#include "CoreMinimal.h"
#include "Design/MachineDesignValidationTypes.h"
#include "MachineDesignPersistenceTypes.generated.h"

/**
 * Describes the outcome of a machine design
 * persistence operation.
 */
UENUM(BlueprintType)
enum class EMachineDesignPersistenceStatus : uint8
{
    NotExecuted,
    Success,
    SuccessWithWarnings,

    // Execution and design errors.
    InvalidExecutionThread,
    InvalidDesign,
    ValidationFailed,

    // JSON format errors.
    InvalidJson,
    InvalidFormat,
    UnsupportedSchemaVersion,
    MissingRequiredField,
    InvalidFieldType,
    InvalidFieldValue,
    DuplicateField,
    LimitExceeded,

    // Serialization errors.
    SerializationFailed,

    // File storage errors.
    InvalidFilePath,
    FileNotFound,
    FileReadFailed,
    FileWriteFailed,
    FileBackupFailed,
    FileReplaceFailed,

    // Text encoding errors.
    InvalidEncoding
};

/**
 * Structured result shared by serialization,
 * deserialization and file storage operations.
 *
 * SuccessWithWarnings represents a successful
 * operation with unresolved non-fatal issues.
 */
USTRUCT(BlueprintType)
struct MACHINEBUILDER_API FMachineDesignPersistenceResult
{
    GENERATED_BODY()

public:

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Persistence"
    )
    EMachineDesignPersistenceStatus Status =
        EMachineDesignPersistenceStatus::NotExecuted;

    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Persistence"
    )
    FText Message;

    // JSON field associated with a parsing error.
    // Example: $.design.nodes[3].definition.version
    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Persistence"
    )
    FString FieldPath;

    // File involved in a storage operation.
    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Persistence"
    )
    FString FilePath;

    // Retained temporary document after a failed save.
    // The document must be inspected before recovery.
    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Persistence"
    )
    FString RecoveryFilePath;

    // True if this operation published a new backup.
    // May remain true even when main replacement fails.
    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Persistence"
    )
    bool bBackupUpdated = false;

    // True if an existing backup was intentionally
    // preserved because the previous main was corrupted.
    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Persistence"
    )
    bool bBackupPreserved = false;

    // Number of successfully processed design nodes.
    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Persistence"
    )
    int32 NodeCount = 0;

    // Number of successfully processed connections.
    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Persistence"
    )
    int32 ConnectionCount = 0;

    // Size of the processed UTF-8 JSON document.
    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Persistence"
    )
    int64 JsonSizeBytes = 0;

    // Existing design validation diagnostics.
    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Persistence"
    )
    FMachineDesignValidationReport ValidationReport;

    bool IsSuccess() const
    {
        return
            Status ==
                EMachineDesignPersistenceStatus::Success ||
            Status ==
                EMachineDesignPersistenceStatus::SuccessWithWarnings;
    }

    bool HasWarnings() const
    {
        return
            Status ==
                EMachineDesignPersistenceStatus::SuccessWithWarnings ||
            ValidationReport.HasWarnings();
    }

    static FMachineDesignPersistenceResult MakeFailure(
        EMachineDesignPersistenceStatus InStatus,
        const FText& InMessage,
        const FString& InFieldPath = FString(),
        const FString& InFilePath = FString()
    )
    {
        FMachineDesignPersistenceResult Result;

        // Prevent accidental successful failure results.
        if (InStatus ==
                EMachineDesignPersistenceStatus::Success ||
            InStatus ==
                EMachineDesignPersistenceStatus::SuccessWithWarnings ||
            InStatus ==
                EMachineDesignPersistenceStatus::NotExecuted)
        {
            Result.Status =
                EMachineDesignPersistenceStatus::InvalidFieldValue;

            Result.Message = FText::FromString(
                TEXT("Invalid failure status.")
            );

            return Result;
        }

        Result.Status = InStatus;
        Result.Message = InMessage;
        Result.FieldPath = InFieldPath;
        Result.FilePath = InFilePath;

        return Result;
    }

    static FMachineDesignPersistenceResult MakeSuccess(
        int32 InNodeCount,
        int32 InConnectionCount,
        int64 InJsonSizeBytes,
        const FMachineDesignValidationReport& InReport
    )
    {
        FMachineDesignPersistenceResult Result;

        Result.ValidationReport = InReport;

        // A validation report containing errors
        // must never produce a successful result.
        if (InReport.HasErrors())
        {
            Result.Status =
                EMachineDesignPersistenceStatus::ValidationFailed;

            Result.Message = FText::FromString(
                TEXT("Persistence validation failed.")
            );

            return Result;
        }

        Result.Status = InReport.HasWarnings()
            ? EMachineDesignPersistenceStatus::SuccessWithWarnings
            : EMachineDesignPersistenceStatus::Success;

        Result.Message = InReport.HasWarnings()
            ? FText::FromString(
                TEXT("Operation completed with warnings."))
            : FText::FromString(
                TEXT("Operation completed successfully."));

        Result.NodeCount = InNodeCount;
        Result.ConnectionCount = InConnectionCount;
        Result.JsonSizeBytes = InJsonSizeBytes;

        return Result;
    }
};

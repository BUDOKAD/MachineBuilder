#include "Persistence/MachineDesignDocumentInspector.h"

#include "Persistence/MachineDesignUtf8Codec.h"
#include "Persistence/MachineDesignDeserializer.h"

#include "Design/MachineDesign.h"
#include "Catalogue/MachinePartRegistry.h"

// =========================================================
// DOCUMENT INSPECTION
// =========================================================

FMachineDesignDocumentInspection
FMachineDesignDocumentInspector::Inspect(
    const TArray<uint8>& Bytes)
{
    using FResult =
        FMachineDesignPersistenceResult;

    using EStatus =
        EMachineDesignPersistenceStatus;

    // ---------------------------------------------
    // EXECUTION CONTEXT
    // ---------------------------------------------

    if (!IsInGameThread())
    {
        return ClassifyResult(
            FResult::MakeFailure(
                EStatus::InvalidExecutionThread,
                FText::FromString(
                    TEXT("Document inspection must execute on the game thread.")
                )
            )
        );
    }

    // ---------------------------------------------
    // STRICT UTF-8 DECODING
    // ---------------------------------------------

    FString Json;

    const FResult DecodeResult =
        FMachineDesignUtf8Codec::Decode(
            Bytes,
            Json
        );

    if (!DecodeResult.IsSuccess())
    {
        return ClassifyResult(DecodeResult);
    }

    // ---------------------------------------------
    // CATALOGUE-INDEPENDENT VALIDATION
    // ---------------------------------------------

    // An existing document must not be classified
    // as corrupted merely because its definitions
    // are unavailable or have changed since saving.

    const FMachinePartRegistry InspectionRegistry;

    FMachineDesign Candidate;

    const FResult DeserializeResult =
        FMachineDesignDeserializer::Deserialize(
            Json,
            InspectionRegistry,
            Candidate
        );

    // The restored candidate is intentionally
    // discarded after inspection.

    return ClassifyResult(DeserializeResult);
}

// =========================================================
// RESULT CLASSIFICATION
// =========================================================

FMachineDesignDocumentInspection
FMachineDesignDocumentInspector::ClassifyResult(
    const FMachineDesignPersistenceResult& Result)
{
    using EStatus =
        EMachineDesignPersistenceStatus;

    using ECondition =
        EMachineDesignDocumentCondition;

    FMachineDesignDocumentInspection Inspection;

    Inspection.Diagnostic = Result;

    switch (Result.Status)
    {
        // -----------------------------------------
        // VALID DOCUMENT
        // -----------------------------------------

        case EStatus::Success:
        case EStatus::SuccessWithWarnings:

            Inspection.Condition =
                ECondition::Valid;

            break;

        // -----------------------------------------
        // CORRUPTED DOCUMENT
        // -----------------------------------------

        case EStatus::InvalidEncoding:
        case EStatus::InvalidJson:
        case EStatus::MissingRequiredField:
        case EStatus::InvalidFieldType:
        case EStatus::InvalidFieldValue:
        case EStatus::DuplicateField:
        case EStatus::InvalidDesign:
        case EStatus::ValidationFailed:

            Inspection.Condition =
                ECondition::Corrupted;

            break;

        // -----------------------------------------
        // UNSUPPORTED DOCUMENT
        // -----------------------------------------

        case EStatus::InvalidFormat:
        case EStatus::UnsupportedSchemaVersion:

            Inspection.Condition =
                ECondition::Unsupported;

            break;

        // -----------------------------------------
        // INDETERMINATE DOCUMENT
        // -----------------------------------------

        case EStatus::NotExecuted:
        case EStatus::InvalidExecutionThread:
        case EStatus::LimitExceeded:
        case EStatus::SerializationFailed:
        case EStatus::InvalidFilePath:
        case EStatus::FileNotFound:
        case EStatus::FileReadFailed:
        case EStatus::FileWriteFailed:
        case EStatus::FileBackupFailed:
        case EStatus::FileReplaceFailed:
        default:

            Inspection.Condition =
                ECondition::Indeterminate;

            break;
    }

    return Inspection;
}
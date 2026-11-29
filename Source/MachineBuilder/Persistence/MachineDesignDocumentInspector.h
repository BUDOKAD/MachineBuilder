#pragma once

#include "CoreMinimal.h"
#include "Persistence/MachineDesignPersistenceTypes.h"

/**
 * Describes the condition of an existing
 * machine design document.
 *
 * This classification is used by the file
 * storage protection policy.
 */
enum class EMachineDesignDocumentCondition : uint8
{
    Valid,
    Corrupted,
    Unsupported,
    Indeterminate
};

/**
 * Result of inspecting an existing document.
 *
 * Retains the original persistence diagnostic
 * without exposing or publishing a restored design.
 */
struct MACHINEBUILDER_API FMachineDesignDocumentInspection
{
    EMachineDesignDocumentCondition Condition =
        EMachineDesignDocumentCondition::Indeterminate;

    FMachineDesignPersistenceResult Diagnostic;

    bool IsValidDocument() const
    {
        return Condition ==
            EMachineDesignDocumentCondition::Valid;
    }

    bool IsCorrupted() const
    {
        return Condition ==
            EMachineDesignDocumentCondition::Corrupted;
    }

    bool RequiresProtection() const
    {
        return
            Condition ==
                EMachineDesignDocumentCondition::Unsupported ||
            Condition ==
                EMachineDesignDocumentCondition::Indeterminate;
    }
};

/**
 * Inspects raw machine design document bytes.
 *
 * Uses the existing UTF-8 codec and deserializer.
 *
 * Catalogue-independent inspection preserves documents
 * containing currently unavailable part definitions.
 *
 * Does not perform file operations.
 * Does not modify the input document.
 * Does not publish a restored machine design.
 *
 * Must execute on the game thread.
 */
class MACHINEBUILDER_API FMachineDesignDocumentInspector
{
public:

    static FMachineDesignDocumentInspection Inspect(
        const TArray<uint8>& Bytes
    );

private:

    static FMachineDesignDocumentInspection
    ClassifyResult(
        const FMachineDesignPersistenceResult& Result
    );
};
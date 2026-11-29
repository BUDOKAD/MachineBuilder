
#pragma once

#include "CoreMinimal.h"
#include "Persistence/MachineDesignPersistenceTypes.h"

/**
 * Performs bounded lexical and structural validation
 * before building a JSON object tree.
 *
 * Rejects ambiguous object keys, excessive nesting,
 * invalid Unicode and malformed JSON syntax.
 *
 * Does not resolve catalogue definitions.
 * Does not construct or modify machine designs.
 */
class MACHINEBUILDER_API FMachineDesignJsonDocumentGuard
{
public:

    static FMachineDesignPersistenceResult Validate(
        const FString& Json
    );
};

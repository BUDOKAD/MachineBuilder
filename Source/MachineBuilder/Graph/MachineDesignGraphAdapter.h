
#pragma once

#include "CoreMinimal.h"
#include "Design/MachineDesign.h"
#include "Graph/MachineGraphComponent.h"
#include "UObject/StrongObjectPtr.h"

class FMachinePartRegistry;

/**
 * Converts between the independent machine design model
 * and the existing machine graph representation.
 *
 * Conversion is performed on temporary candidates.
 * Output objects are replaced only on success.
 *
 * Does not modify actors, visuals or runtime damage state.
 * All operations must execute on the game thread.
 */
class MACHINEBUILDER_API FMachineDesignGraphAdapter
{
public:

    /**
     * Creates an independent, unregistered graph component.
     *
     * The caller owns the resulting strong reference.
     * The output remains unchanged on failure.
     */
    static bool BuildGraphFromDesign(
        const FMachineDesign& Design,
        const FMachinePartRegistry& Registry,
        TStrongObjectPtr<UMachineGraphComponent>& OutGraph,
        FString& OutError
    );

    /**
     * Creates a new machine design from graph topology.
     *
     * Node and connection identifiers are preserved.
     * A new design family and revision are created.
     * The output remains unchanged on failure.
     */
    static bool BuildDesignFromGraph(
        const UMachineGraphComponent& Graph,
        const FMachinePartRegistry& Registry,
        const FString& DisplayName,
        FMachineDesign& OutDesign,
        FString& OutError
    );

private:

    static FString FormatValidationErrors(
        const TArray<FString>& Errors
    );
};

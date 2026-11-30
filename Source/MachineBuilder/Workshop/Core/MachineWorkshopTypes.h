#pragma once
#include "CoreMinimal.h"
#include "Design/MachineDesign.h"

// Snapshot history is bounded by entry count, not bytes.
struct MACHINEBUILDER_API FMachineWorkshopHistoryEntry
{
    FMachineDesign Before;
    FMachineDesign After;
};

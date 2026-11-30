#pragma once
#include "Workshop/Core/MachineWorkshopTypes.h"

// Game-thread-only session history. No persistence or UObject ownership.
class MACHINEBUILDER_API FMachineWorkshopHistory
{
public:
    explicit FMachineWorkshopHistory(int32 InCapacity = 32);
    void Record(const FMachineDesign& Before, const FMachineDesign& After);
    bool Undo(FMachineDesign& OutDesign);
    bool Redo(FMachineDesign& OutDesign);
    void Clear();
    bool CanUndo() const { return !UndoEntries.IsEmpty(); }
    bool CanRedo() const { return !RedoEntries.IsEmpty(); }
    int32 GetUndoCount() const { return UndoEntries.Num(); }
    int32 GetRedoCount() const { return RedoEntries.Num(); }
private:
    int32 Capacity;
    TArray<FMachineWorkshopHistoryEntry> UndoEntries;
    TArray<FMachineWorkshopHistoryEntry> RedoEntries;
};

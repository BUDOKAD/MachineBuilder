#include "Workshop/Core/MachineWorkshopHistory.h"

FMachineWorkshopHistory::FMachineWorkshopHistory(int32 InCapacity)
    : Capacity(FMath::Clamp(InCapacity, 1, 128))
{
}

void FMachineWorkshopHistory::Record(const FMachineDesign& Before, const FMachineDesign& After)
{
    check(IsInGameThread());
    RedoEntries.Reset();
    FMachineWorkshopHistoryEntry Entry;
    Entry.Before = Before;
    Entry.After = After;
    UndoEntries.Add(MoveTemp(Entry));
    if (UndoEntries.Num() > Capacity)
    {
        UndoEntries.RemoveAt(0);
    }
}

bool FMachineWorkshopHistory::Undo(FMachineDesign& OutDesign)
{
    check(IsInGameThread());
    if (!CanUndo()) { return false; }
    OutDesign = UndoEntries.Last().Before;
    RedoEntries.Add(MoveTemp(UndoEntries.Last()));
    UndoEntries.Pop();
    return true;
}

bool FMachineWorkshopHistory::Redo(FMachineDesign& OutDesign)
{
    check(IsInGameThread());
    if (!CanRedo()) { return false; }
    OutDesign = RedoEntries.Last().After;
    UndoEntries.Add(MoveTemp(RedoEntries.Last()));
    RedoEntries.Pop();
    return true;
}

void FMachineWorkshopHistory::Clear()
{
    check(IsInGameThread());
    UndoEntries.Reset();
    RedoEntries.Reset();
}

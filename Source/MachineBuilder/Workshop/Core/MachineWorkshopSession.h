#pragma once
#include "Design/MachineDesignOperations.h"
#include "Workshop/Core/MachineWorkshopHistory.h"

// Game-thread-only editor session. Registry is supplied per operation.
// Returned references are invalidated by edits. Selection is transient.
class MACHINEBUILDER_API FMachineWorkshopSession
{
public:
    explicit FMachineWorkshopSession(int32 HistoryCapacity = 32);
    const FMachineDesign& GetDesign() const { return Design; }
    const TSet<FGuid>& GetSelection() const { return Selection; }
    FMachineDesignOperationResult ExecuteCommand(const FMachineDesignCommand& Command, const FMachinePartRegistry& Registry);
    FMachineDesignOperationResult ExecuteTransaction(const TArray<FMachineDesignCommand>& Commands, const FMachinePartRegistry& Registry);
    // Validated replacement for future New/Load UI. Clears history and selection only on success.
    bool ReplaceDesign(const FMachineDesign& NewDesign, const FMachinePartRegistry& Registry, FMachineDesignValidationReport& OutReport);
    bool Undo();
    bool Redo();
    bool CanUndo() const { return History.CanUndo(); }
    bool CanRedo() const { return History.CanRedo(); }
    int32 GetUndoCount() const { return History.GetUndoCount(); }
    int32 GetRedoCount() const { return History.GetRedoCount(); }
    bool SelectNode(const FGuid& NodeID, bool bAdditive = false);
    void ClearSelection();
private:
    void PruneSelection();
    FMachineDesign Design;
    FMachineWorkshopHistory History;
    TSet<FGuid> Selection;
};

#include "Workshop/Core/MachineWorkshopSession.h"
#include "Design/MachineDesignValidator.h"

FMachineWorkshopSession::FMachineWorkshopSession(int32 HistoryCapacity)
    : Design(FMachineDesign::CreateNew()), History(HistoryCapacity)
{
    check(IsInGameThread());
}

FMachineDesignOperationResult FMachineWorkshopSession::ExecuteCommand(
    const FMachineDesignCommand& Command, const FMachinePartRegistry& Registry)
{
    TArray<FMachineDesignCommand> Commands;
    Commands.Add(Command);
    return ExecuteTransaction(Commands, Registry);
}

FMachineDesignOperationResult FMachineWorkshopSession::ExecuteTransaction(
    const TArray<FMachineDesignCommand>& Commands, const FMachinePartRegistry& Registry)
{
    check(IsInGameThread());
    const FMachineDesign Before = Design;
    FMachineDesignOperationResult Result = FMachineDesignOperations::ExecuteTransaction(Design, Commands, Registry);
    if (Result.IsSuccess())
    {
        History.Record(Before, Design);
        PruneSelection();
    }
    return Result;
}

bool FMachineWorkshopSession::ReplaceDesign(const FMachineDesign& NewDesign,
    const FMachinePartRegistry& Registry, FMachineDesignValidationReport& OutReport)
{
    check(IsInGameThread());
    OutReport = FMachineDesignValidator::Validate(NewDesign, Registry);
    if (OutReport.HasErrors()) { return false; }
    Design = NewDesign;
    History.Clear();
    Selection.Reset();
    return true;
}

bool FMachineWorkshopSession::Undo()
{
    check(IsInGameThread());
    if (!History.Undo(Design)) { return false; }
    PruneSelection();
    return true;
}

bool FMachineWorkshopSession::Redo()
{
    check(IsInGameThread());
    if (!History.Redo(Design)) { return false; }
    PruneSelection();
    return true;
}

bool FMachineWorkshopSession::SelectNode(const FGuid& NodeID, bool bAdditive)
{
    check(IsInGameThread());
    if (!Design.HasNode(NodeID)) { return false; }
    if (!bAdditive) { Selection.Reset(); }
    Selection.Add(NodeID);
    return true;
}

void FMachineWorkshopSession::ClearSelection()
{
    check(IsInGameThread());
    Selection.Reset();
}

void FMachineWorkshopSession::PruneSelection()
{
    for (auto It = Selection.CreateIterator(); It; ++It)
    {
        if (!Design.HasNode(*It)) { It.RemoveCurrent(); }
    }
}

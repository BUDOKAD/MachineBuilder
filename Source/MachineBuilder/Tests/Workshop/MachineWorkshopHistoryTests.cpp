#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Workshop/Core/MachineWorkshopHistory.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBWorkshopHistoryOrder, "MachineBuilder.Workshop.History.Order", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBWorkshopHistoryOrder::RunTest(const FString& Parameters)
{
    FMachineWorkshopHistory History;
    const auto A = FMachineDesign::CreateNew(TEXT("A"));
    const auto B = FMachineDesign::CreateNew(TEXT("B"));
    const auto C = FMachineDesign::CreateNew(TEXT("C"));
    FMachineDesign Current = C;
    History.Record(A, B);
    History.Record(B, C);
    TestTrue(TEXT("Undo C"), History.Undo(Current));
    TestEqual(TEXT("B"), Current.GetDisplayName(), FString(TEXT("B")));
    TestTrue(TEXT("Undo B"), History.Undo(Current));
    TestTrue(TEXT("Identity preserved"), Current.GetIdentity() == A.GetIdentity());
    TestFalse(TEXT("Empty undo"), History.Undo(Current));
    TestTrue(TEXT("Redo B"), History.Redo(Current));
    TestTrue(TEXT("Redo C"), History.Redo(Current));
    TestTrue(TEXT("Identity preserved"), Current.GetIdentity() == C.GetIdentity());
    TestFalse(TEXT("Empty redo"), History.Redo(Current));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBWorkshopHistoryCapacity, "MachineBuilder.Workshop.History.CapacityAndBranch", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBWorkshopHistoryCapacity::RunTest(const FString& Parameters)
{
    FMachineWorkshopHistory History(1);
    const auto A = FMachineDesign::CreateNew(TEXT("A"));
    const auto B = FMachineDesign::CreateNew(TEXT("B"));
    const auto C = FMachineDesign::CreateNew(TEXT("C"));
    FMachineDesign Current = C;
    History.Record(A, B);
    History.Record(B, C);
    TestEqual(TEXT("Bounded"), History.GetUndoCount(), 1);
    TestTrue(TEXT("Undo"), History.Undo(Current));
    TestFalse(TEXT("Old entry evicted"), History.CanUndo());
    History.Record(B, A);
    TestFalse(TEXT("Redo cleared"), History.CanRedo());
    History.Clear();
    TestFalse(TEXT("Undo cleared"), History.CanUndo());
    return true;
}
#endif

#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Workshop/Core/MachineWorkshopSession.h"
#include "Workshop/Core/MachineWorkshopEditMath.h"
#include "Catalogue/MachinePartRegistry.h"
#include "Data/MachinePartDefinition.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/StrongObjectPtr.h"

namespace MBWorkshopSessionTests
{
    struct FFixture
    {
        TStrongObjectPtr<UMachinePartDefinition> Definition;
        FMachinePartRegistry Registry;
        FMachineWorkshopSession Session;
        FString Error;
        bool bReady;
        FFixture() : Definition(NewObject<UMachinePartDefinition>(GetTransientPackage(), NAME_None, RF_Transient))
        {
            Definition->PartID = FName(TEXT("WorkshopTestPart"));
            Definition->MassKg = 10.0f;
            FMachineAttachmentPoint A;
            A.SocketName = FName(TEXT("Socket_A"));
            A.ConnectionType = EConnectionType::Structural;
            FMachineAttachmentPoint B = A;
            B.SocketName = FName(TEXT("Socket_B"));
            Definition->AttachmentPoints.Add(A);
            Definition->AttachmentPoints.Add(B);
            Definition->InitializeDefinitionIdentity();
            bReady = Registry.RegisterDefinition(Definition.Get(), Error);
        }
        FMachineDesignCommand Node(const FVector& Position = FVector::ZeroVector) const
        {
            return FMachineDesignCommand::MakeAddNode(Definition->GetDefinitionIdentity(), FTransform(Position));
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBWorkshopSessionBatch, "MachineBuilder.Workshop.Session.GroupedEdit", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBWorkshopSessionBatch::RunTest(const FString& Parameters)
{
    MBWorkshopSessionTests::FFixture F;
    if (!TestTrue(TEXT("Registry ready"), F.bReady)) { return false; }
    const auto A = F.Node();
    const auto B = F.Node(FVector(100,0,0));
    const auto Link = FMachineDesignCommand::MakeAddConnection(A.Node.DesignNodeID, FName(TEXT("Socket_A")), B.Node.DesignNodeID, FName(TEXT("Socket_B")), EConnectionType::Structural);
    TArray<FMachineDesignCommand> Commands = { A, B, Link };
    if (!TestTrue(TEXT("Atomic batch"), F.Session.ExecuteTransaction(Commands, F.Registry).IsSuccess())) { return false; }
    TestEqual(TEXT("One history entry"), F.Session.GetUndoCount(), 1);
    TestEqual(TEXT("Nodes"), F.Session.GetDesign().GetNodeCount(), 2);
    TestEqual(TEXT("Links"), F.Session.GetDesign().GetConnectionCount(), 1);
    TestTrue(TEXT("Undo batch"), F.Session.Undo());
    TestEqual(TEXT("Empty"), F.Session.GetDesign().GetNodeCount(), 0);
    TestTrue(TEXT("Redo batch"), F.Session.Redo());
    TestTrue(TEXT("Original node ID"), F.Session.GetDesign().HasNode(A.Node.DesignNodeID));
    TestTrue(TEXT("Original link ID"), F.Session.GetDesign().HasConnection(Link.Connection.DesignConnectionID));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBWorkshopSessionFailure, "MachineBuilder.Workshop.Session.FailureAtomicity", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBWorkshopSessionFailure::RunTest(const FString& Parameters)
{
    MBWorkshopSessionTests::FFixture F;
    if (!TestTrue(TEXT("Registry ready"), F.bReady)) { return false; }
    const auto A = F.Node();
    if (!TestTrue(TEXT("Add"), F.Session.ExecuteCommand(A, F.Registry).IsSuccess())) { return false; }
    TestTrue(TEXT("Undo"), F.Session.Undo());
    TArray<FMachineDesignCommand> Invalid = { A, A };
    TestFalse(TEXT("Duplicate rejected"), F.Session.ExecuteTransaction(Invalid, F.Registry).IsSuccess());
    TestEqual(TEXT("No partial node"), F.Session.GetDesign().GetNodeCount(), 0);
    TestEqual(TEXT("Undo unchanged"), F.Session.GetUndoCount(), 0);
    TestEqual(TEXT("Redo preserved"), F.Session.GetRedoCount(), 1);
    TestTrue(TEXT("Redo"), F.Session.Redo());
    TestTrue(TEXT("Select"), F.Session.SelectNode(A.Node.DesignNodeID));
    TestFalse(TEXT("Invalid selection rejected"), F.Session.SelectNode(FGuid()));
    TestTrue(TEXT("Selection preserved"), F.Session.GetSelection().Contains(A.Node.DesignNodeID));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBWorkshopSessionTransform, "MachineBuilder.Workshop.Session.TransformAndSelection", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBWorkshopSessionTransform::RunTest(const FString& Parameters)
{
    MBWorkshopSessionTests::FFixture F;
    if (!TestTrue(TEXT("Registry ready"), F.bReady)) { return false; }
    const auto A = F.Node();
    const FGuid ID = A.Node.DesignNodeID;
    if (!TestTrue(TEXT("Add"), F.Session.ExecuteCommand(A, F.Registry).IsSuccess())) { return false; }
    TestTrue(TEXT("Select"), F.Session.SelectNode(ID));
    const FTransform Target(FVector(25,50,75));
    TestTrue(TEXT("Move"), F.Session.ExecuteCommand(FMachineDesignCommand::MakeUpdateNodeTransform(ID, Target), F.Registry).IsSuccess());
    const auto* Node = F.Session.GetDesign().FindNode(ID);
    TestTrue(TEXT("Transform"), Node && Node->RelativeTransform.Equals(Target));
    TestTrue(TEXT("Undo move"), F.Session.Undo());
    Node = F.Session.GetDesign().FindNode(ID);
    TestTrue(TEXT("Original transform"), Node && Node->RelativeTransform.Equals(FTransform::Identity));
    TestTrue(TEXT("Remove"), F.Session.ExecuteCommand(FMachineDesignCommand::MakeRemoveNode(ID), F.Registry).IsSuccess());
    TestFalse(TEXT("Redo branch discarded"), F.Session.CanRedo());
    TestEqual(TEXT("Selection pruned"), F.Session.GetSelection().Num(), 0);
    TestTrue(TEXT("Undo removal"), F.Session.Undo());
    TestTrue(TEXT("Node restored"), F.Session.GetDesign().HasNode(ID));
    TestEqual(TEXT("Selection is transient"), F.Session.GetSelection().Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBWorkshopSessionReplace, "MachineBuilder.Workshop.Session.ReplaceDesign", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBWorkshopSessionReplace::RunTest(const FString& Parameters)
{
    MBWorkshopSessionTests::FFixture F;
    if (!TestTrue(TEXT("Registry ready"), F.bReady)) { return false; }
    const auto A = F.Node();
    if (!TestTrue(TEXT("Add"), F.Session.ExecuteCommand(A, F.Registry).IsSuccess())) { return false; }
    F.Session.SelectNode(A.Node.DesignNodeID);
    FMachineDesignValidationReport Report;
    const FMachineDesign Invalid;
    TestFalse(TEXT("Invalid replacement rejected"), F.Session.ReplaceDesign(Invalid, F.Registry, Report));
    TestTrue(TEXT("History retained"), F.Session.CanUndo());
    TestTrue(TEXT("Selection retained"), F.Session.GetSelection().Contains(A.Node.DesignNodeID));
    const auto NewDesign = FMachineDesign::CreateNew(TEXT("Replacement"));
    TestTrue(TEXT("Valid replacement"), F.Session.ReplaceDesign(NewDesign, F.Registry, Report));
    TestTrue(TEXT("New identity"), F.Session.GetDesign().GetIdentity() == NewDesign.GetIdentity());
    TestFalse(TEXT("History cleared"), F.Session.CanUndo());
    TestFalse(TEXT("Redo cleared"), F.Session.CanRedo());
    TestEqual(TEXT("Selection cleared"), F.Session.GetSelection().Num(), 0);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBWorkshopGroupEdit, "MachineBuilder.Workshop.Session.GroupTransform", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBWorkshopGroupEdit::RunTest(const FString& Parameters)
{
    MBWorkshopSessionTests::FFixture F;
    if (!TestTrue(TEXT("Registry"),F.bReady)) { return false; }
    const auto A=F.Node(), B=F.Node(FVector(100,0,0)), C=F.Node(FVector(200,0,0));
    const auto AB=FMachineDesignCommand::MakeAddConnection(A.Node.DesignNodeID,FName(TEXT("Socket_A")),B.Node.DesignNodeID,FName(TEXT("Socket_B")),EConnectionType::Structural);
    const auto BC=FMachineDesignCommand::MakeAddConnection(B.Node.DesignNodeID,FName(TEXT("Socket_A")),C.Node.DesignNodeID,FName(TEXT("Socket_B")),EConnectionType::Structural);
    const TArray<FMachineDesignCommand> Seed={A,B,C,AB,BC};
    if (!TestTrue(TEXT("Seed"),F.Session.ExecuteTransaction(Seed,F.Registry).IsSuccess())) { return false; }
    TMap<FGuid,FTransform> Targets;
    for (const auto& Node : {A.Node,B.Node}) { Targets.Add(Node.DesignNodeID,MBWorkshopEditMath::ApplyRigidDelta(Node.RelativeTransform,FVector(50,0,0),FVector(0,200,0),FQuat(FVector::UpVector,UE_PI/2.0))); }
    TestTrue(TEXT("Distance retained"), FMath::IsNearlyEqual(FVector::Dist(Targets.FindChecked(A.Node.DesignNodeID).GetLocation(),Targets.FindChecked(B.Node.DesignNodeID).GetLocation()),100.0,0.001));
    TArray<FMachineDesignCommand> Cmds; TArray<FGuid> IDs;
    if (!TestTrue(TEXT("Plan"),MBWorkshopEditMath::BuildCommands(F.Session.GetDesign(),Targets,false,Cmds,IDs))) { return false; }
    if (!TestTrue(TEXT("Move"),F.Session.ExecuteTransaction(Cmds,F.Registry).IsSuccess())) { return false; }
    TestTrue(TEXT("Internal edge retained"),F.Session.GetDesign().HasConnection(AB.Connection.DesignConnectionID));
    TestFalse(TEXT("External edge removed"),F.Session.GetDesign().HasConnection(BC.Connection.DesignConnectionID));
    TestTrue(TEXT("Undo"),F.Session.Undo()); TestTrue(TEXT("External edge restored"),F.Session.GetDesign().HasConnection(BC.Connection.DesignConnectionID));
    TestTrue(TEXT("Redo"),F.Session.Redo());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBWorkshopDuplicateEdit, "MachineBuilder.Workshop.Session.GroupDuplicate", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMBWorkshopDuplicateEdit::RunTest(const FString& Parameters)
{
    MBWorkshopSessionTests::FFixture F;
    if (!TestTrue(TEXT("Registry"),F.bReady)) { return false; }
    const auto A=F.Node(),B=F.Node(FVector(100,0,0));
    const auto AB=FMachineDesignCommand::MakeAddConnection(A.Node.DesignNodeID,FName(TEXT("Socket_A")),B.Node.DesignNodeID,FName(TEXT("Socket_B")),EConnectionType::Structural);
    const TArray<FMachineDesignCommand> Seed={A,B,AB};
    if (!TestTrue(TEXT("Seed"),F.Session.ExecuteTransaction(Seed,F.Registry).IsSuccess())) { return false; }
    TMap<FGuid,FTransform> Targets; Targets.Add(A.Node.DesignNodeID,FTransform(FVector(0,200,0))); Targets.Add(B.Node.DesignNodeID,FTransform(FVector(100,200,0)));
    TArray<FMachineDesignCommand> Cmds; TArray<FGuid> IDs;
    if (!TestTrue(TEXT("Plan"),MBWorkshopEditMath::BuildCommands(F.Session.GetDesign(),Targets,true,Cmds,IDs))) { return false; }
    if (!TestTrue(TEXT("Duplicate"),F.Session.ExecuteTransaction(Cmds,F.Registry).IsSuccess())) { return false; }
    TestEqual(TEXT("Four nodes"),F.Session.GetDesign().GetNodeCount(),4); TestEqual(TEXT("Two edges"),F.Session.GetDesign().GetConnectionCount(),2);
    for (const auto& ID : IDs) { TestTrue(TEXT("Fresh ID"),ID!=A.Node.DesignNodeID && ID!=B.Node.DesignNodeID && F.Session.GetDesign().HasNode(ID)); }
    TestTrue(TEXT("Original edge"),F.Session.GetDesign().HasConnection(AB.Connection.DesignConnectionID));
    TestTrue(TEXT("Undo"),F.Session.Undo()); TestEqual(TEXT("Two original nodes"),F.Session.GetDesign().GetNodeCount(),2);
    return true;
}
#endif

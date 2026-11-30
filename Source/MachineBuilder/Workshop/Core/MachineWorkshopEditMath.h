#pragma once
#include "Design/MachineDesignOperations.h"

namespace MBWorkshopEditMath
{
    inline FTransform ApplyRigidDelta(const FTransform& Original, const FVector& Pivot, const FVector& Offset, const FQuat& Rotation)
    {
        return FTransform((Rotation * Original.GetRotation()).GetNormalized(),
            Pivot + Offset + Rotation.RotateVector(Original.GetLocation()-Pivot), Original.GetScale3D());
    }
    inline bool BuildCommands(const FMachineDesign& Design, const TMap<FGuid,FTransform>& Targets,
        bool bDuplicate, TArray<FMachineDesignCommand>& Out, TArray<FGuid>& NewSelection)
    {
        Out.Reset(); NewSelection.Reset();
        if (Targets.IsEmpty()) { return false; }
        TMap<FGuid,FGuid> Remap;
        bool bChanged = bDuplicate;
        for (const auto& Pair : Targets)
        {
            const auto* Node = Design.FindNode(Pair.Key);
            if (!Node || !Pair.Value.IsValid()) { return false; }
            bChanged |= !Node->RelativeTransform.Equals(Pair.Value, 0.0001);
        }
        if (!bChanged) { return false; }
        if (!bDuplicate)
        {
            for (const auto& Edge : Design.GetConnections())
            {
                if (Targets.Contains(Edge.NodeA) != Targets.Contains(Edge.NodeB))
                { Out.Add(FMachineDesignCommand::MakeRemoveConnection(Edge.DesignConnectionID)); }
            }
        }
        for (const auto& Pair : Targets)
        {
            const auto* Node = Design.FindNode(Pair.Key);
            if (bDuplicate)
            {
                auto Add = FMachineDesignCommand::MakeAddNode(Node->DefinitionIdentity, Pair.Value);
                Remap.Add(Pair.Key, Add.Node.DesignNodeID);
                NewSelection.Add(Add.Node.DesignNodeID); Out.Add(Add);
            }
            else { Out.Add(FMachineDesignCommand::MakeUpdateNodeTransform(Pair.Key, Pair.Value)); }
        }
        if (bDuplicate)
        {
            for (const auto& Edge : Design.GetConnections())
            {
                const FGuid* A = Remap.Find(Edge.NodeA); const FGuid* B = Remap.Find(Edge.NodeB);
                if (A && B) { Out.Add(FMachineDesignCommand::MakeAddConnection(*A, Edge.SocketA, *B, Edge.SocketB, Edge.ConnectionType)); }
            }
        }
        return true;
    }
}

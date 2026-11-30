#include "Physics/Experimental/Topology/MachineMechanicalTopologyAnalyzer.h"

#include "Design/MachineDesign.h"
#include "Design/MachineDesignValidator.h"
#include "Catalogue/MachinePartRegistry.h"

namespace MachinePhysicsExperimental
{
    namespace MechanicalTopologyPrivate
    {
        // Explicit ordering, independent of hash-map traversal and input order.
        static bool GuidLess(const FGuid& L, const FGuid& R)
        {
            if (L.A != R.A) return L.A < R.A;
            if (L.B != R.B) return L.B < R.B;
            if (L.C != R.C) return L.C < R.C;
            return L.D < R.D;
        }

        class FDisjointSet
        {
        public:
            explicit FDisjointSet(int32 Count)
            {
                Parents.SetNumUninitialized(Count);
                Sizes.Init(1, Count);
                for (int32 I = 0; I < Count; ++I)
                {
                    Parents[I] = I;
                }
            }

            int32 Find(int32 Index)
            {
                int32 Root = Index;
                while (Parents[Root] != Root)
                {
                    Root = Parents[Root];
                }
                while (Parents[Index] != Index)
                {
                    const int32 Next = Parents[Index];
                    Parents[Index] = Root;
                    Index = Next;
                }
                return Root;
            }

            void Unite(int32 A, int32 B)
            {
                A = Find(A);
                B = Find(B);
                if (A == B) return;
                if (Sizes[A] < Sizes[B]) Swap(A, B);
                Parents[B] = A;
                Sizes[A] += Sizes[B];
            }

        private:
            TArray<int32> Parents;
            TArray<int32> Sizes;
        };
    }

    FMechanicalTopologyResult FMachineMechanicalTopologyAnalyzer::Analyze(
        const FMachineDesign& Design,
        const FMachinePartRegistry& Registry,
        FMechanicalTopology& OutTopology)
    {
        using namespace MechanicalTopologyPrivate;
        using EStatus = EMechanicalTopologyStatus;
        using EClass = EMechanicalConnectionClass;
        FMechanicalTopologyResult Result;

        if (!IsInGameThread())
        {
            Result.Status = EStatus::InvalidExecutionThread;
            Result.Message = FText::FromString(TEXT("Mechanical analysis requires the game thread."));
            return Result;
        }

        Result.ValidationReport = FMachineDesignValidator::Validate(Design, Registry);
        if (Result.ValidationReport.HasErrors())
        {
            Result.Status = EStatus::InvalidDesign;
            Result.Message = FText::FromString(TEXT("Design validation failed."));
            return Result;
        }

        FMechanicalTopology Candidate;
        Candidate.SourceIdentity = Design.GetIdentity();

        TArray<FGuid> NodeIDs;
        NodeIDs.Reserve(Design.GetNodeCount());
        for (const FMachineDesignNode& Node : Design.GetNodes())
        {
            NodeIDs.Add(Node.DesignNodeID);
        }
        NodeIDs.Sort(GuidLess);

        TMap<FGuid, int32> NodeIndices;
        NodeIndices.Reserve(NodeIDs.Num());
        for (int32 I = 0; I < NodeIDs.Num(); ++I)
        {
            NodeIndices.Add(NodeIDs[I], I);
        }

        TArray<FMachineDesignConnection> Connections = Design.GetConnections();
        Connections.Sort([](const FMachineDesignConnection& L, const FMachineDesignConnection& R)
        {
            return GuidLess(L.DesignConnectionID, R.DesignConnectionID);
        });

        FDisjointSet Sets(NodeIDs.Num());
        for (const FMachineDesignConnection& Connection : Connections)
        {
            const int32* A = NodeIndices.Find(Connection.NodeA);
            const int32* B = NodeIndices.Find(Connection.NodeB);
            const EClass Class = ClassifyConnection(Connection.ConnectionType);
            if (!A || !B || Class == EClass::Invalid)
            {
                Result.Status = EStatus::InvalidDesign;
                Result.ConflictConnectionID = Connection.DesignConnectionID;
                Result.Message = FText::FromString(TEXT("Invalid mechanical connection."));
                return Result;
            }
            if (Class == EClass::Rigid)
            {
                Sets.Unite(*A, *B);
            }
        }

        // Sorted node traversal makes the first member the minimum GUID.
        // Group creation order is therefore also sorted by GroupKey.
        TMap<int32, int32> RootToGroupIndex;
        TMap<FGuid, int32> KeyToGroupIndex;
        Candidate.NodeToGroup.Reserve(NodeIDs.Num());
        for (int32 I = 0; I < NodeIDs.Num(); ++I)
        {
            const int32 Root = Sets.Find(I);
            int32 GroupIndex;
            if (const int32* Existing = RootToGroupIndex.Find(Root))
            {
                GroupIndex = *Existing;
            }
            else
            {
                GroupIndex = Candidate.RigidGroups.AddDefaulted();
                Candidate.RigidGroups[GroupIndex].GroupKey = NodeIDs[I];
                RootToGroupIndex.Add(Root, GroupIndex);
                KeyToGroupIndex.Add(NodeIDs[I], GroupIndex);
            }
            FMechanicalRigidGroup& Group = Candidate.RigidGroups[GroupIndex];
            Group.NodeIDs.Add(NodeIDs[I]);
            Candidate.NodeToGroup.Add(NodeIDs[I], Group.GroupKey);
        }

        // Edges are already sorted by identity. Preserve authored direction.
        for (const FMachineDesignConnection& Connection : Connections)
        {
            const FGuid GroupA = Candidate.NodeToGroup.FindChecked(Connection.NodeA);
            const FGuid GroupB = Candidate.NodeToGroup.FindChecked(Connection.NodeB);
            switch (ClassifyConnection(Connection.ConnectionType))
            {
                case EClass::Rigid:
                    Candidate.RigidGroups[KeyToGroupIndex.FindChecked(GroupA)]
                        .RigidConnectionIDs.Add(Connection.DesignConnectionID);
                    break;
                case EClass::Articulated:
                {
                    if (GroupA == GroupB)
                    {
                        Result.Status = EStatus::ArticulationInsideRigidGroup;
                        Result.ConflictConnectionID = Connection.DesignConnectionID;
                        Result.Message = FText::FromString(TEXT("Articulated connection lies within a rigid group."));
                        return Result;
                    }
                    FMechanicalArticulation& Articulation = Candidate.Articulations.AddDefaulted_GetRef();
                    Articulation.Connection = Connection;
                    Articulation.GroupA = GroupA;
                    Articulation.GroupB = GroupB;
                    break;
                }
                case EClass::NonMechanical:
                    Candidate.NonMechanicalConnections.Add(Connection);
                    break;
                default:
                    Result.Status = EStatus::InvalidDesign;
                    Result.ConflictConnectionID = Connection.DesignConnectionID;
                    Result.Message = FText::FromString(TEXT("Invalid connection classification."));
                    return Result;
            }
        }

        Result.Status = Result.ValidationReport.HasWarnings()
            ? EStatus::SuccessWithWarnings : EStatus::Success;
        Result.Message = FText::FromString(TEXT("Mechanical topology analysis completed."));
        OutTopology = MoveTemp(Candidate);
        return Result;
    }
}

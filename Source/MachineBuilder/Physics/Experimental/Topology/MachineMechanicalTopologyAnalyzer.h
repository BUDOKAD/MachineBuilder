#pragma once

#include "Physics/Experimental/Topology/MachineMechanicalTopologyTypes.h"

struct FMachineDesign;
class FMachinePartRegistry;

namespace MachinePhysicsExperimental
{
    // Read-only, game-thread analysis. Output is replaced only on success.
    // Missing definitions remain warnings; this is not a deployment check.
    class MACHINEBUILDER_API FMachineMechanicalTopologyAnalyzer
    {
    public:
        static FMechanicalTopologyResult Analyze(
            const FMachineDesign& Design,
            const FMachinePartRegistry& Registry,
            FMechanicalTopology& OutTopology);
    };
}

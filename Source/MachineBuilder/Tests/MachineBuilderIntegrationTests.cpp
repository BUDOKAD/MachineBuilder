
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Engine/World.h"
#include "Engine/StaticMesh.h"

#include "Building/MachineBuilderActor.h"
#include "Building/MachinePartVisualComponent.h"
#include "Damage/MachineDamageComponent.h"
#include "Graph/MachineGraphComponent.h"
#include "Data/MachinePartDefinition.h"
#include "Tests/MachineDamageEventTestListener.h"
#include "UObject/StrongObjectPtr.h"

namespace MachineBuilderIntegrationTestHelpers
{
    // Creates an isolated world for each integration test.
    struct FTestWorld
    {
        UWorld* World = nullptr;

        FTestWorld()
        {
            World = UWorld::CreateWorld(
                EWorldType::Game,
                false
            );
        }

        ~FTestWorld()
        {
            if (World != nullptr)
            {
                World->DestroyWorld(false);
                World = nullptr;
            }
        }

        AMachineBuilderActor* SpawnBuilder() const
        {
            if (World == nullptr)
            {
                return nullptr;
            }

            return World->SpawnActor<AMachineBuilderActor>();
        }
    };

    // Creates a temporary part definition for testing.
    static UMachinePartDefinition* CreatePartDefinition()
    {
        UMachinePartDefinition* Definition =
            NewObject<UMachinePartDefinition>(
                GetTransientPackage()
            );

        Definition->PartID = FName(TEXT("IntegrationTestPart"));

        Definition->Category =
            EMachinePartCategory::Structural;

        Definition->MassKg = 10.0f;

        Definition->Mesh = LoadObject<UStaticMesh>(
            nullptr,
            TEXT("/Engine/BasicShapes/Cube.Cube")
        );

        Definition->LightDamageMesh = LoadObject<UStaticMesh>(
            nullptr,
            TEXT("/Engine/BasicShapes/Sphere.Sphere")
        );

        Definition->HeavyDamageMesh = LoadObject<UStaticMesh>(
            nullptr,
            TEXT("/Engine/BasicShapes/Cylinder.Cylinder")
        );

        Definition->DestroyedMesh = LoadObject<UStaticMesh>(
            nullptr,
            TEXT("/Engine/BasicShapes/Cone.Cone")
        );

        Definition->DamageProfile.MaxDurability = 100.0f;
        Definition->DamageProfile.LightDamageThreshold = 0.75f;
        Definition->DamageProfile.HeavyDamageThreshold = 0.50f;

        FMachineAttachmentPoint Attachment;

        Attachment.SocketName = FName(TEXT("MountA"));

        Definition->AttachmentPoints.Add(Attachment);

        return Definition;
    }

    // Counts registered visual components owned by the builder.
    static int32 CountVisualComponents(
        AMachineBuilderActor* Builder
    )
    {
        if (!IsValid(Builder))
        {
            return 0;
        }

        TArray<UMachinePartVisualComponent*> Components;

        Builder->GetComponents<UMachinePartVisualComponent>(
            Components
        );

        int32 Count = 0;

        for (UMachinePartVisualComponent* Component : Components)
        {
            if (IsValid(Component) && Component->IsRegistered())
            {
                ++Count;
            }
        }

        return Count;
    }
}

// ------------------------------------------------------------
// AddPartSynchronization
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineBuilderAddPartSynchronizationTest,
    "MachineBuilder.Integration.AddPartSynchronization",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineBuilderAddPartSynchronizationTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineBuilderIntegrationTestHelpers;

    FTestWorld TestWorld;

    if (!TestNotNull(TEXT("Test world created"), TestWorld.World))
    {
        return false;
    }

    AMachineBuilderActor* Builder = TestWorld.SpawnBuilder();

    if (!TestNotNull(TEXT("Builder spawned"), Builder))
    {
        return false;
    }

    UMachinePartDefinition* Definition = CreatePartDefinition();

    if (!TestNotNull(TEXT("Test mesh loaded"), Definition->Mesh.Get()))
    {
        return false;
    }

    FString Error;
    FGuid NodeID;

    if (!TestTrue(
        TEXT("Part added"),
        Builder->AddPart(
            Definition,
            FTransform::Identity,
            NodeID,
            Error)))
    {
        AddError(Error);
        return false;
    }

    TestTrue(
        TEXT("NodeID is valid"),
        NodeID.IsValid()
    );

    TestEqual(
        TEXT("One graph node exists"),
        Builder->GetMachineGraph()->GetNodeCount(),
        1
    );

    TestNotNull(
        TEXT("Graph node can be found"),
        Builder->GetMachineGraph()->FindNode(NodeID)
    );

    TestEqual(
        TEXT("One damage state exists"),
        Builder->GetMachineDamage()->GetRegisteredPartCount(),
        1
    );

    TestEqual(
        TEXT("One visual component exists"),
        CountVisualComponents(Builder),
        1
    );

    FMachinePartDamageState State;

    if (!TestTrue(
        TEXT("Damage state retrieved"),
        Builder->GetPartDamageState(NodeID, State)))
    {
        return false;
    }

    TestEqual(
        TEXT("Initial durability"),
        State.CurrentDurability,
        100.0f
    );

    TestTrue(
        TEXT("Initial damage stage is Pristine"),
        State.DamageStage == EMachineDamageStage::Pristine
    );

    // Verify the public read-only actor API.

    TestEqual(
        TEXT("Public API returns correct part count"),
        Builder->GetPartCount(),
        1
    );

    TestEqual(
        TEXT("Public API returns correct connection count"),
        Builder->GetConnectionCount(),
        0
    );

    TestTrue(
        TEXT("Public API confirms existing part"),
        Builder->HasPart(NodeID)
    );

    TestFalse(
        TEXT("Public API rejects invalid NodeID"),
        Builder->HasPart(FGuid())
    );

    TestFalse(
        TEXT("Public API rejects unknown NodeID"),
        Builder->HasPart(FGuid::NewGuid())
    );

    TestEqual(
        TEXT("Public API returns correct damage state count"),
        Builder->GetRegisteredDamagePartCount(),
        1
    );

    return true;
}

// ------------------------------------------------------------
// RemovePartSynchronization
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineBuilderRemovePartSynchronizationTest,
    "MachineBuilder.Integration.RemovePartSynchronization",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineBuilderRemovePartSynchronizationTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineBuilderIntegrationTestHelpers;

    FTestWorld TestWorld;

    AMachineBuilderActor* Builder = TestWorld.SpawnBuilder();

    if (!TestNotNull(TEXT("Builder spawned"), Builder))
    {
        return false;
    }

    UMachinePartDefinition* Definition = CreatePartDefinition();

    FString Error;
    FGuid NodeID;

    if (!TestTrue(
        TEXT("Part added"),
        Builder->AddPart(
            Definition,
            FTransform::Identity,
            NodeID,
            Error)))
    {
        AddError(Error);
        return false;
    }

    if (!TestTrue(
        TEXT("Part removed"),
        Builder->RemovePart(NodeID, Error)))
    {
        AddError(Error);
        return false;
    }

    TestEqual(
        TEXT("Graph is empty"),
        Builder->GetMachineGraph()->GetNodeCount(),
        0
    );

    TestEqual(
        TEXT("Damage states are empty"),
        Builder->GetMachineDamage()->GetRegisteredPartCount(),
        0
    );

    TestEqual(
        TEXT("No registered visual components remain"),
        CountVisualComponents(Builder),
        0
    );

    FMachinePartDamageState State;

    TestFalse(
        TEXT("Removed damage state cannot be retrieved"),
        Builder->GetPartDamageState(NodeID, State)
    );

    TestFalse(
        TEXT("Repeated removal rejected"),
        Builder->RemovePart(NodeID, Error)
    );

    // Verify public API after part removal.

    TestEqual(
        TEXT("Public API reports zero parts"),
        Builder->GetPartCount(),
        0
    );

    TestEqual(
        TEXT("Public API reports zero connections"),
        Builder->GetConnectionCount(),
        0
    );

    TestFalse(
        TEXT("Public API confirms part removal"),
        Builder->HasPart(NodeID)
    );

    TestEqual(
        TEXT("Public API reports zero damage states"),
        Builder->GetRegisteredDamagePartCount(),
        0
    );

    return true;
}

// ------------------------------------------------------------
// AddPartRollback
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineBuilderAddPartRollbackTest,
    "MachineBuilder.Integration.AddPartRollback",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineBuilderAddPartRollbackTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineBuilderIntegrationTestHelpers;

    FTestWorld TestWorld;

    AMachineBuilderActor* Builder = TestWorld.SpawnBuilder();

    if (!TestNotNull(TEXT("Builder spawned"), Builder))
    {
        return false;
    }

    UMachinePartDefinition* Definition = CreatePartDefinition();

    // Invalid configuration for the runtime damage system.
    Definition->DamageProfile.bUseImpactAngle = false;
    Definition->DamageProfile.bCanRicochet = true;

    FString Error;
    FGuid NodeID;

    // Confirm the definition passes initial validation,
    // so the test can exercise the damage registration rollback.
    if (!TestTrue(
        TEXT("Initial definition validation succeeds"),
        Definition->ValidateDefinition(Error)))
    {
        AddError(Error);
        return false;
    }

    TestFalse(
        TEXT("Part creation rejected"),
        Builder->AddPart(
            Definition,
            FTransform::Identity,
            NodeID,
            Error
        )
    );

    TestFalse(
        TEXT("Failed creation returns invalid NodeID"),
        NodeID.IsValid()
    );

    TestFalse(
        TEXT("Error message returned"),
        Error.IsEmpty()
    );

    TestEqual(
        TEXT("No graph nodes remain"),
        Builder->GetMachineGraph()->GetNodeCount(),
        0
    );

    TestEqual(
        TEXT("No damage states remain"),
        Builder->GetMachineDamage()->GetRegisteredPartCount(),
        0
    );

    TestEqual(
        TEXT("No visual components remain"),
        CountVisualComponents(Builder),
        0
    );

    // Verify that the builder remains usable after failure.
    Definition->DamageProfile.bCanRicochet = false;

    if (!TestTrue(
        TEXT("Valid part can be added after rollback"),
        Builder->AddPart(
            Definition,
            FTransform::Identity,
            NodeID,
            Error)))
    {
        AddError(Error);
        return false;
    }

    TestEqual(
        TEXT("Graph recovered correctly"),
        Builder->GetMachineGraph()->GetNodeCount(),
        1
    );

    TestEqual(
        TEXT("Damage system recovered correctly"),
        Builder->GetMachineDamage()->GetRegisteredPartCount(),
        1
    );

    TestEqual(
        TEXT("Visual system recovered correctly"),
        CountVisualComponents(Builder),
        1
    );

    return true;
}


// ------------------------------------------------------------
// ApplyPartDamage
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineBuilderApplyPartDamageTest,
    "MachineBuilder.Integration.ApplyPartDamage",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineBuilderApplyPartDamageTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineBuilderIntegrationTestHelpers;

    FTestWorld TestWorld;
    AMachineBuilderActor* Builder = TestWorld.SpawnBuilder();

    if (!TestNotNull(TEXT("Builder spawned"), Builder))
    {
        return false;
    }

    UMachinePartDefinition* Definition = CreatePartDefinition();

    FString Error;
    FGuid NodeID;

    if (!TestTrue(
        TEXT("Part added"),
        Builder->AddPart(
            Definition,
            FTransform::Identity,
            NodeID,
            Error)))
    {
        AddError(Error);
        return false;
    }

    FMachineDamageRequest Request;

    Request.NodeID = NodeID;
    Request.DamageType = EMachineDamageType::Penetration;
    Request.RawDamage = 30.0f;
    Request.bHasImpactData = false;

    FMachineDamageResult Result;

    if (!TestTrue(
        TEXT("Damage applied"),
        Builder->ApplyPartDamage(Request, Result, Error)))
    {
        AddError(Error);
        return false;
    }

    TestEqual(
        TEXT("Previous durability"),
        Result.PreviousDurability,
        100.0f
    );

    TestEqual(
        TEXT("Applied damage"),
        Result.AppliedDamage,
        30.0f
    );

    TestEqual(
        TEXT("New durability"),
        Result.NewDurability,
        70.0f
    );

    TestTrue(
        TEXT("Stage changed"),
        Result.bStageChanged
    );

    TestTrue(
        TEXT("New stage is Light"),
        Result.NewStage == EMachineDamageStage::Light
    );

    FMachinePartDamageState State;

    if (!TestTrue(
        TEXT("Damage state retrieved"),
        Builder->GetPartDamageState(NodeID, State)))
    {
        return false;
    }

    TestEqual(
        TEXT("Runtime durability synchronized"),
        State.CurrentDurability,
        70.0f
    );

    return true;
}

// ------------------------------------------------------------
// VisualDamageSynchronization
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineBuilderVisualDamageSynchronizationTest,
    "MachineBuilder.Integration.VisualDamageSynchronization",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineBuilderVisualDamageSynchronizationTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineBuilderIntegrationTestHelpers;

    FTestWorld TestWorld;
    AMachineBuilderActor* Builder = TestWorld.SpawnBuilder();

    if (!TestNotNull(TEXT("Builder spawned"), Builder))
    {
        return false;
    }

    UMachinePartDefinition* Definition = CreatePartDefinition();

    if (!TestNotNull(TEXT("Pristine mesh"), Definition->Mesh.Get()) ||
        !TestNotNull(TEXT("Light mesh"), Definition->LightDamageMesh.Get()) ||
        !TestNotNull(TEXT("Heavy mesh"), Definition->HeavyDamageMesh.Get()) ||
        !TestNotNull(TEXT("Destroyed mesh"), Definition->DestroyedMesh.Get()))
    {
        return false;
    }

    FString Error;
    FGuid NodeID;

    if (!TestTrue(
        TEXT("Part added"),
        Builder->AddPart(
            Definition,
            FTransform::Identity,
            NodeID,
            Error)))
    {
        AddError(Error);
        return false;
    }

    TArray<UMachinePartVisualComponent*> Visuals;

    Builder->GetComponents<UMachinePartVisualComponent>(
        Visuals
    );

    if (!TestEqual(
        TEXT("One visual component"),
        Visuals.Num(),
        1))
    {
        return false;
    }

    UMachinePartVisualComponent* Visual = Visuals[0];

    if (!TestNotNull(TEXT("Visual exists"), Visual))
    {
        return false;
    }

    const FTransform OriginalTransform =
        Visual->GetComponentTransform();

    TestTrue(
        TEXT("Initial stage is Pristine"),
        Visual->GetDamageStage() ==
            EMachineDamageStage::Pristine
    );

    TestTrue(
        TEXT("Initial mesh is Pristine mesh"),
        Visual->GetStaticMesh() == Definition->Mesh.Get()
    );

    struct FExpectedDamageStep
    {
        float Damage;
        EMachineDamageStage Stage;
        UStaticMesh* ExpectedMesh;
    };

    const FExpectedDamageStep Steps[] =
    {
        {
            25.0f,
            EMachineDamageStage::Light,
            Definition->LightDamageMesh.Get()
        },
        {
            25.0f,
            EMachineDamageStage::Heavy,
            Definition->HeavyDamageMesh.Get()
        },
        {
            50.0f,
            EMachineDamageStage::Destroyed,
            Definition->DestroyedMesh.Get()
        }
    };

    for (const FExpectedDamageStep& Step : Steps)
    {
        FMachineDamageRequest Request;

        Request.NodeID = NodeID;
        Request.DamageType = EMachineDamageType::Penetration;
        Request.RawDamage = Step.Damage;
        Request.bHasImpactData = false;

        FMachineDamageResult Result;

        if (!TestTrue(
            TEXT("Damage applied"),
            Builder->ApplyPartDamage(Request, Result, Error)))
        {
            AddError(Error);
            return false;
        }

        TestTrue(
            TEXT("Runtime damage stage matches expected stage"),
            Result.NewStage == Step.Stage
        );

        TestTrue(
            TEXT("Visual damage stage synchronized"),
            Visual->GetDamageStage() == Step.Stage
        );

        TestTrue(
            TEXT("Correct damage mesh selected"),
            Visual->GetStaticMesh() == Step.ExpectedMesh
        );

        TestTrue(
            TEXT("Component transform preserved"),
            Visual->GetComponentTransform().Equals(
                OriginalTransform
            )
        );

        TestEqual(
            TEXT("Visual component count preserved"),
            CountVisualComponents(Builder),
            1
        );
    }

    return true;
}

// ------------------------------------------------------------
// PartIsolation
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineBuilderPartIsolationTest,
    "MachineBuilder.Integration.PartIsolation",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineBuilderPartIsolationTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineBuilderIntegrationTestHelpers;

    FTestWorld TestWorld;
    AMachineBuilderActor* Builder = TestWorld.SpawnBuilder();

    if (!TestNotNull(TEXT("Builder spawned"), Builder))
    {
        return false;
    }

    UMachinePartDefinition* Definition = CreatePartDefinition();

    FString Error;
    FGuid NodeA;
    FGuid NodeB;

    if (!TestTrue(
        TEXT("Part A added"),
        Builder->AddPart(
            Definition,
            FTransform::Identity,
            NodeA,
            Error)))
    {
        AddError(Error);
        return false;
    }

    if (!TestTrue(
        TEXT("Part B added"),
        Builder->AddPart(
            Definition,
            FTransform(FVector(200.0, 0.0, 0.0)),
            NodeB,
            Error)))
    {
        AddError(Error);
        return false;
    }

    TestTrue(
        TEXT("Parts have unique NodeIDs"),
        NodeA != NodeB
    );

    FMachineDamageRequest Request;

    Request.NodeID = NodeA;
    Request.DamageType = EMachineDamageType::Penetration;
    Request.RawDamage = 60.0f;

    FMachineDamageResult Result;

    if (!TestTrue(
        TEXT("Part A damaged"),
        Builder->ApplyPartDamage(Request, Result, Error)))
    {
        AddError(Error);
        return false;
    }

    FMachinePartDamageState StateA;
    FMachinePartDamageState StateB;

    if (!TestTrue(
        TEXT("State A retrieved"),
        Builder->GetPartDamageState(NodeA, StateA)) ||
        !TestTrue(
        TEXT("State B retrieved"),
        Builder->GetPartDamageState(NodeB, StateB)))
    {
        return false;
    }

    TestEqual(
        TEXT("Part A durability"),
        StateA.CurrentDurability,
        40.0f
    );

    TestEqual(
        TEXT("Part B durability unchanged"),
        StateB.CurrentDurability,
        100.0f
    );

    TestTrue(
        TEXT("Part A is Heavy"),
        StateA.DamageStage == EMachineDamageStage::Heavy
    );

    TestTrue(
        TEXT("Part B remains Pristine"),
        StateB.DamageStage == EMachineDamageStage::Pristine
    );

    TestEqual(
        TEXT("Both graph nodes remain"),
        Builder->GetMachineGraph()->GetNodeCount(),
        2
    );

    TestEqual(
        TEXT("Both visual components remain"),
        CountVisualComponents(Builder),
        2
    );

    // Verify public API with multiple machine parts.

    TestEqual(
        TEXT("Public API reports two parts"),
        Builder->GetPartCount(),
        2
    );

    TestEqual(
        TEXT("Public API reports two damage states"),
        Builder->GetRegisteredDamagePartCount(),
        2
    );

    TestTrue(
        TEXT("Public API confirms Part A exists"),
        Builder->HasPart(NodeA)
    );

    TestTrue(
        TEXT("Public API confirms Part B exists"),
        Builder->HasPart(NodeB)
    );

    return true;
}

// ------------------------------------------------------------
// ActorIsolation
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineBuilderActorIsolationTest,
    "MachineBuilder.Integration.ActorIsolation",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineBuilderActorIsolationTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineBuilderIntegrationTestHelpers;

    FTestWorld TestWorld;

    AMachineBuilderActor* BuilderA = TestWorld.SpawnBuilder();
    AMachineBuilderActor* BuilderB = TestWorld.SpawnBuilder();

    if (!TestNotNull(TEXT("Builder A spawned"), BuilderA) ||
        !TestNotNull(TEXT("Builder B spawned"), BuilderB))
    {
        return false;
    }

    UMachinePartDefinition* Definition = CreatePartDefinition();

    FString Error;
    FGuid NodeA;
    FGuid NodeB;

    if (!TestTrue(
        TEXT("Machine A part added"),
        BuilderA->AddPart(
            Definition,
            FTransform::Identity,
            NodeA,
            Error)))
    {
        AddError(Error);
        return false;
    }

    if (!TestTrue(
        TEXT("Machine B part added"),
        BuilderB->AddPart(
            Definition,
            FTransform(FVector(1000.0, 0.0, 0.0)),
            NodeB,
            Error)))
    {
        AddError(Error);
        return false;
    }

    FMachineDamageRequest Request;

    Request.NodeID = NodeA;
    Request.DamageType = EMachineDamageType::Penetration;
    Request.RawDamage = 100.0f;

    FMachineDamageResult Result;

    if (!TestTrue(
        TEXT("Machine A part destroyed"),
        BuilderA->ApplyPartDamage(Request, Result, Error)))
    {
        AddError(Error);
        return false;
    }

    TestFalse(
        TEXT("Machine B rejects Machine A NodeID"),
        BuilderB->ApplyPartDamage(Request, Result, Error)
    );

    FMachinePartDamageState StateA;
    FMachinePartDamageState StateB;

    if (!TestTrue(
        TEXT("Machine A state retrieved"),
        BuilderA->GetPartDamageState(NodeA, StateA)) ||
        !TestTrue(
        TEXT("Machine B state retrieved"),
        BuilderB->GetPartDamageState(NodeB, StateB)))
    {
        return false;
    }

    TestEqual(
        TEXT("Machine A part durability"),
        StateA.CurrentDurability,
        0.0f
    );

    TestEqual(
        TEXT("Machine B part durability unchanged"),
        StateB.CurrentDurability,
        100.0f
    );

    TestTrue(
        TEXT("Machine A part destroyed"),
        StateA.DamageStage == EMachineDamageStage::Destroyed
    );

    TestTrue(
        TEXT("Machine B part remains Pristine"),
        StateB.DamageStage == EMachineDamageStage::Pristine
    );

    return true;
}

// ------------------------------------------------------------
// DestroyedPartPersistence
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineBuilderDestroyedPartPersistenceTest,
    "MachineBuilder.Integration.DestroyedPartPersistence",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineBuilderDestroyedPartPersistenceTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineBuilderIntegrationTestHelpers;

    FTestWorld TestWorld;
    AMachineBuilderActor* Builder = TestWorld.SpawnBuilder();

    if (!TestNotNull(TEXT("Builder spawned"), Builder))
    {
        return false;
    }

    UMachinePartDefinition* Definition = CreatePartDefinition();

    FString Error;
    FGuid NodeID;

    if (!TestTrue(
        TEXT("Part added"),
        Builder->AddPart(
            Definition,
            FTransform::Identity,
            NodeID,
            Error)))
    {
        AddError(Error);
        return false;
    }

    FMachineDamageRequest Request;

    Request.NodeID = NodeID;
    Request.DamageType = EMachineDamageType::Penetration;
    Request.RawDamage = 500.0f;

    FMachineDamageResult Result;

    if (!TestTrue(
        TEXT("Destructive damage applied"),
        Builder->ApplyPartDamage(Request, Result, Error)))
    {
        AddError(Error);
        return false;
    }

    TestEqual(
        TEXT("Durability clamped to zero"),
        Result.NewDurability,
        0.0f
    );

    TestTrue(
        TEXT("Part destroyed"),
        Result.bPartDestroyed
    );

    TestNotNull(
        TEXT("Destroyed part remains in graph"),
        Builder->GetMachineGraph()->FindNode(NodeID)
    );

    TestTrue(
        TEXT("Destroyed part remains registered"),
        Builder->GetMachineDamage()->IsPartRegistered(NodeID)
    );

    TestEqual(
        TEXT("Destroyed visual remains"),
        CountVisualComponents(Builder),
        1
    );

    if (!TestTrue(
        TEXT("Repeated damage accepted"),
        Builder->ApplyPartDamage(Request, Result, Error)))
    {
        AddError(Error);
        return false;
    }

    TestEqual(
        TEXT("No additional durability lost"),
        Result.AppliedDamage,
        0.0f
    );

    TestFalse(
        TEXT("Destroyed stage does not change again"),
        Result.bStageChanged
    );

    if (!TestTrue(
        TEXT("Destroyed part can be explicitly removed"),
        Builder->RemovePart(NodeID, Error)))
    {
        AddError(Error);
        return false;
    }

    TestEqual(
        TEXT("Graph empty after removal"),
        Builder->GetMachineGraph()->GetNodeCount(),
        0
    );

    TestEqual(
        TEXT("Damage states empty after removal"),
        Builder->GetMachineDamage()->GetRegisteredPartCount(),
        0
    );

    TestEqual(
        TEXT("Visuals empty after removal"),
        CountVisualComponents(Builder),
        0
    );

    return true;
}

// ------------------------------------------------------------
// RejectInvalidDamage
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineBuilderRejectInvalidDamageTest,
    "MachineBuilder.Integration.RejectInvalidDamage",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineBuilderRejectInvalidDamageTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineBuilderIntegrationTestHelpers;

    FTestWorld TestWorld;
    AMachineBuilderActor* Builder = TestWorld.SpawnBuilder();

    if (!TestNotNull(TEXT("Builder spawned"), Builder))
    {
        return false;
    }

    UMachinePartDefinition* Definition = CreatePartDefinition();

    FString Error;
    FGuid NodeID;

    if (!TestTrue(
        TEXT("Part added"),
        Builder->AddPart(
            Definition,
            FTransform::Identity,
            NodeID,
            Error)))
    {
        AddError(Error);
        return false;
    }

    FMachineDamageRequest Request;
    FMachineDamageResult Result;

    Request.NodeID = NodeID;
    Request.DamageType = EMachineDamageType::Penetration;
    Request.RawDamage = -50.0f;

    TestFalse(
        TEXT("Negative damage rejected"),
        Builder->ApplyPartDamage(Request, Result, Error)
    );

    TestFalse(
        TEXT("Negative damage returns error"),
        Error.IsEmpty()
    );

    Request.RawDamage = 0.0f;

    TestFalse(
        TEXT("Zero damage rejected"),
        Builder->ApplyPartDamage(Request, Result, Error)
    );

    Request.RawDamage = 50.0f;
    Request.NodeID.Invalidate();

    TestFalse(
        TEXT("Invalid NodeID rejected"),
        Builder->ApplyPartDamage(Request, Result, Error)
    );

    Request.NodeID = FGuid::NewGuid();

    TestFalse(
        TEXT("Unknown NodeID rejected"),
        Builder->ApplyPartDamage(Request, Result, Error)
    );

    FMachinePartDamageState State;

    if (!TestTrue(
        TEXT("Original state retrieved"),
        Builder->GetPartDamageState(NodeID, State)))
    {
        return false;
    }

    TestEqual(
        TEXT("Durability remains unchanged"),
        State.CurrentDurability,
        100.0f
    );

    TestTrue(
        TEXT("Part remains Pristine"),
        State.DamageStage == EMachineDamageStage::Pristine
    );

    TestEqual(
        TEXT("Graph remains unchanged"),
        Builder->GetMachineGraph()->GetNodeCount(),
        1
    );

    TestEqual(
        TEXT("Visual component count unchanged"),
        CountVisualComponents(Builder),
        1
    );

    TArray<UMachinePartVisualComponent*> Visuals;

    Builder->GetComponents<UMachinePartVisualComponent>(
        Visuals
    );

    if (TestEqual(TEXT("One visual exists"), Visuals.Num(), 1))
    {
        TestTrue(
            TEXT("Visual stage remains Pristine"),
            Visuals[0]->GetDamageStage() ==
                EMachineDamageStage::Pristine
        );

        TestTrue(
            TEXT("Original mesh preserved"),
            Visuals[0]->GetStaticMesh() ==
                Definition->Mesh.Get()
        );
    }

    return true;
}



// ------------------------------------------------------------
// DamageEvents
// ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMachineBuilderDamageEventsTest,
    "MachineBuilder.Integration.DamageEvents",
    EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::EngineFilter
)

bool FMachineBuilderDamageEventsTest::RunTest(
    const FString& Parameters
)
{
    using namespace MachineBuilderIntegrationTestHelpers;

    FTestWorld TestWorld;

    AMachineBuilderActor* Builder =
        TestWorld.SpawnBuilder();

    if (!TestNotNull(TEXT("Builder spawned"), Builder))
    {
        return false;
    }

    UMachinePartDefinition* Definition =
        CreatePartDefinition();

    FString Error;
    FGuid NodeID;

    if (!TestTrue(
        TEXT("Part added"),
        Builder->AddPart(
            Definition,
            FTransform::Identity,
            NodeID,
            Error)))
    {
        AddError(Error);
        return false;
    }

    TStrongObjectPtr<UMachineDamageEventTestListener> Listener(
        NewObject<UMachineDamageEventTestListener>(
            GetTransientPackage()
        )
    );

    if (!TestNotNull(
        TEXT("Event listener created"),
        Listener.Get()))
    {
        return false;
    }

    // Bind all damage events.

    Builder->OnPartDamaged.AddDynamic(
        Listener.Get(),
        &UMachineDamageEventTestListener::HandleDamaged
    );

    Builder->OnPartDamageStageChanged.AddDynamic(
        Listener.Get(),
        &UMachineDamageEventTestListener::HandleStageChanged
    );

    Builder->OnPartDestroyed.AddDynamic(
        Listener.Get(),
        &UMachineDamageEventTestListener::HandleDestroyed
    );

    Builder->OnPartRicochet.AddDynamic(
        Listener.Get(),
        &UMachineDamageEventTestListener::HandleRicochet
    );

    FMachineDamageRequest Request;

    Request.NodeID = NodeID;
    Request.DamageType = EMachineDamageType::Penetration;
    Request.RawDamage = 25.0f;
    Request.bHasImpactData = false;

    FMachineDamageResult Result;

    // Apply four damage requests.

    for (int32 Index = 0; Index < 4; ++Index)
    {
        if (!TestTrue(
            TEXT("Damage applied"),
            Builder->ApplyPartDamage(
                Request,
                Result,
                Error)))
        {
            AddError(Error);
            return false;
        }
    }

    // Verify event counts.

    TestEqual(
        TEXT("Damaged event count"),
        Listener->DamagedCount,
        4
    );

    TestEqual(
        TEXT("Stage changed event count"),
        Listener->StageChangedCount,
        3
    );

    TestEqual(
        TEXT("Destroyed event count"),
        Listener->DestroyedCount,
        1
    );

    TestEqual(
        TEXT("No ricochet events"),
        Listener->RicochetCount,
        0
    );

    // Verify exact event order.

    const TArray<EMachineDamageTestEvent> ExpectedOrder =
    {
        EMachineDamageTestEvent::Damaged,
        EMachineDamageTestEvent::StageChanged,

        EMachineDamageTestEvent::Damaged,
        EMachineDamageTestEvent::StageChanged,

        EMachineDamageTestEvent::Damaged,

        EMachineDamageTestEvent::Damaged,
        EMachineDamageTestEvent::StageChanged,
        EMachineDamageTestEvent::Destroyed
    };

    TestTrue(
        TEXT("Damage events broadcast in correct order"),
        Listener->EventOrder == ExpectedOrder
    );

    TestEqual(
        TEXT("Every event contains a damage result"),
        Listener->EventResults.Num(),
        ExpectedOrder.Num()
    );

    for (const FMachineDamageResult& EventResult :
        Listener->EventResults)
    {
        TestTrue(
            TEXT("Event contains correct NodeID"),
            EventResult.NodeID == NodeID
        );
    }

    if (Listener->EventResults.Num() > 0)
    {
        const FMachineDamageResult& FinalEvent =
            Listener->EventResults.Last();

        TestEqual(
            TEXT("Destroyed event durability"),
            FinalEvent.NewDurability,
            0.0f
        );

        TestTrue(
            TEXT("Destroyed event reports destruction"),
            FinalEvent.bPartDestroyed
        );
    }

    // Additional damage must not repeat destruction events.

    Listener->Reset();

    if (!TestTrue(
        TEXT("Repeated damage accepted"),
        Builder->ApplyPartDamage(
            Request,
            Result,
            Error)))
    {
        AddError(Error);
        return false;
    }

    TestEqual(
        TEXT("No repeated events after destruction"),
        Listener->EventOrder.Num(),
        0
    );

    // Invalid requests must not emit events.

    Request.RawDamage = -25.0f;

    TestFalse(
        TEXT("Invalid damage rejected"),
        Builder->ApplyPartDamage(
            Request,
            Result,
            Error)
    );

    TestEqual(
        TEXT("Invalid request emitted no events"),
        Listener->EventOrder.Num(),
        0
    );

    // --------------------------------------------------------
    // Ricochet event test
    // --------------------------------------------------------

    UMachinePartDefinition* RicochetDefinition =
        CreatePartDefinition();

    RicochetDefinition->DamageProfile.bUseImpactAngle = true;
    RicochetDefinition->DamageProfile.bCanRicochet = true;

    RicochetDefinition->DamageProfile.RicochetAngleDegrees =
        70.0f;

    RicochetDefinition->DamageProfile.RicochetDamageMultiplier =
        0.05f;

    FGuid RicochetNodeID;

    if (!TestTrue(
        TEXT("Ricochet test part added"),
        Builder->AddPart(
            RicochetDefinition,
            FTransform(FVector(200.0, 0.0, 0.0)),
            RicochetNodeID,
            Error)))
    {
        AddError(Error);
        return false;
    }

    Listener->Reset();

    Request.NodeID = RicochetNodeID;
    Request.RawDamage = 100.0f;
    Request.bHasImpactData = true;

    Request.ImpactDirection =
        FVector(1.0, 0.0, -0.1);

    Request.ImpactNormal =
        FVector(0.0, 0.0, 1.0);

    if (!TestTrue(
        TEXT("Ricochet damage applied"),
        Builder->ApplyPartDamage(
            Request,
            Result,
            Error)))
    {
        AddError(Error);
        return false;
    }

    TestTrue(
        TEXT("Result reports ricochet"),
        Result.bRicochet
    );

    TestEqual(
        TEXT("One damaged event"),
        Listener->DamagedCount,
        1
    );

    TestEqual(
        TEXT("One ricochet event"),
        Listener->RicochetCount,
        1
    );

    TestEqual(
        TEXT("No stage change"),
        Listener->StageChangedCount,
        0
    );

    TestEqual(
        TEXT("No destruction"),
        Listener->DestroyedCount,
        0
    );

    const TArray<EMachineDamageTestEvent> RicochetOrder =
    {
        EMachineDamageTestEvent::Damaged,
        EMachineDamageTestEvent::Ricochet
    };

    TestTrue(
        TEXT("Correct ricochet event order"),
        Listener->EventOrder == RicochetOrder
    );

    TestTrue(
        TEXT("Ricochet damage equals five"),
        FMath::IsNearlyEqual(
            Result.AppliedDamage,
            5.0f
        )
    );

    TestTrue(
        TEXT("Remaining durability equals ninety-five"),
        FMath::IsNearlyEqual(
            Result.NewDurability,
            95.0f
        )
    );

    if (Listener->EventResults.Num() > 0)
    {
        const FMachineDamageResult& RicochetEvent =
            Listener->EventResults.Last();

        TestTrue(
            TEXT("Ricochet event contains correct NodeID"),
            RicochetEvent.NodeID == RicochetNodeID
        );

        TestTrue(
            TEXT("Ricochet event contains ricochet flag"),
            RicochetEvent.bRicochet
        );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS


#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Data/MachineDataTypes.h"

#include "MachineDamageEventTestListener.generated.h"

UENUM()
enum class EMachineDamageTestEvent : uint8
{
    Damaged,
    StageChanged,
    Destroyed,
    Ricochet
};

UCLASS()
class UMachineDamageEventTestListener : public UObject
{
    GENERATED_BODY()

public:

    TArray<EMachineDamageTestEvent> EventOrder;

    TArray<FMachineDamageResult> EventResults;

    int32 DamagedCount = 0;
    int32 StageChangedCount = 0;
    int32 DestroyedCount = 0;
    int32 RicochetCount = 0;

    UFUNCTION()
    void HandleDamaged(
        const FMachineDamageResult& DamageResult
    )
    {
        ++DamagedCount;

        EventOrder.Add(
            EMachineDamageTestEvent::Damaged
        );

        EventResults.Add(DamageResult);
    }

    UFUNCTION()
    void HandleStageChanged(
        const FMachineDamageResult& DamageResult
    )
    {
        ++StageChangedCount;

        EventOrder.Add(
            EMachineDamageTestEvent::StageChanged
        );

        EventResults.Add(DamageResult);
    }

    UFUNCTION()
    void HandleDestroyed(
        const FMachineDamageResult& DamageResult
    )
    {
        ++DestroyedCount;

        EventOrder.Add(
            EMachineDamageTestEvent::Destroyed
        );

        EventResults.Add(DamageResult);
    }

    UFUNCTION()
    void HandleRicochet(
        const FMachineDamageResult& DamageResult
    )
    {
        ++RicochetCount;

        EventOrder.Add(
            EMachineDamageTestEvent::Ricochet
        );

        EventResults.Add(DamageResult);
    }

    void Reset()
    {
        EventOrder.Reset();
        EventResults.Reset();

        DamagedCount = 0;
        StageChangedCount = 0;
        DestroyedCount = 0;
        RicochetCount = 0;
    }
};

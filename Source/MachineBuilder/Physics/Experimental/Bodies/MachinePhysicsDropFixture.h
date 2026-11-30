#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MachinePhysicsDropFixture.generated.h"

class UBoxComponent;

// Experimental single-body control fixture. Not a production machine actor.
UCLASS(NotBlueprintable)
class MACHINEBUILDER_API AMachinePhysicsDropFixture : public AActor
{
    GENERATED_BODY()
public:
    AMachinePhysicsDropFixture();
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    UPROPERTY(VisibleAnywhere, Category="Physics Lab")
    TObjectPtr<UBoxComponent> Floor;
    UPROPERTY(VisibleAnywhere, Category="Physics Lab")
    TObjectPtr<UBoxComponent> Body;
    float Elapsed = 0.0f;
    FVector RestSample = FVector::ZeroVector;
    bool bRestSample = false;
};

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GhostSpawnPoint.generated.h"

class AGhostBase;
class ATargetPoint;

// Place one per content map. The server GameMode creates the configured ghost.
UCLASS()
class GOCLEAN_API AGhostSpawnPoint : public AActor
{
    GENERATED_BODY()
public:
    AGhostSpawnPoint();

    UPROPERTY(EditAnywhere, Category="Ghost Spawn")
    TSubclassOf<AGhostBase> GhostClass;

    UPROPERTY(EditAnywhere, Category="Ghost Spawn")
    FName InitialZoneId = NAME_None;

    UPROPERTY(EditAnywhere, Category="Ghost Spawn")
    TArray<TObjectPtr<ATargetPoint>> PatrolPoints;
};

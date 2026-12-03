#include "GEnemy/GhostSpawnPoint.h"
#include "GEnemy/Base/GhostBase.h"
#include "Engine/TargetPoint.h"
#include "Components/SceneComponent.h"

AGhostSpawnPoint::AGhostSpawnPoint()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

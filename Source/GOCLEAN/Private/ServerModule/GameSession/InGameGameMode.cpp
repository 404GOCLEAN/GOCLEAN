// Fill out your copyright notice in the Description page of Project Settings.


#include "ServerModule/GameSession/InGameGameMode.h"

#include "ServerModule/GameSession/PlayerSessionState.h"
#include "ServerModule/GameSession/GameSessionInstance.h"

#include "GCharacter/GOCLEANPlayerController.h"
#include "GCharacter/GOCLEANCharacter.h"
#include "GEnemy/GhostSpawnPoint.h"
#include "GEnemy/Base/GhostBase.h"
#include "GEnemy/GhostAIController.h"
#include "GMapSystem/Server/GMapManager.h"
#include "Engine/TargetPoint.h"
#include "EngineUtils.h"
#include "TimerManager.h"

AInGameGameMode::AInGameGameMode()
{
    GameStateClass = AInGameGameState::StaticClass();

    PlayerStateClass = APlayerSessionState::StaticClass();

    bUseSeamlessTravel = true;
}


// ==============
// BeginPlay
// =============

void AInGameGameMode::BeginPlay()
{
    Super::BeginPlay();

    InitializeGame();
    if (!HasAuthority()) return;

    int32 PointCount = 0;
    for (TActorIterator<AGhostSpawnPoint> It(GetWorld()); It; ++It)
    {
        GhostSpawnPoint = *It;
        ++PointCount;
    }
    if (PointCount == 0) return; // Existing maps keep their placed ghosts.
    if (PointCount != 1)
    {
        UE_LOG(LogTemp, Error, TEXT("[GhostSpawn] Expected one spawn point, found %d."), PointCount);
        return;
    }
    for (TActorIterator<AGhostBase> It(GetWorld()); It; ++It)
    {
        UE_LOG(LogTemp, Warning, TEXT("[GhostSpawn] Existing ghost %s; skipping dynamic spawn."), *It->GetName());
        return;
    }
    GhostSpawnDeadline = GetWorld()->GetTimeSeconds() + 60.0;
    GetWorldTimerManager().SetTimer(GhostSpawnRetryTimer, this,
        &AInGameGameMode::TrySpawnGhost, 0.25f, true);
}


// ================
// Initialize
// ================

void AInGameGameMode::InitializeGame()
{
    InitializeGameState();
    InitializePlayers();
}


void AInGameGameMode::InitializeGameState()
{
    AInGameGameState* IGS = GetInGameState();

    if (!IGS)
        return;


    UGameSessionInstance* GI = GetGameInstance<UGameSessionInstance>();


    if (GI)
    {
        // =====================
        // Contract
        // =====================

        IGS->SetSelectedContractId(GI->GetPendingContractId());


        // =====================
        // Vending
        // =====================

        IGS->InitializeVendingStock(GI->GetPendingVendingItemIds(), VendingItemDataTable);
    }


    IGS->SetGamePhase(EGamePhase::Cleaning);

    IGS->SetGhostState(EGhostState::Normal);

    IGS->SetExorcismState(EExorcismState::None);

    // IGS->SetSpiritualGauge(100.f);
    IGS->SetRestGauge(0.f);

    IGS->SetExorcismProgress(0.f);

    IGS->SetExtractionTimeRemaining(0.f);

    IGS->SetFinalRewardMoney(0);
}


void AInGameGameMode::InitializePlayers()
{
    if (!GameState)
        return;


    for (APlayerState* PS : GameState->PlayerArray)
    {
        APlayerSessionState* PSS = Cast<APlayerSessionState>(PS);

        if (!PSS)
            continue;


        PSS->SetAlive(true);
        PSS->SetEscaped(false);
        PSS->SetReady(false);
    }


    RecalculateAliveSurvivors();
}


// ============
// Start
// ============

void AInGameGameMode::StartGame()
{
    AInGameGameState* IGS = GetInGameState();

    if (!IGS)
        return;


    IGS->SetGamePhase(EGamePhase::Cleaning);
}


// ===========
// Gauge
// ==========

void AInGameGameMode::ChangeSpiritualGauge(float Delta)
{
    AInGameGameState* IGS = GetInGameState();

    if (!IGS)
        return;


    IGS->AddSpiritualGauge(Delta);


    CheckExorcismCondition();
}


void AInGameGameMode::ChangeRestGauge(float Delta)
{
    AInGameGameState* IGS = GetInGameState();

    if (!IGS)
        return;


    IGS->AddRestGauge(Delta);
}


void AInGameGameMode::ChangeExorcismProgress(float Delta)
{
    AInGameGameState* IGS = GetInGameState();

    if (!IGS)
        return;


    IGS->AddExorcismProgress(Delta);


    if (IGS->GetExorcismProgress() >= 100.f)
    {
        StartExtractionPhase();
    }
}


// =================
// Exorcism
// ==================

void AInGameGameMode::CheckExorcismCondition()
{
    AInGameGameState* IGS = GetInGameState();

    if (!IGS)
        return;


    if (IGS->GetGamePhase() != EGamePhase::Cleaning)
    {
        return;
    }


    // [lkh Edit] 2026-10-14
    if (IGS->GetRemainingSpiritualGaugePercent() <= 20.f)
    {
        StartExorcismPhase();
    }
}


void AInGameGameMode::StartExorcismPhase()
{
    AInGameGameState* IGS = GetInGameState();

    if (!IGS)
        return;


    IGS->SetGamePhase(EGamePhase::Exorcism);

    IGS->SetExorcismState(EExorcismState::InProgress);
}


// ===================
// Extraction
// ==================

void AInGameGameMode::StartExtractionPhase()
{
    AInGameGameState* IGS = GetInGameState();

    if (!IGS || bGameFinished)
        return;

    // 중복 실행 방지
    if (IGS->GetGamePhase() == EGamePhase::Extraction || IGS->GetGamePhase() == EGamePhase::End)
        return;

    IGS->SetExorcismState(EExorcismState::Success);
    IGS->SetGamePhase(EGamePhase::Extraction);

    IGS->SetExtractionTimeRemaining(60.f);

    // 1초마다 카운트다운 실행
    GetWorldTimerManager().SetTimer(
        ExtractionTimerHandle,
        this,
        &AInGameGameMode::UpdateExtractionCountdown,
        1.0f,
        true
    );

    UE_LOG(LogTemp, Warning, TEXT("[Extraction] Countdown started: 60 seconds"));
}


// ===================
// Player Death
// ==================

void AInGameGameMode::EliminatePlayer(AController* Controller)
{
    APlayerSessionState* PSS = GetPlayerSessionState(Controller);

    if (!PSS)
        return;


    if (!PSS->IsAlive())
        return;


    PSS->SetAlive(false);


    RecalculateAliveSurvivors();


    /*
     * TODO: 
     * Controller 관전 상태 전환
     * 장비 Drop
     */


    CheckGameEndCondition();
}


// ==================
// Player Escape
// =================

void AInGameGameMode::EscapePlayer(AController* Controller)
{
    APlayerSessionState* PSS = GetPlayerSessionState(Controller);

    if (!PSS)
        return;


    if (!PSS->IsAlive())
        return;


    if (PSS->HasEscaped())
        return;


    PSS->SetEscaped(true);


    /*
     * Alive는 true 유지
     *
     * 살아서 탈출했다는 의미:
     *
     * Alive   = true
     * Escaped = true
     */


    CheckGameEndCondition();
}


// ==============
// Alive
// =============

void AInGameGameMode::RecalculateAliveSurvivors()
{
    AInGameGameState* IGS = GetInGameState();

    if (!IGS || !GameState)
        return;


    int32 AliveCount = 0;


    for (APlayerState* PS : GameState->PlayerArray)
    {
        const APlayerSessionState* PSS = Cast<APlayerSessionState>(PS);

        if (!PSS)
            continue;


        if (PSS->IsAlive())
        {
            ++AliveCount;
        }
    }


    IGS->SetAliveSurvivorCount(
        AliveCount
    );
}


// ================
// Game End
// ===============

void AInGameGameMode::CheckGameEndCondition()
{
    if (bGameFinished)
        return;


    AInGameGameState* IGS =
        GetInGameState();

    if (!IGS)
        return;


    // 전멸
    if (IGS->GetAliveSurvivorCount() <= 0)
    {
        FinishGame(false);
        return;
    }


    // Extraction 중 살아있는 플레이어가 모두 탈출했는지 검사
     

    if (IGS->GetGamePhase() == EGamePhase::Extraction)
    {
        bool bAllFinished = true;


        for (APlayerState* PS : GameState->PlayerArray)
        {
            const APlayerSessionState* PSS = Cast<APlayerSessionState>(PS);

            if (!PSS)
                continue;


            if (PSS->IsAlive()
                && !PSS->HasEscaped())
            {
                bAllFinished = false;
                break;
            }
        }


        if (bAllFinished)
        {
            FinishGame(true);
        }
    }
}


void AInGameGameMode::FinishGame(bool bSuccess)
{
    if (bGameFinished)
        return;

    AInGameGameState* IGS = GetInGameState();

    if (!IGS)
        return;

    bGameFinished = true;

    GetWorldTimerManager().ClearTimer(ExtractionTimerHandle);

    IGS->SetGameSuccessful(bSuccess);
    IGS->SetGamePhase(EGamePhase::End);

    IGS->SetGamePhase(EGamePhase::End);

    UE_LOG(LogTemp, Warning, TEXT("[GameEnd] Finished. Success=%s"), bSuccess ? TEXT("true") : TEXT("false"));

    // 모든 플레이어에게 결과 UI 표시
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        AGOCLEANPlayerController* PC = Cast<AGOCLEANPlayerController>(It->Get());

        if (!IsValid(PC))
            continue;

        PC->Client_ShowResultUI();
    }
}


// ====================
// Login / Logout
// ===================

void AInGameGameMode::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);

    // 추후 재접속 기능 구현 시 사용
}


void AInGameGameMode::Logout(AController* Exiting)
{
    // 필요한 시스템에 넘길 경우 여기서 처리

    Super::Logout(Exiting);

    RecalculateAliveSurvivors();
    CheckGameEndCondition();
}


// =============
// Helper
// ============

AInGameGameState* AInGameGameMode::GetInGameState() const
{
    return GetGameState<AInGameGameState>();
}


UClass* AInGameGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{

    if (!IsValid(InController))
    {
        return Super::GetDefaultPawnClassForController_Implementation(InController);
    }


    const APlayerSessionState* PSS = InController->GetPlayerState<APlayerSessionState>();


    if (!IsValid(PSS))
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT(
                "[InGameSpawn] " 
                "PlayerSessionState is null"
            )
        );

        return Super::GetDefaultPawnClassForController_Implementation(InController);
    }


    const EPlayerCharacterType CharacterType = PSS->GetCharacterType();


    TSubclassOf<APawn> PawnClass;


    switch (CharacterType)
    {
    case EPlayerCharacterType::Character01:

        PawnClass = Character01PawnClass;
        break;


    case EPlayerCharacterType::Character02:

        PawnClass = Character02PawnClass;
        break;


    case EPlayerCharacterType::Character03:

        PawnClass = Character03PawnClass;
        break;


    case EPlayerCharacterType::Character04:

        PawnClass = Character04PawnClass;
        break;


    default:

        UE_LOG(
            LogTemp,
            Error,
            TEXT(
                "[InGameSpawn] "
                "CharacterType is None or invalid. "
                "Player=%s, Seat=%d, Type=%d"
            ),
            *PSS->GetPlayerName(),
            PSS->GetSeatIndex(),
            static_cast<int32>(CharacterType)
        );

        return Super::GetDefaultPawnClassForController_Implementation(InController);
    }


    if (!PawnClass)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT(
                "[InGameSpawn] "
                "Pawn class is not assigned. Type=%d"
            ),
            static_cast<int32>(CharacterType)
        );

        return Super::GetDefaultPawnClassForController_Implementation(InController);
    }


    UE_LOG(
        LogTemp,
        Warning,
        TEXT(
            "[InGameSpawn] "
            "Player=%s, Seat=%d, Type=%d, Class=%s"
        ),
        *PSS->GetPlayerName(),
        PSS->GetSeatIndex(),
        static_cast<int32>(CharacterType),
        *GetNameSafe(PawnClass.Get())
    );


    return PawnClass.Get();
}

void AInGameGameMode::UpdateExtractionCountdown()
{
    AInGameGameState* IGS = GetInGameState();

    if (!IGS || bGameFinished)
    {
        GetWorldTimerManager().ClearTimer(ExtractionTimerHandle);
        return;
    }

    const float RemainingTime = FMath::Max(0.f, IGS->GetExtractionTimeRemaining() - 1.f);

    IGS->SetExtractionTimeRemaining(RemainingTime);

    if (RemainingTime <= 0.f)
    {
        GetWorldTimerManager().ClearTimer(ExtractionTimerHandle);

        UE_LOG(LogTemp, Warning, TEXT("[Extraction] Time expired. Finishing game."));

        // 제한시간 종료
        FinishGame(true);
    }
}


void AInGameGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorldTimerManager().ClearTimer(GhostSpawnRetryTimer);
    Super::EndPlay(EndPlayReason);
}

void AInGameGameMode::TrySpawnGhost()
{
    if (!HasAuthority() || bGhostSpawnCompleted) return;
    if (GetWorld()->GetTimeSeconds() >= GhostSpawnDeadline)
    {
        GetWorldTimerManager().ClearTimer(GhostSpawnRetryTimer);
        UE_LOG(LogTemp, Error, TEXT("[GhostSpawn] Player readiness timed out; ghost was not spawned."));
        return;
    }
    if (!GameState || GameState->PlayerArray.IsEmpty()) return;
    int32 ReadyPlayers = 0;
    for (APlayerState* State : GameState->PlayerArray)
    {
        if (!IsValid(State) || State->IsOnlyASpectator()) continue;
        APlayerSessionState* PS = Cast<APlayerSessionState>(State);
        if (!PS) return;
        AGOCLEANCharacter* Pawn = Cast<AGOCLEANCharacter>(PS->GetPawn());
        APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
        if (!IsValid(Pawn) || !Pawn->HasActorBegunPlay() || !PC ||
            !PC->HasClientLoadedCurrentWorld() || !PS->IsAlive()) return;
        ++ReadyPlayers;
    }
    if (ReadyPlayers == 0) return;
    // Include controllers still travelling, whose Pawn/PlayerState may not be ready yet.
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* PC = It->Get();
        if (!PC) return;
        APlayerState* PS = PC->PlayerState;
        if (PS && PS->IsOnlyASpectator()) continue;
        if (!PS || !PC->HasClientLoadedCurrentWorld() || !PC->GetPawn()) return;
    }
    GetWorldTimerManager().ClearTimer(GhostSpawnRetryTimer);
    bGhostSpawnCompleted = SpawnGhostFromPoint(GhostSpawnPoint);
}

bool AInGameGameMode::SpawnGhostFromPoint(AGhostSpawnPoint* Point)
{
    UGMapManager* Map = GetWorld()->GetSubsystem<UGMapManager>();
    if (!IsValid(Point) || !Point->GhostClass || !Map ||
        !Map->GetZoneData(Point->InitialZoneId) || Point->PatrolPoints.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("[GhostSpawn] Missing class, valid initial zone, or patrol points."));
        return false;
    }
    for (ATargetPoint* Patrol : Point->PatrolPoints)
    {
        if (!IsValid(Patrol) || Patrol->GetWorld() != GetWorld())
        {
            UE_LOG(LogTemp, Error, TEXT("[GhostSpawn] Invalid patrol point."));
            return false;
        }
    }
    const FTransform Transform = Point->GetActorTransform();
    AGhostBase* Ghost = GetWorld()->SpawnActorDeferred<AGhostBase>(Point->GhostClass,
        Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
    if (!Ghost)
    {
        UE_LOG(LogTemp, Error, TEXT("[GhostSpawn] Spawn failed at %s."), *Transform.GetLocation().ToString());
        return false;
    }
    Ghost->SetReplicates(true);
    Ghost->SetReplicateMovement(true);
    Ghost->AIControllerClass = AGhostAIController::StaticClass();
    Ghost->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    Ghost->PatrolPoints.Reset();
    for (ATargetPoint* Patrol : Point->PatrolPoints) Ghost->PatrolPoints.Add(Patrol);
    UGameplayStatics::FinishSpawningActor(Ghost, Transform);
    if (!IsValid(Ghost)) return false;
    if (!Cast<AGhostAIController>(Ghost->GetController()))
    {
        UE_LOG(LogTemp, Error, TEXT("[GhostSpawn] Ghost AI possession failed."));
        Ghost->Destroy();
        return false;
    }
    Map->GhostEnteredZone(Point->InitialZoneId, Ghost);
    SpawnedGhost = Ghost;
    UE_LOG(LogTemp, Log, TEXT("[GhostSpawn] Spawned %s in %s."),
        *Ghost->GetName(), *Point->InitialZoneId.ToString());
    return true;
}

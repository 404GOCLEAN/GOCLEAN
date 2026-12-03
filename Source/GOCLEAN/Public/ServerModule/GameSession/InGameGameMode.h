// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "ServerModule/GameSession/GameSessionMode.h"
#include "ServerModule/GameSession/InGameGameState.h"
#include "InGameGameMode.generated.h"

class APlayerSessionState;
class UDataTable;
class AGhostBase;
class AGhostSpawnPoint;

/**
 * 
 */
UCLASS()
class GOCLEAN_API AInGameGameMode : public AGameSessionMode
{
	GENERATED_BODY()
	
public:

    AInGameGameMode();


    // ===============
    // Game Flow
    // ==============

    UFUNCTION(BlueprintCallable, Category = "Game|Flow")
    void StartGame();

    void StartExorcismPhase();

    void StartExtractionPhase();

    void FinishGame(bool bSuccess);


    // ===========
    // Gauge
    // =========

    void ChangeSpiritualGauge(float Delta);

    void ChangeRestGauge(float Delta);

    void ChangeExorcismProgress(float Delta);


    // ===============
    // Player
    // ==============

    void EliminatePlayer(AController* Controller);

    void EscapePlayer(AController* Controller);

    void RecalculateAliveSurvivors();


protected:

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    UPROPERTY(Transient)
    TObjectPtr<AGhostBase> SpawnedGhost;
    UPROPERTY(Transient)
    TObjectPtr<AGhostSpawnPoint> GhostSpawnPoint;
    bool bGhostSpawnCompleted = false;
    double GhostSpawnDeadline = 0.0;
    FTimerHandle GhostSpawnRetryTimer;
    void TrySpawnGhost();
    bool SpawnGhostFromPoint(AGhostSpawnPoint* Point);

protected:

    virtual void PostLogin(APlayerController* NewPlayer) override;

    virtual void Logout(AController* Exiting) override;


    void InitializeGame();

    void InitializePlayers();

    void InitializeGameState();


    // ===============
    // Condition
    // ===============

    void CheckExorcismCondition();

    void CheckGameEndCondition();


    // =============
    // Helper
    // ============

    AInGameGameState* GetInGameState() const;


    virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;

private:

    bool bGameFinished = false;

    // Extraction Countdown
    FTimerHandle ExtractionTimerHandle;

    void UpdateExtractionCountdown();

    // =================
    // Vending
    // =================

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "InGame|Vending", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UDataTable> VendingItemDataTable;


    // =================
    // Player Character
    // =================

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "InGame|Character", meta = (AllowPrivateAccess = "true"))
    TSubclassOf<APawn> Character01PawnClass;


    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "InGame|Character", meta = (AllowPrivateAccess = "true"))
    TSubclassOf<APawn> Character02PawnClass;


    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "InGame|Character", meta = (AllowPrivateAccess = "true"))
    TSubclassOf<APawn> Character03PawnClass;


    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "InGame|Character", meta = (AllowPrivateAccess = "true"))
    TSubclassOf<APawn> Character04PawnClass;
};

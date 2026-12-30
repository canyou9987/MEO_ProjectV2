// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "MEO_ProjectV2/Character/MEOMonsterBase.h"
#include "MEOTrainingDummy.generated.h"

class USphereComponent;
class UPrimitiveComponent;
struct FHitResult;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
    FOnMEODummyDamageRecorded,
    float, TotalDamage,
    float, LastHitDamage,
    float, CurrentDPS
);

UCLASS()
class MEO_PROJECTV2_API AMEOTrainingDummy : public AMEOMonsterBase
{
	GENERATED_BODY()

public:
    AMEOTrainingDummy();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    //  허수아비 강제 초기화 (근접 UI 버튼에서 호출 가능)
    UFUNCTION(BlueprintCallable, Category = "MEO|Dummy")
    void ResetDummy();

    //  스텟 UI/위젯 조회용 Getter
    UFUNCTION(BlueprintPure, Category = "MEO|Dummy")
    float GetTotalDamage() const { return TotalDamage; }

    UFUNCTION(BlueprintPure, Category = "MEO|Dummy")
    float GetLastHitDamage() const { return LastHitDamage; }

    UFUNCTION(BlueprintPure, Category = "MEO|Dummy")
    float GetCurrentDPS() const { return CurrentDPS; }

    UFUNCTION(BlueprintPure, Category = "MEO|Dummy")
    float GetElapsedCombatTime() const { return ElapsedCombatTime; }

    UPROPERTY(BlueprintAssignable, Category = "MEO|Dummy|Events")
    FOnMEODummyDamageRecorded OnDummyDamageRecorded;

protected:
    //  불사 처리: 사망하지 않고 체력/ES를 즉시 풀 회복
    virtual void HandleDeath(AActor* KillerActor) override;

    //  StatComponent::OnHealthChanged / OnEnergyShieldChanged 바인딩용
    UFUNCTION()
    void HandleHealthChanged(float CurrentValue, float MaxValue);

    UFUNCTION()
    void HandleEnergyShieldChanged(float CurrentValue, float MaxValue);

    //  플레이어 접근/이탈 시 머리 위 상호작용 UI 표시용 오버랩 콜백
    UFUNCTION()
    void OnInteractSphereBeginOverlap(
        UPrimitiveComponent* OverlappedComponent,
        AActor* OtherActor,
        UPrimitiveComponent* OtherComp,
        int32 OtherBodyIndex,
        bool bFromSweep,
        const FHitResult& SweepResult
    );

    UFUNCTION()
    void OnInteractSphereEndOverlap(
        UPrimitiveComponent* OverlappedComponent,
        AActor* OtherActor,
        UPrimitiveComponent* OtherComp,
        int32 OtherBodyIndex
    );

    //  BP 연동 훅
    UFUNCTION(BlueprintImplementableEvent, Category = "MEO|Dummy")
    void BP_OnDummyHit(float DamageAmount, float TotalDmg, float DPS);

    UFUNCTION(BlueprintImplementableEvent, Category = "MEO|Dummy")
    void BP_OnDummyReset();

    UFUNCTION(BlueprintImplementableEvent, Category = "MEO|Dummy")
    void BP_OnInteractionProximityChanged(bool bInRange, AActor* PlayerActor);

    //  근접 상호작용 UI 트리거 스피어
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USphereComponent> InteractProximitySphere = nullptr;

    //  마지막 피격 후 자동 리셋까지 대기 시간 (초)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|Dummy")
    float CombatResetDelay = 5.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|Dummy")
    float InteractProximityRadius = 260.0f;

    //  계측 데이터 (복제 지원)
    UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Dummy|Metrics")
    float TotalDamage = 0.0f;

    UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Dummy|Metrics")
    float LastHitDamage = 0.0f;

    UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Dummy|Metrics")
    float CurrentDPS = 0.0f;

    UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Dummy|Metrics")
    float ElapsedCombatTime = 0.0f;

private:
    void RecordDamageDelta(float DamageDelta);
    void HandleAutoResetTimer();
    void RefillDummyResource();

    bool bInCombat = false;
    bool bIsRefillingInternally = false;

    float PrevHealth = 0.0f;
    float PrevEnergyShield = 0.0f;
    double CombatStartTime = 0.0;

    FTimerHandle TimerHandle_AutoReset;
};

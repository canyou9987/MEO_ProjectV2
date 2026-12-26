// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "MEO_ProjectV2/Character/MEOCharacterBase.h"
#include "MEO_ProjectV2/DataStruct/MEOCombatTypes.h"
#include "MEO_ProjectV2/DataStruct/MEOItemTypes.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOMonsterBase.generated.h"

class UDataTable;

//  캐릭터 진영 구분 (투사체 및 범위 공격 아군 오사 방지용)
UENUM(BlueprintType)
enum class EMEOCharacterFaction : uint8
{
    Player,
    Enemy,
    Neutral
};

//  몬스터 등급 구분 (스탯 스케일링, 맵 클리어 조건 및 루트 드랍 희귀도 가중치 연동)
UENUM(BlueprintType)
enum class EMEOMonsterRarity : uint8
{
    Normal,
    Magic,
    Rare,
    UniqueBoss
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
    FOnMEOMonsterLootDropped,
    AMEOMonsterBase*, DeadMonster,
    FVector, DropLocation,
    const TArray<FMEOInventoryItemInstance>&, DroppedItems
);
//  FMEOInventoryItemInstance은 MEOItemTypes에 있지않고 MEODataTypes에 있다...


UCLASS()
class MEO_PROJECTV2_API AMEOMonsterBase : public AMEOCharacterBase
{
	GENERATED_BODY()

public:
    AMEOMonsterBase();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
    //------------------------------------------------------------------------
    //  [몬스터 초기화 및 AI 전투 제어 API (Behavior Tree Task / AIController 호출)]
    //------------------------------------------------------------------------

    //  몬스터 레벨 및 등급에 맞춰 기본 스탯과 스킬 소켓을 초기화
    UFUNCTION(BlueprintCallable, Category = "MEO|Monster")
    virtual void InitializeMonster(int32 InMonsterLevel, EMEOMonsterRarity InRarity);

    //  감지 반경(AggroRadius) 내 가장 가까운 살아있는 플레이어 탐색
    UFUNCTION(BlueprintCallable, Category = "MEO|MonsterAI")
    AActor* FindNearestPlayerTarget();

    //  현재 어그로 타겟을 향해 장착된 스킬(기본 0번 슬룻) 시전 시도
    UFUNCTION(BlueprintCallable, Category = "MEO|MonsterAI")
    bool TryAttackCurrentTarget();

    UFUNCTION(BlueprintCallable, Category = "MEO|MonsterAI")
    void SetAggroTarget(AActor* NewTarget) { CurrentAggroTarget = NewTarget; }

    UFUNCTION(BlueprintPure, Category = "MEO|MonsterAI")
    AActor* GetAggroTarget() const { return CurrentAggroTarget.Get(); }

    UFUNCTION(BlueprintPure, Category = "MEO|Monster")
    EMEOCharacterFaction GetFaction() const { return Faction; }

    UFUNCTION(BlueprintPure, Category = "MEO|Monster")
    EMEOMonsterRarity GetMonsterRarity() const { return MonsterRarity; }

    UFUNCTION(BlueprintPure, Category = "MEO|Monster")
    int32 GetMonsterLevel() const { return MonsterLevel; }

    UFUNCTION(BlueprintPure, Category = "MEO|Monster|Combat")
    float GetAttackRange() const { return MeleeAttackRange; }

    //  루트 아이템 액터 스폰 매니저(GameMode 등)가 구독하는 드랍 이벤트
    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOMonsterLootDropped OnMonsterLootDropped;

    //  재진입 시 InitializeMonster() 이후에 적용할 체력/ES 예약
    void SetPendingRestoreResources(float InHealth, float InEnergyShield);

protected:
    //  스킬 발동 오버라이드: 투사체 스폰 또는 근접 범위 타격 판정
    virtual void HandleSkillExecuted(
        int32 SkillSlotIndex,
        FName ActiveSkillRowName,
        const FMEODamagePacket& PreparedDamagePacket,
        AActor* TargetActor,
        FVector TargetLocation
    ) override;

    //  사망 처리 오버라이드: 맵 진행도 통지 + 루트 드랍 추첨 + 시체 정리 타이머 가동
    virtual void HandleDeath(AActor* KillerActor) override;

    //  근접/범위 공격 전방 오버랩 피격 판정 헬퍼
    void ExecuteMeleeArcHit(const FMEODamagePacket& PreparedDamagePacket);

    //  시체 정리(Destory 또는 풀 반납) 타이머 콜백
    void CleanupDeadMonster();

    //------------------------------------------------------------------------
    //  [몬스터 설정 프로퍼티]
    //------------------------------------------------------------------------

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Monster")
    EMEOCharacterFaction Faction = EMEOCharacterFaction::Enemy;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Monster")
    EMEOMonsterRarity MonsterRarity = EMEOMonsterRarity::Normal;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Monster")
    int32 MonsterLevel = 1;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Monster|Stats")
    float BaseMaxHealth = 120.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Monster|Stats")
    float HealthPerLevel = 35.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Monster|Stats")
    float BaseArmor = 20.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Monster|Combat")
    float AggroRadius = 1200.0f;        //  <- 이거 BB나 BT에 연동시켜야 하는건가?

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Monster|Combat")
    float MeleeAttackRange = 180.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Monster|Combat")
    float MeleeHitRadius = 110.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Monster|Combat")
    float CorpseLifeSpan = 4.0f;

    //  몬스터 기본 공격 스킬 데이터 테이블 행 이름 (DT_ActvieSkills)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Monster|Skills")
    FName DefaultSkillRowName = FName("Monster_BasicAttack");

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Monster|DataTables")
    TObjectPtr<UDataTable> ActiveSkillDataTable = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Monster|DataTables")
    TObjectPtr<UDataTable> SupportGemDataTable = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Monster|DataTables")
    TObjectPtr<UDataTable> LootDropTable = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Monster|DataTables")
    TObjectPtr<UDataTable> ItemBaseDataTable = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Monster|DataTables")
    TObjectPtr<UDataTable> AffixDataTable = nullptr;

private:
    UPROPERTY()
    TWeakObjectPtr<AActor> CurrentAggroTarget;

    FTimerHandle TimerHandle_CorpseCleanup;

    bool bHasPendingRestoreResources = false;
    float PendingRestoreHealth = 0.0f;
    float PendingRestoreEnergyShield = 0.0f;
};

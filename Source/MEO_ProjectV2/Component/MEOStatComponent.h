// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MEO_ProjectV2/DataStruct/MEOCombatTypes.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOStatComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMEOVitalChanged, float, CurrentValue, float, MaxValue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMEOActorDied,AActor*,DeadActor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMEOStateRecalculated);

UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class MEO_PROJECTV2_API UMEOStatComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	// Sets default values for this component's properties
	UMEOStatComponent();

protected:
	// Called when the game starts
	virtual void BeginPlay() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:	
	//  장비 교체 또는 패시브 트리 변경시 호출하여 최종 전투 스텟 재계산
    UFUNCTION(BlueprintCallable, Category = "MEO|Stats")
    void RecalculateAllStats(
        const TMap<EMEOEquipmentSlot, FMEOInventoryItemInstance>& EquippedItems,
        const TArray<FName>& ActivePassiveNodes
    );

    //  데미지 파이프라인 연산 후 차감된 생명력/ES 반영
    UFUNCTION(BlueprintCallable, Category = "MEO|Stats")
    void ApplyMitigatedDamage(float HealthDamage, float EnergyShieldDamage);

    //  생명력/마나/ES 회복 처리
    UFUNCTION(BlueprintCallable, Category = "MEO|Stats")
    void RestoreResources(float HealthRestore, float ManaRestore, float EnergySieldRestore);

    //  1/2번 무기 세트 스왑 시 해당 세트에 귀속된 장비만 스탯에 반영되도록 전환
    UFUNCTION(BlueprintCallable, Category = "MEO|Stats")
    void SetActiveWeaponSet(int32 NewWeaponSetIndex);

    //  공격,방어 통합 스냅샷 반환 (UMEODamageSubsystem의 FMEODamagePacket에 직접 주입용)
    UFUNCTION(BlueprintPure, Category = "MEO|Stats")
    FMEOCombatStatSnapshot GetCombatStatSnapshot() const;

    //  장착 장비 및 패시브에서 합산된 속성별 플랫 추가 피해 풀 반환 (FMEODamagePacket.AddedFlatDamage 주입용)
    UFUNCTION(BlueprintPure, Category = "MEO|Stats")
    FMEODamagePool GetAddedFlatDamagePool() const;

    //  장신구/장갑 등에서 합산된 속성별 플랫 추가 피해 최대치 풀 반환 (타격 시 Min~Max 주사위 롤링용)
    UFUNCTION(BlueprintPure, Category = "MEO|Stats")
    FMEODamagePool GetAddedFlatDamageMaxPool() const;

    UFUNCTION(BlueprintPure, Category = "MEO|Stats")
    const FMEOResourcePool& GetResourcePool() const { return ResourcePool; }

    UFUNCTION(BlueprintPure, Category = "MEO|Stats")
    float GetStatValueByTag(FName StatTag, float DefaultValue = 0.0f)const;

    UFUNCTION(BlueprintPure, Category = "MEO|Stats")
    bool isDead() const { return bIsDead; }

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOVitalChanged OnHealthChanged;

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOVitalChanged OnManaChanged;

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOVitalChanged OnEnergyShieldChanged;

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOActorDied OnActorDied;

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOStateRecalculated OnStateRecalculated;

    //  아이템 베이스 데이터 테이블 등록 (장비 베이스 스탯 및 로컬 접사 연산용)
    UFUNCTION(BlueprintCallable, Category = "MEO|Stats")
    void SetItemBaseDataTable(UDataTable* InItemBaseDataTable);

    UFUNCTION(BlueprintPure, Category = "MEO|Stats")
    static FMEOComputedWeaponStats ComputeWeaponStatsForItem(const FMEOInventoryItemInstance& Item, const FMEOItemBaseRow& BaseRow);

    UFUNCTION(BlueprintPure, Category = "MEO|Stats")
    static FMEOComputedArmorStats ComputeArmorStatsForItem(const FMEOInventoryItemInstance& Item, const FMEOItemBaseRow& BaseRow);

    UFUNCTION(BlueprintPure, Category = "MEO|Stats")
    const FMEOComputedWeaponStats& GetActiveWeaponStats() const { return ActiveWeaponStats; }
    //  추후 무기 말고 방어구,장신구 등등에도 추가예정....?

    //  패시브 트리 데이터 테이블 등록 (활성 노드 스탯 합산용)
    UFUNCTION(BlueprintCallable, Category = "MEO|Stats")
    void SetPassiveTreeDataTable(UDataTable* InPassiveTreeDataTable);

    //  최초 스폰 시 현재 체력/마나/ES를 최대치로 채움
    UFUNCTION(BlueprintCallable, Category = "MEO|Stats")
    void FillResourcesToMax();

    //  레벨 이동 복원 시 잔여 체력/마나/ES를 정확한 값으로 세팅
    UFUNCTION(BlueprintCallable, Category = "MEO|Stats")
    void ApplyRestoredResources(float InHealth, float InMana, float InEnergyShield);

    UFUNCTION(BlueprintCallable, Category = "MEO|Stats")
    void SetImmortal(bool bInImmortal) { bIsImmortal = bInImmortal; }

protected:
    //  초당 기본 마나 회복량 (MaxMana의 비율 또는 고정치)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Stats")
    float BaseManaRegenPercentPerSec = 0.0175f; //  초당 1.75%

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Stats")
    float BaseLifeRegenPerSec = 0.05f;     //  초당 0.05씩 증가??    
    
private:
    UFUNCTION()
    void OnRep_ResourcePool();

    void RebuildStatSnapshotFromTagMap();
    void HandleDeath();

    void HandleResourceRegenTick();
    FTimerHandle RegenTimerHandle;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MEO|Stats", meta = (AllowPrivateAccess = "true"))
    float BaseMaxHealth = 100.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MEO|Stats", meta = (AllowPrivateAccess = "true"))
    float BaseMaxMana = 50.0f;

    UPROPERTY(Replicated,VisibleAnywhere, Category = "MEO|Stats")
    int32 ActiveWeaponSet = 1;

    //  MEOCombatTypes.h 에 정의된 통합 공격/방어 스냅샷 구조체 사용
    UPROPERTY(Replicated, VisibleAnywhere, Category = "MEO|Stats")
    FMEOCombatStatSnapshot CachedStatSnapshot;

    UPROPERTY(ReplicatedUsing = OnRep_ResourcePool, VisibleAnywhere, Category = "MEO|Stats")
    FMEOResourcePool ResourcePool;

    TMap<FName, float> AggregatedTagStats;

    UPROPERTY(Replicated, VisibleAnywhere, Category = "MEO|Stats")
    bool bIsDead = false;

    UPROPERTY()
    TObjectPtr<UDataTable> ItemBaseDataTable = nullptr;

    UPROPERTY()
    TObjectPtr<UDataTable> PassiveTreeDataTable = nullptr;

    UPROPERTY(Replicated, VisibleAnywhere, Category = "MEO|Stats")
    FMEOComputedWeaponStats ActiveWeaponStats;

    float EquipmentComputedArmor = 0.0f;
    float EquipmentComputedEvasion = 0.0f;
    float EquipmentComputedEnergyShield = 0.0f;

    bool bResourceInitialized = false;
    bool bPendingFillToMax = false;

    //  테이블이 준비되지 않았으면 저장해 두었다가 RecalculateAllStats() 직후에 적용할 변수들
    bool bPendingRestoreResources = false;
    float PendingRestoreHealth = 0.0f;
    float PendingRestoreMana = 0.0f;
    float PendingRestoreEnergyShield = 0.0f;

    //  체력이 0이되서 bIsDead가 true로 바뀌지 않도록 불사 플래그 추가
    UPROPERTY(Replicated, VisibleAnywhere, Category = "MEO|Stats")
    bool bIsImmortal = false;
};

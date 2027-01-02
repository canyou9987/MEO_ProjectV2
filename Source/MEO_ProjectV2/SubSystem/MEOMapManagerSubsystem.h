// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MEO_ProjectV2/DataStruct/MEOWorldTypes.h"
#include "MEOMapManagerSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMEOZoneStateChanged, EMEOZoneState, OldState, EMEOZoneState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMEOMapProgressUpdated, const FMEOMapProgressData&, NewProgress);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMEOPortalCountChanged, int32, RemainingPortals);

USTRUCT(BlueprintType)
struct FMEOSavedMonsterState
{
    GENERATED_BODY()

    UPROPERTY()
    bool bIsDead = false;

    UPROPERTY()
    FVector Location = FVector::ZeroVector;

    UPROPERTY()
    FRotator Rotation = FRotator::ZeroRotator;

    UPROPERTY()
    float CurrentHealth = 0.0f;

    UPROPERTY()
    float CurrentEnergyShield = 0.0f;
};
USTRUCT(BlueprintType)
struct FMEOSavedLootItem
{
	GENERATED_BODY()

	UPROPERTY()
	FMEOInventoryItemInstance ItemInstance;

	UPROPERTY()
	FVector Location = FVector::ZeroVector;
};

USTRUCT(BlueprintType)
struct FMEOInteractableSnapshot
{
    GENERATED_BODY()

    UPROPERTY()
    bool bOpened = false;        //  상자, 문, 금고

    UPROPERTY()
    bool bActivated = false;    //  체크포인트, 트리거, 성소

    UPROPERTY()
    bool bCleared = false;      //  금고,웨이브,보스 이벤트 완료 여부
};

USTRUCT(BlueprintType)
struct FMEOMapInstanceSnapshot
{
    GENERATED_BODY()

    UPROPERTY()
    bool bHasSnapshot = false;

    UPROPERTY()
    FName TargetLevelName = NAME_None;

    UPROPERTY()
    TMap<FName, FMEOSavedMonsterState> MonsterStates;

    UPROPERTY()
    FDateTime LastExitUtc = FDateTime::MinValue();

    //  PoE2 스타일 인스턴스 유지 시간 (기본 8분 = 480초)
    UPROPERTY()
    float ExpireSeconds = 480.0f;

    UPROPERTY()
    TArray<FMEOSavedLootItem> GroundLootItems;

    UPROPERTY()
    TMap<FName, FMEOInteractableSnapshot> InteractableStates;

    UPROPERTY()
    bool bHasActiveCheckpoint = false;

    UPROPERTY()
    FVector ActiveCheckpointLocation = FVector::ZeroVector;

    //  마지막 활성화 체크포인트 위치
    UPROPERTY()
    FName LastActiveCheckpointId = NAME_None;
};

UCLASS()
class MEO_PROJECTV2_API UMEOMapManagerSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
    //  경로석(Waystone) 아이템 인스턴스를 소모하여 신규 맵 인스턴스 세션 초기화
    UFUNCTION(BlueprintCallable, Category = "MEO|Map")
    bool InitializeWaystoneSession(
        const FMEOInventoryItemInstance& WaystoneItme,
        FName MapZoneRowName,
        int32 WaystoneTier,
        int32 InitialPortals = 6
    );

    //  맵 스폰 완료 후 전체 희귀 몬스터 수 및 맵 보스 유무 등록
    UFUNCTION(BlueprintCallable, Category = "MEO|Map")
    void RegisterMapObjectives(int32 InTotalRareMonsters, bool bInHasMapBoss);

    //  희귀(Rare) 몬스터 처치 보고 -> 잔여 수 차감 및 클리어 판정
    UFUNCTION(BlueprintCallable, Category = "MEO|Map")
    void NotifyRareMonsterKilled();

    //  맵 보스 처치 보고 -> 클리어 판정
    UFUNCTION(BlueprintCallable, Category = "MEO|Map")
    void NotifyMapBossDefeated();

    //  플레이어 사망/입장 시 포탈 1회 차감 (0 도달 시 Failed 전환)
    UFUNCTION(BlueprintCallable, Category = "MEO|Map")
    bool ConsumePortal();

    //  특정 맵 모디파이어 태그의 누적 수치 조회 (예: 몬스터 치명타/원소 피해 보너스)
    UFUNCTION(BlueprintPure, Category = "MEO|Map")
    float GetAggregatedZoneModifierValue(FName Modifierld)const;

    //  현재 맵의 지역 레벨 + IIQ/IIR 보너스를 합산한 드랍 연산 컨텍스트 생성 헬퍼
    UFUNCTION(BlueprintPure, Category = "MEO|Map")
    FMEOLootGenerationContext BuildLootContextForCurrentZone(float PlayerBonusIIQ = 0.0f, float PlayerBonusIIR = 0.0f)const;

    UFUNCTION(BlueprintPure, Category = "MEO|Map")
    EMEOZoneState GetCurrentZoneState() const { return CurrentZoneState; }

    UFUNCTION(BlueprintPure, Category = "MEO|Map")
    const FMEOWaystoneMapData& GetCurrentMapData() const {return CurrentMapData;}

    UFUNCTION(BlueprintPure, Category = "MEO|Map")
    const FMEOMapProgressData& GetMapProgress() const { return MapProgress; }

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOZoneStateChanged OnZoneStateChanged;

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOMapProgressUpdated OnMapProgressUpdated;

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOPortalCountChanged OnPortalCountChanged;

    //  새 경로석 세션을 열기 전/은신처 초기화 시 이전 세션 데이터 정리
    UFUNCTION(BlueprintCallable, Category = "MEO|Map")
    void ResetSession();

    //  현재 남아있는 포탈 수 조회 (SSOT)
    UFUNCTION(BlueprintPure, Category = "MEO|Map")
    int32 GetRemainingPortals() const { return CurrentMapData.RemainingPortals; }

    //  활성 전투맵 인스턴스가 아직 살아있는지 확인 (만료 시 자동 ResetSession)
    UFUNCTION(BlueprintPure, Category = "MEO|Map")
    bool HasValidActiveInstance() const;

    UFUNCTION(BlueprintCallable, Category = "MEO|Map")
    void SetActiveTargetLevelName(FName InTargetLevelName);

    UFUNCTION(BlueprintCallable, Category = "MEO|Map")
    FName GetActiveTargetLevelName() const { return InstanceSnapshot.TargetLevelName; }

    //  전투맵 이탈 직전 몬스터 상태 스냅샷 저장
    void SaveMonsterStatesSnapshot(const TMap<FName, FMEOSavedMonsterState>& InStates, FName InTargetLevelName);

    //  전투맵 재진입 시 스냅샷 조회
    const FMEOMapInstanceSnapshot& GetInstanceSnapshot() const { return InstanceSnapshot; }

    //  전투맵 이탈 시각 갱신 (UTC 기준)
    void MarkInstanceExitTime();

    //  몬스터 사망 시 즉시 스냅샷에 기록 (시체 Destroy 이후 이탈해도 부활 방지)
    void MarkMonsterDead(FName MonsterFName);

    //  전투맵 이탈 직전 바닥 전리품 스냅샷 교체 저장 (주워간 아이템은 제거되도록 덮어쓰기)
    void SaveGroundLootSnapshot(const TArray<FMEOSavedLootItem>& InLootItem);

    //  인터렉션 오브젝트 상태 스냅샷 저장
    void SaveInteractableState(FName InteractableId, const FMEOInteractableSnapshot& InState);
    //  인터렉션 오브젝트 상태 스냅샷 조회
    bool GetInteractableState(FName InteractableId, FMEOInteractableSnapshot& OutState)const;

    //  체크포인트 활성 위치 조회
    void SetActiveCheckPoint(const FVector& InLocation);

    //  체크포인트 활성 위치 조회
    bool GetActiveCheckPoint(FVector& OutLocation)const;

    //  마지막 활성화 체크포인트 ID설정
    void SetLastActiveCheckpointId(FName InCheckpointId);

    //  마지막 활성화 체크포인트 ID조회
    FName GetLastActiveCheckpointId() const { return InstanceSnapshot.LastActiveCheckpointId; }

private:
    void SetZoneState(EMEOZoneState NewState);

    void EvaluateCompletionCondition();

    UPROPERTY(VisibleAnywhere, Category = "MEO|Map")
    EMEOZoneState CurrentZoneState = EMEOZoneState::Hub;

    UPROPERTY(VisibleAnywhere, Category = "MEO|Map")
    FMEOWaystoneMapData CurrentMapData;

    UPROPERTY(VisibleAnywhere, Category = "MEO|Map")
    FMEOMapProgressData MapProgress;

    UPROPERTY()
    FMEOMapInstanceSnapshot InstanceSnapshot;
};

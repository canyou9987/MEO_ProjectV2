// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOGameMode.generated.h"

class AMEOLootItemActor;
class AMEOMonsterBase;
class AMEOChestActor;
class UDataTable;
class AMEOCheckpointActor;

UCLASS()
class MEO_PROJECTV2_API AMEOGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMEOGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual void BeginPlay() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;

	//	플레이어 캐릭터 사망 시 호출 (경험치 패널티 연산 및 카메라 시점 고정 처리)
	UFUNCTION(BlueprintCallable, Category = "Rule Engine")
	void HandlePlayerDeath(AController* VictimController, AActor* Killer);

	//	신규 플레이어 캐릭터 액터 스폰 및 PlayerState SSOT 데이터 주입
	UFUNCTION(BlueprintCallable, Category = "Rule Engine")
	void RespawnPlayer(APlayerController* TargetController);

	//	맵 포탈 사용 요청 및 잔여 횟수 차감 검증
	UFUNCTION(BlueprintCallable, Category = "Portal System")
	bool RequestPortalUse(APlayerController* Player);

    //  동적 스폰된 몬스터의 드랍 이벤트를 GameMode에 등록
    UFUNCTION(BlueprintCallable, Category = "MEO|Loot")
    void RegisterMonster(AMEOMonsterBase* Monster);

    //  동적 스폰된 상자의 드랍 이벤트를 GameMode에 등록
    UFUNCTION(BlueprintCallable, Category = "MEO|Loot")
    void RegisterChest(AMEOChestActor* Chest);

    //  동적 스폰된 체크포인트에 최근 체크포인트 부활 지점 연동을 GameMode에 등록
    UFUNCTION(BlueprintCallable, Category = "MEO|Checkpoint")
    void RegisterCheckpoint(AMEOCheckpointActor* Checkpoint);

    //  레벨 이동 직전 캐릭터 최시 상태 -> PlayerState 회수 -> GameInstance/디스크 저장
    UFUNCTION(BlueprintCallable, Category = "Portal System")
    void SavePlayerProgressBeforeTravel(APlayerController* Player);

    //  외부에서 GameMode의 데이터 테이블 가져오기 위한 Getter

    //  아이템 베이스 데이터 테이블 Getter
    UDataTable* GetItemBaseDataTable() const { return ItemBaseDataTable; }

    //  접사 데이터 테이블 Getter
    UDataTable* GetAffixDataTable() const { return AffixDataTable; }

    //  패시브 트리 베이스 데이터 테이블 Getter
    UDataTable* GetPassiveTreeDataTable() const { return PassiveTreeDataTable; }

    //  액티브 스킬 데이터 테이블 Getter
    UDataTable* GetActiveSkillDataTable() const { return ActiveSkillDatTable; }

    //  보조젬 데이터 테이블 Getter
    UDataTable* GetSupportGemDataTable() const { return SupportGemDataTable; }

    //  공용 스폰 핼퍼
    void SpawnLootItemsAtLocation(const FVector& DropLocation, const TArray<FMEOInventoryItemInstance>& DroppedItems);
protected:
    //  몬스터 사망 시 전리품 액터 월드 스폰 핸들러
    UFUNCTION()
    void HandleMonsterLootDropped(AMEOMonsterBase* DeadMonster, FVector DropLocation, const TArray<FMEOInventoryItemInstance>& DroppedItems);

    //  상자 드랍 핸들러
    UFUNCTION()
    void HandleChestLootDropped(AMEOChestActor* OpenedChest, FVector DropLocation, const TArray<FMEOInventoryItemInstance>& DroppedItems);

    //  체크포인트 활성화 핸들러,체크포인트 방문하때마다 서브시스템에도 ID 등록
    UFUNCTION()
    void HandleCheckpointActivated(AMEOCheckpointActor* Checkpoint);

	//	맵 인스턴스당 허용되는 최대 포탈 진입 횟수
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Map Rules")
	int32 MaxPortal = 6;

	//	현재 남아있는 포탈 사용 가능 횟수
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Map Rules")
	int32 RemainingPortalUses = 6;

	//	실제 스폰할 플레이어 전투 캐릭터 클래스 (AMEOPlayerCharacter 구현 후 블루프린트 할당)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Classes")
	TSubclassOf<APawn> CombatCharacterClass;

    //  월드 바닥에 스폰할 전리품 액터 클래스 (BP_MEOLootItemActor 할당, 미지정 시 기본 C++ 클래스 사용)
    UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category = "Classes")
    TSubclassOf<AMEOLootItemActor> LootItemActorClass;

    //  인벤토리 및 크래프팅에 주입할 마스터 데이터 테이블
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DataTables")
    TObjectPtr<UDataTable> ItemBaseDataTable = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DataTables")
    TObjectPtr<UDataTable> AffixDataTable = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DataTables")
    TObjectPtr<UDataTable> PassiveTreeDataTable = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DataTables")
    TObjectPtr<UDataTable> ActiveSkillDatTable = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DataTables")
    TObjectPtr<UDataTable> SupportGemDataTable = nullptr;

    //  신규 캐릭터(세이브 없음) 최소 접속 식 지급할 패시브 시작 노드 및 테스트 포인트
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PassiveTree")
    FName StartingPassiveNodeId = FName("Node_Start");

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PassiveTree")
    int32 StartingCommonPassivePoints = 5;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PassiveTree")
    int32 StartingWeaponSetPassivePoints = 2;

    //  신규 캐릭터(세이브 없음) 최초 접속 시 지급할 시작 아이템 RowName 목록
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "StartingItems")
    TArray<FName> StartingItemRowNames;

    //  맵에 부활할수있는 체크포인트가 있는지 확인
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "MEO|Checkpoint")
    bool bHasActiveCheckpoint = false;

    //  마지지막 부활 체크포인트 위치
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "MEO|Checkpoint")
    FTransform LastCheckpointTransform;
};

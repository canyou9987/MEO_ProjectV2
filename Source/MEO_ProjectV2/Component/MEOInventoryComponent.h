// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEO_ProjectV2/DataStruct/MEOItemTypes.h"
#include "MEOInventoryComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMEOInvCompUpdated);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMEOEquipCompUpdated, EMEOEquipmentSlot, ChangedSlot);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMEOWeaponSetCompSwapped, int32, NewWeaponSetIndex);


UCLASS( ClassGroup=(MEO), meta=(BlueprintSpawnableComponent) )
class MEO_PROJECTV2_API UMEOInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	// Sets default values for this component's properties
	UMEOInventoryComponent();

protected:
	// Called when the game starts
	virtual void BeginPlay() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

public:	
	//  마스터 아이템 데이터 테이블 등록(GameMode 또는 Character BeginPlay 에서 주입)
    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    void SetItemBaseDataTable(UDataTable* InItemBaseDataTable);

    //  2D 격자 특정 좌표에 해당 크기의 아이템 배치가 가능한지 충돌 검사
    UFUNCTION(BlueprintPure, Category = "MEO|Inventory")
    bool CanPlaceItemAt(FIntPoint TopLeft, FIntPoint ItemSize, FGuid IgnoreInstanceId = FGuid()) const;

    //  아이템이 들어갈 수 있는지 첫 번째 빈 격자 좌표 탐색 (좌->우,상->하 순회)
    UFUNCTION(BlueprintPure, Category = "MEO|Inventory")
    bool FindFirstAvailableSlot(FIntPoint ItemSize, FIntPoint& OutGridPos) const;

    //  바닥 루딩 또는 보상 아이템을 인벤토리에 추가 (중첩 가능 아이템 자동 합산 포함)
    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    bool TryAddItem(UPARAM(ref) FMEOInventoryItemInstance& InOutItem);

    //  인벤토리 내 아이템 위치 이동
    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    bool MoveInventoryItem(FGuid ItemInstanceId, FIntPoint TargetGridPos);

    //  인벤토리 아이템을 지정 장비 슬룻에 착용 (기존 장비 교체 및 양손무기 규칙 처리)
    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    bool EquipItemFromInventory(FGuid ItemInstanceId, EMEOEquipmentSlot TargetSlot);

    //  착용 중인 장비를 헤제하여 인벤토리 빈 칸으로 복귀
    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    bool UnequipItemToInventory(EMEOEquipmentSlot Slot);

    //  Dual Spec 1번 <-> 2번 무기 세트 스왑
    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    void SwapWeaponSet();

    //  인벤토리 내 화폐 오브를 대상 아이템(인벤토리 또는 장착 슬룻)에 사용하여 크래프팅 실행
    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    bool ApplyCurrencyToItem(FGuid CurrencyInstanceId, FGuid TargetItemInstanceId);

    //  세이브 파일 저장용 인벤토리/장비 데이터 추출
    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    void ExportInventoryForSave(
        TArray<FMEOInventoryItemInstance>& OutInventory,
        TMap<EMEOEquipmentSlot, FMEOInventoryItemInstance>& OutEquipment
    )const;

    //  세이브 파일 로드 시 인벤토리/장비 상태 복원
    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    void RestoreInventoryFromSave(
        TArray<FMEOInventoryItemInstance>& InInventory,
        TMap<EMEOEquipmentSlot, FMEOInventoryItemInstance>& InEquipment
    );

    UFUNCTION(BlueprintPure, Category = "MEO|Inventory")
    const TArray<FMEOInventoryItemInstance>& GetInventoryItems() const { return InventoryItems; }

    UFUNCTION(BlueprintPure, Category = "MEO|Inventory")
    const TMap<EMEOEquipmentSlot, FMEOInventoryItemInstance>& GetEquippedItemsMap() const { return EquippedItemsMap; }

    UFUNCTION(BlueprintPure, Category = "MEO|Inventory")
    int32 GetActiveWeaponSet() const { return ActiveWeaponSet; }

    // 마스터 아이템 및 접사 데이터 테이블 등록
    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    void SetItemDataTables(UDataTable* InItemBaseDataTable, UDataTable* InAffixDataTable);

    //  인벤토리의 젬을 스킬 슬롯으로 옮길 때 해당 아이템만 깔끔하게 빼기 위한 함수 <-ItemInstanceId 를 사용하니깐 다른 종류의 아이템 상호작용 할때도 사용가능? <- 가능
    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    bool ConsumeItemByInstanceId(FGuid ItemInstanceId, FMEOInventoryItemInstance& OutConsumedItem);
    /*
    InstanceId로 찾아서 통째로 빼고 복사본(OutConsumedItem)을 돌려주는 범용 함수라,
    퀘스트 아이템 납품이나 거래/삭제 등에도 그대로 재사용할 수 있습니다.
    (단, 중첩 화폐에서 1개만 뺄 때는 StackCount -= 1 처리가 따로 필요합니다.)
    */
    
    //  UI 갱신용 델리게이트
    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOInvCompUpdated OnInventoryUpdated;

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOEquipCompUpdated OnEquipmentUpdated;

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOWeaponSetCompSwapped OnWeaponSetSwapped;

    //  UI 위젯이 인벤토리 가로/세로 칸 수(12X5)와 아이템 크기(1X3)을 읽을수 있도록 Getter 선언
    UFUNCTION(BlueprintPure, Category = "MEO|Inventory")
    int32 GetGridWidth() const { return GridWidth; }

    UFUNCTION(BlueprintPure, Category = "MEO|Inventory")
    int32 GetGridHeight() const { return GridHeight; }

    UFUNCTION(BlueprintPure, Category = "MEO|Inventory")
    FIntPoint GetItemGridSize(FName ItemBaseRowName) const;

    UFUNCTION(BlueprintPure, Category = "MEO|Inventory")
    EMEOEquipmentSlot GetDefaultEquipSlotForItem(FName ItemBaseRowName) const;

    UFUNCTION(BlueprintPure, Category = "MEO|Inventory")
    UDataTable* GetItemBaseDataTable() const { return ItemBaseDataTable; }

private:
    UFUNCTION()
    void OnRep_InventoryItems();

    UFUNCTION()
    void OnRep_EquippedItems();

    UFUNCTION()
    void OnRep_ActiveWeaponSet();

    void SyncEquippedMapToReplicatedArray();
    void RebuildEquippedMapFromReplicatedArray();
    void NotifyStatsRecalculation();

    int32 GetItemMaxStackSize(FName ItemBaseRowName) const;
    bool IsTwoHandedWeapon(FName ItemBaseRowName)const;
    bool IsSlotCompatibleWithItem(FName ItemBaseRowName,EMEOEquipmentSlot TargetSlot)const;
    EMEOEquipmentSlot GetPairedMainHandSlot(EMEOEquipmentSlot OffHandSlot) const;
    EMEOEquipmentSlot GetPairedOffHandSlot(EMEOEquipmentSlot MainHandSlot) const;

    //  POE2 표준 격자 규격 (가로 12칸 x 세로 5칸)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Inventory", meta = (AllowPrivateAccess = "true"))
    int32 GridWidth = 12;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Inventory", meta = (AllowPrivateAccess = "true"))
    int32 GridHeight = 5;

    UPROPERTY()
    TObjectPtr<UDataTable> ItemBaseDataTable = nullptr;

    //  2D 격자 인벤토리 보관 아이템 배열
    UPROPERTY(ReplicatedUsing = OnRep_InventoryItems, VisibleAnywhere, Category = "MEO|Inventory")
    TArray<FMEOInventoryItemInstance> InventoryItems;

    //  네트워크 복제용 장비 슬룻 배열 (클라이언트에서 EquippedItemsMap으로 재구축)
    UPROPERTY(ReplicatedUsing = OnRep_EquippedItems, VisibleAnywhere, Category = "MEO|Inventory")
    TArray<FMEOEquippedItemEntry> ReplicatedEquippedItems;

    //  서버 및 로컬 조회용 장비 슬룻 맵
    TMap<EMEOEquipmentSlot, FMEOInventoryItemInstance> EquippedItemsMap;

    //  현재 활성화된 무기 세트 (1또는2)
    UPROPERTY(ReplicatedUsing = OnRep_ActiveWeaponSet, VisibleAnywhere, Category = "MEO|Inventory")
    int32 ActiveWeaponSet = 1;

    UPROPERTY()
    TObjectPtr<UDataTable> AffixDataTable = nullptr;
};

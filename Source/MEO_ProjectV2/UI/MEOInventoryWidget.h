// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOInventoryWidget.generated.h"

class UUniformGridPanel;
class UMEOInventoryComponent;
class UMEOInventorySlotWidget;
class UTextBlock;

UCLASS()
class MEO_PROJECTV2_API UMEOInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
    //  캐릭터 스폰/리스폰 시 인벤토리 컴포넌트 델리게이트 바인딩 및 즉시 렌더링
    UFUNCTION(BlueprintCallable, Category = "MEO/UI")
    void BindToInventoryComponent(UMEOInventoryComponent* InInventoryComp);

    //  현재 Inventory 배열을 순회해 12x5 그리드 칸 전체 갱신
    UFUNCTION(BlueprintCallable, Category = "MEO/UI")
    void RefreshInventoryGrid();

    //  화폐 오브 크래프팅 모드 진입/해제/조회
    UFUNCTION(BlueprintCallable, Category = "MEO|Crafting")
    void SelectCurrencyForCrafting(FGuid InCurrencyInstanceId, FName InCurrencyRowName);

    UFUNCTION(BlueprintCallable, Category = "MEO|Crafting")
    void ClearSelectedCurrency();

    UFUNCTION(BlueprintPure, Category = "MEO|Crafting")
    bool HasSelectedCurrency() const { return ActiveCurrencyInstanceId.IsValid(); }

    UFUNCTION(BlueprintPure, Category = "MEO|Crafting")
    FGuid GetSelectedCurrencyId() const { return ActiveCurrencyInstanceId; }

protected:
    //  개별 각자 칸에 생성할 슬룻 위젯 클래스 (WBP_InventorySlot 할당)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|UI")
    TSubclassOf<UMEOInventorySlotWidget> SlotWidgetClass;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UUniformGridPanel> InventoryGridPanel;

    // -------------------------------------------------------------------------
    //  [장비창 17개 슬룻 바인딩 - WBP_Inventory에서 동일한 변수명으로 배치]
    // -------------------------------------------------------------------------
    //  1.  무기 세트 1 & 2 (Dual Spec)
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget>MainHand1SlotWidget;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget>OffHand1SlotWidget;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget>MainHand2SlotWidget;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget>OffHand2SlotWidget;

    //  2.  방어구 4 부위
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget> HelmetSoltWidget;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget> BodyArmorSlotWidget;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget> GlovesSlotWidget;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget> BootsSlotWidget;

    //  3. 장신구 4 부위
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget> AmuletSlotWidget;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget> RingLeftSlotWidget;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget> RingRightSlotWidget;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget> BeltSlotWidget;

    //  4.플라스크 2부위 & 호신부 3부위
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget> HealthFlaskSlotWidget;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget> ManaFlaskSlotWidget;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget> Charm1SlotWidget;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget> Charm2SlotWidget;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget> Charm3SlotWidget;

    //  WBP_Inventory에 추가하면 크래프팅 안내 문구 표시
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> CraftingStatusText;

private:
    void InitializeAllEquipmentsSlots();
    void RegisterEquipmentSlot(EMEOEquipmentSlot SlotType, UMEOInventorySlotWidget* SlotWidget);
    void BuildGridSlotsIfNeeded();

    UFUNCTION()
    void HandleInventoryUpdated();

    UFUNCTION()
    void HandleEquipmentUpdated(EMEOEquipmentSlot ChangedSlot);
    void RefreshEquipmentSlots();

    UPROPERTY()
    TWeakObjectPtr<UMEOInventoryComponent> BoundInventoryComp;

    UPROPERTY()
    TArray<TObjectPtr<UMEOInventorySlotWidget>> SlotWidgets;

    UPROPERTY()
    TMap<EMEOEquipmentSlot, TObjectPtr<UMEOInventorySlotWidget>> EquipmentSlotWidgets;

    int32 CachedWidth = 0;
    int32 CachedHeight = 0;

    FGuid ActiveCurrencyInstanceId;
    FName ActiveCurrencyRowName = NAME_None;
};

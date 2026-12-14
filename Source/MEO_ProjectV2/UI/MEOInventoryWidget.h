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
class UButton;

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
    TObjectPtr<UMEOInventorySlotWidget> HelmetSlotWidget;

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

    //  [선택 사항] 무기 세트 I / II 전환 탭 버튼 (WBP_Inventory 에 배치 시 자동 연결)
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> WeaponSet1Button;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> WeaponSet2Button;

    //  PoE2 스타일 활성/비활성 무기 슬룻 위치 및 크기 (600x460 캔버스 기준, BP에서 미세조정 가능)
    UPROPERTY(EditAnywhere, Category = "MEO|WeaponSetLayOut")
    FVector2D ActiveMainHandPos = FVector2D(25.0f, 45.0f);

    UPROPERTY(EditAnywhere, Category = "MEO|WeaponSetLayOut")
    FVector2D InActiveMainHandPos = FVector2D(0.0f, 60.0f);

    UPROPERTY(EditAnywhere, Category = "MEO|WeaponSetLayOut")
    FVector2D ActiveOffHandPos = FVector2D(475.0f, 45.0f);

    UPROPERTY(EditAnywhere, Category = "MEO|WeaponSetLayOut")
    FVector2D InActiveOffHandPos = FVector2D(530.0f, 60.0f);

    UPROPERTY(EditAnywhere, Category = "MEO|WeaponSetLayOut")
    FVector2D ActiveWeaponSlotSize = FVector2D(100.0f, 200.0f);

    UPROPERTY(EditAnywhere, Category = "MEO|WeaponSetLayOut")
    FVector2D InActiveWeaponSlotSize = FVector2D(70.0f, 150.0f);

private:
    void InitializeAllEquipmentsSlots();
    void RegisterEquipmentSlot(EMEOEquipmentSlot SlotType, UMEOInventorySlotWidget* SlotWidget);
    void BuildGridSlotsIfNeeded();

    UFUNCTION()
    void HandleInventoryUpdated();

    UFUNCTION()
    void HandleEquipmentUpdated(EMEOEquipmentSlot ChangedSlot);
    void RefreshEquipmentSlots();

    UFUNCTION()
    void HandleWeaponSetSwapped(int32 NewWeaponSetIndex);

    UFUNCTION()
    void OnWeaponSet1ButtonClicked();

    UFUNCTION()
    void OnWeaponSet2ButtonClicked();

    void UpdateWeaponSetVisuals(int32 ActiveSet);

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

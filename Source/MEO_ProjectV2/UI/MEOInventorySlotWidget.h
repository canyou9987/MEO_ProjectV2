// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOInventorySlotWidget.generated.h"

class UBorder;
class UTextBlock;
class UMEOItemTooltipWidget;

UCLASS()
class MEO_PROJECTV2_API UMEOInventorySlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
    //  좌표 초기화 (GridX: 0~11, GridY: 0~4)
    void InitSlot(int32 InGridX, int InGridY);

    //  장비 슬룻 초기화
    void InitAsEquipmentSlot(EMEOEquipmentSlot InEquipSlot);

    //  빈 칸 상태로 초기화
    void SetEmptyState();

    //  아이템 점유 상태로 갱신 (bIsOriginCell 이나 true인 좌상단 칸에만 아이템 이름 표시)
    void SetOccupiedState(const FMEOInventoryItemInstance& ItemInstance, bool bIsOriginCell);

    FGuid GetOccupyingItemId() const { return OccupyingItemId; }
    FIntPoint GetGridCoord() const { return FIntPoint(GridX, GridY); }

protected:
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UBorder> SlotBackgroundBorder;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ItemLabelText;

    //  에디터 WBP_InventorySlot에서 지정할 WBP_ItemTooltip 클래스
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Tooltip")
    TSubclassOf<UMEOItemTooltipWidget> TooltipWidgetClass;

private:
    void UpdateHoverTooltip(const FMEOInventoryItemInstance& ItemInstance);

    int32 GridX = 0;
    int32 GridY = 0;
    EMEOEquipmentSlot AssignedEquipSlot = EMEOEquipmentSlot::None;
    FGuid OccupyingItemId;

    UPROPERTY(Transient)
    TObjectPtr<UMEOItemTooltipWidget> CachedTooltipWidget;
};

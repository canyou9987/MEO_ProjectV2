// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/UI/MEOInventorySlotWidget.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"

void UMEOInventorySlotWidget::InitSlot(int32 InGridX, int InGridY)
{
    GridX = InGridX;
    GridY = InGridY;
    SetEmptyState();
}

void UMEOInventorySlotWidget::SetEmptyState()
{
    OccupyingItemId.Invalidate();

    if (SlotBackgroundBorder)
    {
        //  반투명 어두운 빈 칸 배경
        SlotBackgroundBorder->SetBrushColor(FLinearColor(0.08f, 0.08f, 0.10f, 0.75f));  //  <- 칸색깔 하드코딩 박아버리네? 나중에 이미지도 빈칸 이미지가 들어갈수 있는건데 어떻하지?
        // 대답:
        //UBorder::SetBrushColor()는 WBP에서 지정한 빈칸 슬롯 배경 텍스처(Brush Image)를 유지한 채 색조(Tint)만 곱해주는 방식이라 나중에 슬롯 테두리 이미지를 넣어도 그대로 작동합니다.
    }
    if (ItemLabelText)
    {
        ItemLabelText->SetText(FText::GetEmpty());
    }
}

void UMEOInventorySlotWidget::SetOccupiedState(const FMEOInventoryItemInstance& ItemInstance, bool bIsOriginCell)
{
    OccupyingItemId = ItemInstance.InstanceId;

    if (SlotBackgroundBorder)
    {
        //  아이템 점유 칸 강조 배경 (희귀도별 색상 확장이 용이한 구조)
        SlotBackgroundBorder->SetBrushColor(FLinearColor(0.22f, 0.35f, 0.55f, 0.90f));
    }

    if (ItemLabelText)
    {
        if (bIsOriginCell)
        {
            const FString DisplayStr = (ItemInstance.StackCount > 1)
                ? FString::Printf(TEXT("%s (%d)"), *ItemInstance.ItemBaseRowName.ToString(), ItemInstance.StackCount)
                : ItemInstance.ItemBaseRowName.ToString();
            ItemLabelText->SetText(FText::FromString(DisplayStr));
        }
        else
        {
            ItemLabelText->SetText(FText::GetEmpty());
        }
    }
}

//  아이템 갯수와 아이템 이미지를 출력하는건 여기가 아닌가?
/*
    맞습니다, 정확히 이 위젯(UMEOInventorySlotWidget)이 담당하는 영역입니다.
    현재 프로토타입에서는 텍스트(ItemLabelText: Item_IronSword (3))로 개수와 이름을 먼저 출력하도록 잡혀 있고,
    추후 DT_ItemBase(FMEOItemBaseRow)에 UTexture2D* Icon 필드를 추가할 때 여기에
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> ItemIconImage;
    하나 추가해 주시면 됩니다.
*/

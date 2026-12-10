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

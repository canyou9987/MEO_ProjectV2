// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/UI/MEOInventoryWidget.h"
#include "MEO_ProjectV2/UI/MEOInventorySlotWidget.h"
#include "MEO_ProjectV2/Component/MEOInventoryComponent.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"

void UMEOInventoryWidget::BindToInventoryComponent(UMEOInventoryComponent* InInventoryComp)
{
    if (BoundInventoryComp.IsValid())
    {
        BoundInventoryComp->OnInventoryUpdated.RemoveDynamic(this, &UMEOInventoryWidget::HandleInventoryUpdated);
    }
    BoundInventoryComp = InInventoryComp;

    if (BoundInventoryComp.IsValid())
    {
        BoundInventoryComp->OnInventoryUpdated.AddDynamic(this, &UMEOInventoryWidget::HandleInventoryUpdated);
        BuildGridSlotsIfNeeded();
        RefreshInventoryGrid();
    }
}

void UMEOInventoryWidget::RefreshInventoryGrid()
{
    if (!BoundInventoryComp.IsValid() || SlotWidgets.IsEmpty())
    {
        return;
    }

    //  1.모든 칸을 빈 상태로 초기화
    for (UMEOInventorySlotWidget* SlotWidget : SlotWidgets)
    {
        if (SlotWidget)
        {
            SlotWidget->SetEmptyState();
        }
    }

    //  2.인벤토리 내 아이템들의 2D 점유 영역(GridPosition ~ GridPosition + ItemSize)을 순회하며 표시
    const TArray<FMEOInventoryItemInstance>& Items = BoundInventoryComp->GetInventoryItems();
    for (const FMEOInventoryItemInstance& Item : Items)
    {
        if (!Item.IsValid())
        {
            continue;
        }

        const FIntPoint ItemSize = BoundInventoryComp->GetItemGridSize(Item.ItemBaseRowName);
        for (int32 OffsetY = 0; OffsetY < ItemSize.Y; ++OffsetY)
        {
            for (int32 OffsetX = 0; OffsetX < ItemSize.X; ++OffsetX)
            {
                const int32 CellX = Item.GridPosition.X + OffsetX;
                const int32 CellY = Item.GridPosition.Y + OffsetY;
                const int32 FlatIndex = (CellY * CachedWidth) + CellX;

                if (SlotWidgets.IsValidIndex(FlatIndex) && SlotWidgets[FlatIndex])
                {
                    const bool bIsOrigin = (OffsetX == 0 && OffsetY == 0);
                    SlotWidgets[FlatIndex]->SetOccupiedState(Item, bIsOrigin);
                }
            }
        }
    }
}

void UMEOInventoryWidget::BuildGridSlotsIfNeeded()
{
    if (!InventoryGridPanel || !BoundInventoryComp.IsValid())
    {
        return;
    }

    const int32 Width = BoundInventoryComp->GetGridWidth();
    const int32 Height = BoundInventoryComp->GetGridHeight();

    UClass* CreateClass = SlotWidgetClass ? SlotWidgetClass.Get() : UMEOInventorySlotWidget::StaticClass();

    if (SlotWidgets.Num() == (Width * Height) && CachedWidth == Width && CachedHeight == Height)   //  슬룻칸이 아이템이 들어갈 만큼 존재하는가?그리고 캐시한 너비와 높이가 인벤토리에서 가져온 높이와 너비가 맞는가?
    {
        //  행(Y:0~4) x 열(X: 0~11 )순으로 60개 슬룻 배치
        for (int32 Y = 0; Y < Height; ++Y)
        {
            for (int32 X = 0; X < Width; ++X)
            {
                UMEOInventorySlotWidget* NewSlot = CreateWidget<UMEOInventorySlotWidget>(GetOwningPlayer(), CreateClass);
                if (NewSlot)
                {
                    NewSlot->InitSlot(X, Y);
                    if (UUniformGridSlot* GridSlot = InventoryGridPanel->AddChildToUniformGrid(NewSlot, Y, X))
                    {
                        GridSlot->SetHorizontalAlignment(HAlign_Fill);
                        GridSlot->SetVerticalAlignment(VAlign_Fill);
                    }
                    SlotWidgets.Add(NewSlot);
                }
            }
        }
    }
}

void UMEOInventoryWidget::HandleInventoryUpdated()
{
    RefreshInventoryGrid();
}

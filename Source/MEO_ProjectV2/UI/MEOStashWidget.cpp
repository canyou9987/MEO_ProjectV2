// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/UI/MEOStashWidget.h"
#include "MEO_ProjectV2/UI/MEOInventorySlotWidget.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerState.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerController.h"
#include "MEO_ProjectV2/GameMode/MEOHUD.h"
#include "MEO_ProjectV2/Component/MEOInventoryComponent.h"
#include "MEO_ProjectV2/UI/MEOInventoryWidget.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/Button.h"

void UMEOStashWidget::BindToPlayerState(AMEOPlayerState* InPlayerState, UMEOInventoryComponent* InInventoryComp)
{
    if (BoundPlayerState.IsValid())
    {
        BoundPlayerState->OnStashUpdated.RemoveDynamic(this, &UMEOStashWidget::HandleStashUpdated);
    }

    BoundPlayerState = InPlayerState;
    BoundInventoryComp = InInventoryComp;

    if (BoundPlayerState.IsValid())
    {
        BoundPlayerState->OnStashUpdated.AddDynamic(this, &UMEOStashWidget::HandleStashUpdated);
        BuildGridSlotsIfNeeded();
        RefreshStashGrid();
    }
}

void UMEOStashWidget::RefreshStashGrid()
{
    if (!BoundPlayerState.IsValid() || SlotWidgets.IsEmpty())
    {
        return;
    }

    for (UMEOInventorySlotWidget* SlotWidget : SlotWidgets)
    {
        if (SlotWidget)
        {
            SlotWidget->SetEmptyState();
        }
    }

    if (!BoundInventoryComp.IsValid())
    {
        return;
    }

    const UDataTable* ItemBaseDT = BoundInventoryComp->GetItemBaseDataTable();
    const TArray<FMEOInventoryItemInstance>& StashItems = BoundPlayerState->StashItemsData;

    //  창고 안에 있는 아이템 전체를 검사 
    for (const FMEOInventoryItemInstance& Item : StashItems)
    {
        if (!Item.IsValid())
        {
            continue;
        }

        const FIntPoint ItemSize = BoundInventoryComp->GetItemGridSize(Item.ItemBaseRowName);
        //  아이템 사이즈를 인벤토리 슬룻에 할당.
        for (int32 OffsetY = 0; OffsetY < ItemSize.Y; ++OffsetY)
        {
            for (int32 OffsetX = 0; OffsetX < ItemSize.X; ++OffsetX)
            {
                const int32 CellX = Item.GridPosition.X + OffsetX;
                const int32 CellY = Item.GridPosition.Y + OffsetY;

                if (CellX < 0 || CellY < 0 || CellX >= StashGridWidth || CellY >= StashGridHeight)
                {
                    continue;
                }

                const int32 FlatIndex = (CellY * StashGridWidth) + CellX;
                if (SlotWidgets.IsValidIndex(FlatIndex) && SlotWidgets[FlatIndex])
                {
                    const bool bIsOrigin = (OffsetX == 0 && OffsetY == 0);
                    SlotWidgets[FlatIndex]->SetOccupiedState(Item, bIsOrigin, ItemBaseDT);
                }
            }
        }
    }
}

void UMEOStashWidget::NativeConstruct()
{
    Super::NativeConstruct();

    if (CloseButton)
    {
        CloseButton->OnClicked.RemoveDynamic(this, &UMEOStashWidget::OnCloseButtonClicked);
        CloseButton->OnClicked.AddDynamic(this, &UMEOStashWidget::OnCloseButtonClicked);
    }

}

void UMEOStashWidget::BuildGridSlotsIfNeeded()
{
    if (!StashGridPanel)
    {
        return;
    }

    const int32 TotalSlots = StashGridWidth * StashGridHeight;
    if (SlotWidgets.Num() == TotalSlots)
    {
        return;
    }

    StashGridPanel->ClearChildren();
    SlotWidgets.Empty(TotalSlots);

    UClass* CreateClass = SlotWidgetClass ? SlotWidgetClass.Get() : UMEOInventorySlotWidget::StaticClass();

    for (int32 Y = 0; Y < StashGridHeight; ++Y)
    {
        for (int32 X = 0; X < StashGridWidth; ++X)
        {
            UMEOInventorySlotWidget* NewSlot = CreateWidget<UMEOInventorySlotWidget>(GetOwningPlayer(), CreateClass);
            if (NewSlot)
            {
                NewSlot->InitSlot(X, Y);
                NewSlot->SetContainerType(EMEOItemContainerType::Stash);
                if (UUniformGridSlot* GridSlot = StashGridPanel->AddChildToUniformGrid(NewSlot, Y, X))
                {
                    GridSlot->SetHorizontalAlignment(HAlign_Fill);
                    GridSlot->SetVerticalAlignment(VAlign_Fill);
                }
                SlotWidgets.Add(NewSlot);
            }
        }
    }
}

void UMEOStashWidget::HandleStashUpdated()
{
    RefreshStashGrid();
}
void UMEOStashWidget::OnCloseButtonClicked()
{
    if (AMEOPlayerController* PC = Cast<AMEOPlayerController>(GetOwningPlayer()))
    {
        if (AMEOHUD* MEOHUD = PC->GetMEOHUD())
        {
            MEOHUD->SetUIWindowVisibility(EMEOUIWindowType::Stash, false);
        }
    }
}

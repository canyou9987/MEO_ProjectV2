// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/UI/MEOInventoryWidget.h"
#include "MEO_ProjectV2/UI/MEOInventorySlotWidget.h"
#include "MEO_ProjectV2/Component/MEOInventoryComponent.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/TextBlock.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Button.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerController.h"
#include "MEOMapDeviceWidget.h"

void UMEOInventoryWidget::BindToInventoryComponent(UMEOInventoryComponent* InInventoryComp)
{
    if (BoundInventoryComp.IsValid())
    {
        BoundInventoryComp->OnInventoryUpdated.RemoveDynamic(this, &UMEOInventoryWidget::HandleInventoryUpdated);
        BoundInventoryComp->OnEquipmentUpdated.RemoveDynamic(this, &UMEOInventoryWidget::HandleEquipmentUpdated);
        BoundInventoryComp->OnWeaponSetSwapped.RemoveDynamic(this, &UMEOInventoryWidget::HandleWeaponSetSwapped);
    }
    BoundInventoryComp = InInventoryComp;

    InitializeAllEquipmentsSlots();

    if (WeaponSet1Button)
    {
        WeaponSet1Button->OnClicked.RemoveDynamic(this, &UMEOInventoryWidget::OnWeaponSet1ButtonClicked);
        WeaponSet1Button->OnClicked.AddDynamic(this, &UMEOInventoryWidget::OnWeaponSet1ButtonClicked);
    }

    if (WeaponSet2Button)
    {
        WeaponSet2Button->OnClicked.RemoveDynamic(this, &UMEOInventoryWidget::OnWeaponSet2ButtonClicked);
        WeaponSet2Button->OnClicked.AddDynamic(this, &UMEOInventoryWidget::OnWeaponSet2ButtonClicked);
    }

    if (BoundInventoryComp.IsValid())
    {
        BoundInventoryComp->OnInventoryUpdated.AddDynamic(this, &UMEOInventoryWidget::HandleInventoryUpdated);
        BoundInventoryComp->OnEquipmentUpdated.AddDynamic(this, &UMEOInventoryWidget::HandleEquipmentUpdated);
        BoundInventoryComp->OnWeaponSetSwapped.AddDynamic(this, &UMEOInventoryWidget::HandleWeaponSetSwapped);

        BuildGridSlotsIfNeeded();
        RefreshInventoryGrid();
        RefreshEquipmentSlots();
        UpdateWeaponSetVisuals(BoundInventoryComp->GetActiveWeaponSet());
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

    //  선택된 화폐 오브가 소진되어 사라졌으면 크래프팅 모드 자동 해제
    if (ActiveCurrencyInstanceId.IsValid())
    {
        const bool bStillExists = Items.ContainsByPredicate([this](const FMEOInventoryItemInstance& Item)
            {
                return Item.IsValid() && Item.InstanceId == ActiveCurrencyInstanceId && Item.StackCount > 0;
            });

        if (!bStillExists)
        {
            ClearSelectedCurrency();
        }
    }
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
                    SlotWidgets[FlatIndex]->SetOccupiedState(Item, bIsOrigin,BoundInventoryComp->GetItemBaseDataTable());
                }
            }
        }
    }
}

void UMEOInventoryWidget::SelectCurrencyForCrafting(FGuid InCurrencyInstanceId, FName InCurrencyRowName)
{
    ActiveCurrencyInstanceId = InCurrencyInstanceId;
    ActiveCurrencyRowName = InCurrencyRowName;

    if (CraftingStatusText)
    {
        const FString Msg = FString::Printf(TEXT("[크래프팅] %s 선택됨 - 대상 장비 좌클릭 (Shift: 연속 / 우클릭: 취소)"), *InCurrencyRowName.ToString());
        CraftingStatusText->SetText(FText::FromString(Msg));
        CraftingStatusText->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    }

    RefreshInventoryGrid();

}

void UMEOInventoryWidget::ClearSelectedCurrency()
{
    ActiveCurrencyInstanceId.Invalidate();
    ActiveCurrencyRowName = NAME_None;

    if (CraftingStatusText)
    {
        CraftingStatusText->SetVisibility(ESlateVisibility::Collapsed);
    }

    RefreshInventoryGrid();

}

void UMEOInventoryWidget::InitializeAllEquipmentsSlots()
{
    EquipmentSlotWidgets.Empty();

    //  1. 무기 세트 1 & 2
    RegisterEquipmentSlot(EMEOEquipmentSlot::MainHand1,     MainHand1SlotWidget);
    RegisterEquipmentSlot(EMEOEquipmentSlot::OffHand1,      OffHand1SlotWidget);
    RegisterEquipmentSlot(EMEOEquipmentSlot::MainHand2,     MainHand2SlotWidget);
    RegisterEquipmentSlot(EMEOEquipmentSlot::OffHand2,      OffHand2SlotWidget);

    //  2. 방어구 4부위
    RegisterEquipmentSlot(EMEOEquipmentSlot::Helmet,        HelmetSlotWidget);
    RegisterEquipmentSlot(EMEOEquipmentSlot::BodyArmor,     BodyArmorSlotWidget);
    RegisterEquipmentSlot(EMEOEquipmentSlot::Gloves,        GlovesSlotWidget);
    RegisterEquipmentSlot(EMEOEquipmentSlot::Boots,         BootsSlotWidget);

    //  3. 장신구 4부위
    RegisterEquipmentSlot(EMEOEquipmentSlot::Amulet,        AmuletSlotWidget);
    RegisterEquipmentSlot(EMEOEquipmentSlot::RingLeft,      RingLeftSlotWidget);
    RegisterEquipmentSlot(EMEOEquipmentSlot::RingRight,     RingRightSlotWidget);
    RegisterEquipmentSlot(EMEOEquipmentSlot::Belt,          BeltSlotWidget);

    //  4. 플라스크 & 호신부
    RegisterEquipmentSlot(EMEOEquipmentSlot::HealthFlask,   HealthFlaskSlotWidget);
    RegisterEquipmentSlot(EMEOEquipmentSlot::ManaFlask,     ManaFlaskSlotWidget);
    RegisterEquipmentSlot(EMEOEquipmentSlot::Charm1,        Charm1SlotWidget);
    RegisterEquipmentSlot(EMEOEquipmentSlot::Charm2,        Charm2SlotWidget);
    RegisterEquipmentSlot(EMEOEquipmentSlot::Charm3,        Charm3SlotWidget);

}

void UMEOInventoryWidget::RegisterEquipmentSlot(EMEOEquipmentSlot SlotType, UMEOInventorySlotWidget* SlotWidget)
{
    if (!SlotWidget)
    {
        return;
    }

    SlotWidget->SetParentInventoryWidget(this);
    SlotWidget->InitAsEquipmentSlot(SlotType);
    EquipmentSlotWidgets.Add(SlotType, SlotWidget);
}

void UMEOInventoryWidget::BuildGridSlotsIfNeeded()
{
    if (!InventoryGridPanel || !BoundInventoryComp.IsValid())
    {
        return;
    }

    const int32 Width = BoundInventoryComp->GetGridWidth();
    const int32 Height = BoundInventoryComp->GetGridHeight();

    // 이미 동일한 규격(12x5 = 60칸)으로 생성되어 있으면 재생성 스킵
    if (SlotWidgets.Num() == (Width * Height) && CachedWidth == Width && CachedHeight == Height)
    {
        return;
    }

    InventoryGridPanel->ClearChildren();
    SlotWidgets.Empty(Width * Height);
    CachedWidth = Width;
    CachedHeight = Height;

    UClass* CreateClass = SlotWidgetClass ? SlotWidgetClass.Get() : UMEOInventorySlotWidget::StaticClass();

    // 행(Y: 0~4) x 열(X: 0~11) 순으로 60개 슬롯 배치
    for (int32 Y = 0; Y < Height; ++Y)
    {
        for (int32 X = 0; X < Width; ++X)
        {
            UMEOInventorySlotWidget* NewSlot = CreateWidget<UMEOInventorySlotWidget>(GetOwningPlayer(), CreateClass);
            if (NewSlot)
            {
                NewSlot->SetParentInventoryWidget(this);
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

void UMEOInventoryWidget::HandleInventoryUpdated()
{
    RefreshInventoryGrid();
}

void UMEOInventoryWidget::HandleEquipmentUpdated(EMEOEquipmentSlot ChangedSlot)
{
    RefreshEquipmentSlots();
}

void UMEOInventoryWidget::RefreshEquipmentSlots()
{
    if (!BoundInventoryComp.IsValid() || EquipmentSlotWidgets.IsEmpty())
    {
        return;
    }

    const TMap<EMEOEquipmentSlot, FMEOInventoryItemInstance>& EquippedMap = BoundInventoryComp->GetEquippedItemsMap();
    const UDataTable* ItemBaseDT = BoundInventoryComp->GetItemBaseDataTable();

    for (const TPair<EMEOEquipmentSlot, TObjectPtr<UMEOInventorySlotWidget>>& Pair : EquipmentSlotWidgets)
    {
        UMEOInventorySlotWidget* SlotWidget = Pair.Value;
        if (!SlotWidget)
        {
            continue;
        }

        if (const FMEOInventoryItemInstance* EquippedItem = EquippedMap.Find(Pair.Key))
        {
            if (EquippedItem->IsValid())
            {
                SlotWidget->SetOccupiedState(*EquippedItem, true, ItemBaseDT);
                continue;
            }
        }

        SlotWidget->SetEmptyState();
    }
}
void UMEOInventoryWidget::HandleWeaponSetSwapped(int32 NewWeaponSetIndex)
{
    UpdateWeaponSetVisuals(NewWeaponSetIndex);
    RefreshEquipmentSlots();
}


void UMEOInventoryWidget::OnWeaponSet1ButtonClicked()
{
    if (BoundInventoryComp.IsValid() && BoundInventoryComp->GetActiveWeaponSet() != 1)
    {
        if (AMEOPlayerController* PC = Cast<AMEOPlayerController>(GetOwningPlayer()))
        {
            PC->RequestSwapWeaponSet();
        }
    }
}

void UMEOInventoryWidget::OnWeaponSet2ButtonClicked()
{
    if (BoundInventoryComp.IsValid() && BoundInventoryComp->GetActiveWeaponSet() != 2)
    {
        if (AMEOPlayerController* PC = Cast<AMEOPlayerController>(GetOwningPlayer()))
        {
            PC->RequestSwapWeaponSet();
        }
    }
}

void UMEOInventoryWidget::UpdateWeaponSetVisuals(int32 ActiveSet)
{
    auto ApplyWeaponSlotTransform = [](UMEOInventorySlotWidget* SlotWidget, const FVector2D& Pos, const FVector2D& Size, bool bIsActive)
        {
            if (!SlotWidget)
            {
                return;
            }

            if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(SlotWidget->Slot))
            {
                CanvasSlot->SetPosition(Pos);
                CanvasSlot->SetSize(Size);
                CanvasSlot->SetZOrder(bIsActive ? 5 : 1);
            }

            SlotWidget->SetRenderOpacity(bIsActive ? 1.0f : 0.45f);
            SlotWidget->SetVisibility(bIsActive ? ESlateVisibility::Visible : ESlateVisibility::HitTestInvisible);
        };

    const bool bSet1Active = (ActiveSet != 2);

    //  좌측 주무기 슬룻 (Set 1 vs Set 2)
    ApplyWeaponSlotTransform(MainHand1SlotWidget, bSet1Active ? ActiveMainHandPos : InActiveMainHandPos, bSet1Active ? ActiveWeaponSlotSize : InActiveWeaponSlotSize, bSet1Active);
    ApplyWeaponSlotTransform(MainHand2SlotWidget, bSet1Active ? InActiveMainHandPos : ActiveMainHandPos, bSet1Active ? InActiveWeaponSlotSize : ActiveWeaponSlotSize, !bSet1Active);

    //  우측 보조무기 슬룻 (Set 1 vs Set 2)
    ApplyWeaponSlotTransform(OffHand1SlotWidget, bSet1Active ? ActiveOffHandPos : InActiveOffHandPos, bSet1Active ? ActiveWeaponSlotSize : InActiveWeaponSlotSize, bSet1Active);
    ApplyWeaponSlotTransform(OffHand2SlotWidget, bSet1Active ? InActiveOffHandPos : ActiveOffHandPos, bSet1Active ? InActiveWeaponSlotSize : ActiveWeaponSlotSize, !bSet1Active);
}

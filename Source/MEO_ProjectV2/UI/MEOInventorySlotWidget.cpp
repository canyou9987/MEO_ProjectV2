// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/UI/MEOInventorySlotWidget.h"
#include "MEO_ProjectV2/UI/MEOItemTooltipWidget.h"
#include "MEO_ProjectV2/Component/MEOInventoryComponent.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerController.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "MEO_ProjectV2/UI/MEOInventoryWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "MEO_ProjectV2/GameMode/MEOHUD.h"

void UMEOInventorySlotWidget::InitSlot(int32 InGridX, int InGridY)
{
    GridX = InGridX;
    GridY = InGridY;
    SetEmptyState();
}

void UMEOInventorySlotWidget::InitAsEquipmentSlot(EMEOEquipmentSlot InEquipSlot)
{
    GridX = -1;
    GridY = -1;
    AssignedEquipSlot = InEquipSlot;
    ContainerType = EMEOItemContainerType::Equipment;
    SetEmptyState();
}

void UMEOInventorySlotWidget::SetEmptyState()
{
    OccupyingItemRowName = NAME_None;
    bIsCurrencyItem = false;
    bIsSkillGemItem = false;
    bIsSupportGemItem = false;
    OccupyingItemId.Invalidate();
    SetToolTip(nullptr);

    if (SlotBackgroundBorder)
    {
        //  반투명 어두운 빈 칸 배경
        SlotBackgroundBorder->SetBrushColor(FLinearColor(0.08f, 0.08f, 0.10f, 0.75f));  //  <- 칸색깔 하드코딩 박아버리네? 나중에 이미지도 빈칸 이미지가 들어갈수 있는건데 어떻하지?
        // 대답:
        //UBorder::SetBrushColor()는 WBP에서 지정한 빈칸 슬롯 배경 텍스처(Brush Image)를 유지한 채 색조(Tint)만 곱해주는 방식이라 나중에 슬롯 테두리 이미지를 넣어도 그대로 작동합니다.
    }
    if (ItemLabelText)
    {
        // 장비 슬롯이면 빈 칸일 때 부위 라벨 힌트 표시
        if (AssignedEquipSlot != EMEOEquipmentSlot::None)
        {
            ItemLabelText->SetText(GetEquipmentSlotPlaceholderText(AssignedEquipSlot));
        }
        else
        {
            ItemLabelText->SetText(FText::GetEmpty());
        }
    }
}

void UMEOInventorySlotWidget::SetOccupiedState(const FMEOInventoryItemInstance& ItemInstance, bool bIsOriginCell, const UDataTable* InItemBaseDatTable)
{
    OccupyingItemId = ItemInstance.InstanceId;
    OccupyingItemRowName = ItemInstance.ItemBaseRowName;
    bIsCurrencyItem = false;
    bIsSkillGemItem = false;
    bIsSupportGemItem = false;

    if (InItemBaseDatTable)
    {
        if (const FMEOItemBaseRow* BaseRow = InItemBaseDatTable->FindRow<FMEOItemBaseRow>(ItemInstance.ItemBaseRowName, TEXT("SetOccupiedState")))
        {
            bIsCurrencyItem = BaseRow->bIsCurrency;
            bIsSkillGemItem = BaseRow->bIsSkillGem;
            bIsSupportGemItem = BaseRow->bIsSupportGem;
        }
    }

    if (SlotBackgroundBorder)
    {
        const bool bIsSelectedCurrency = ParentInventoryWidget.IsValid()
            && (ParentInventoryWidget->GetSelectedCurrencyId() == ItemInstance.InstanceId);

        if (bIsSelectedCurrency)
        {
            //  현재 크래프팅용으로 집어 든 화폐 오브 강조 (황금색)
            SlotBackgroundBorder->SetBrushColor(FLinearColor(0.85f, 0.65f, 0.12f, 0.95f));
        }
        else if (bIsCurrencyItem)
        {
            //  일반 화폐 오브 슬롯 배경 (청록/금빛 톤)
            SlotBackgroundBorder->SetBrushColor(FLinearColor(0.45f, 0.38f, 0.18f, 0.90f));
        }
        else if (bIsSkillGemItem)
        {
            //  스킬 젬 배경 (청록색)
            SlotBackgroundBorder->SetBrushColor(FLinearColor(0.15f, 0.55f, 0.45f, 0.90f));
        }
        else if (bIsSupportGemItem)
        {
            //  보조 젬 배경 (보라색)
            SlotBackgroundBorder->SetBrushColor(FLinearColor(0.45f, 0.22f, 0.60f, 0.90f));
        }
        else
        {
            //  일반 장비 아이템 점유 배경
            SlotBackgroundBorder->SetBrushColor(FLinearColor(0.22f, 0.35f, 0.55f, 0.90f));
        }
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

    //  멀티 셀(예: 1x3 검) 어느 칸에 마우스를 올려도 동일한 아이템 툴팁 표시
    UpdateHoverTooltip(ItemInstance, InItemBaseDatTable);
}

FReply UMEOInventorySlotWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    const FKey EffectingButton = InMouseEvent.GetEffectingButton();
    UMEOInventoryWidget* InvWidget = ParentInventoryWidget.Get();

    //  1. 우클릭 처리
    if (EffectingButton == EKeys::RightMouseButton)
    {
        //  이미 화폐 오브를 집어 든 상태면 우클릭으로 크래프팅 취소
        if (InvWidget && InvWidget->HasSelectedCurrency())
        {
            InvWidget->ClearSelectedCurrency();
            return FReply::Handled();
        }

        //  인벤토리 내 화폐 오브를 우클릭하면 크래프팅 모드 진입
        if (AssignedEquipSlot == EMEOEquipmentSlot::None && OccupyingItemId.IsValid() && bIsCurrencyItem && InvWidget)
        {
            InvWidget->SelectCurrencyForCrafting(OccupyingItemId, OccupyingItemRowName);
            return FReply::Handled();
        }
    }

    //  2. 좌클릭 처리
    if (EffectingButton == EKeys::LeftMouseButton)
    {
        //  크래프팅 모드 활성 상태일 때
        if (InvWidget && InvWidget->HasSelectedCurrency())
        {
            const FGuid CurrencyId = InvWidget->GetSelectedCurrencyId();

            //  유효한 대상 아이템(자기 자신 제외, 다른 화폐 제외)을 좌클릭하면 오브 적용
            if (OccupyingItemId.IsValid() && OccupyingItemId != CurrencyId && !bIsCurrencyItem)
            {
                if (AMEOPlayerController* PC = Cast<AMEOPlayerController>(GetOwningPlayer()))
                {
                    PC->RequestApplyCurrency(CurrencyId, OccupyingItemId);
                }

                //  Shift 키를 누르고 있지 않으면 1회 적용 후 크래프팅 모드 해제
                if (!InMouseEvent.IsShiftDown())
                {
                    InvWidget->ClearSelectedCurrency();
                }
            }
            else
            {
                //  빈 칸이나 다른 화폐를 좌클릭하면 크래프팅 모드 해제
                InvWidget->ClearSelectedCurrency();
            }

            return FReply::Handled();
        }

        //  일반 상태: 기존 장착 / 장착 해제 로직
        /*
        if (AMEOPlayerController* PC = Cast<AMEOPlayerController>(GetOwningPlayer()))
        {
            if (AssignedEquipSlot != EMEOEquipmentSlot::None)
            {
                if (OccupyingItemId.IsValid())
                {
                    PC->RequestUnequipItem(AssignedEquipSlot);
                    return FReply::Handled();
                }
            }
            else if (OccupyingItemId.IsValid())
            {
                //  젬 클릭시 바로 장착
                if (bIsSkillGemItem || bIsSupportGemItem)
                {
                    //  테스트 단계 : 0번 스킬 슬룻에 바로 장착
                    PC->RequestSocketGemFromInventory(OccupyingItemId, 0);
                }
                else
                {
                    PC->RequestEquipItem(OccupyingItemId);
                 
                }
                return FReply::Handled();
            }
        }
        */
        if (OccupyingItemId.IsValid())
        {
            if (InMouseEvent.IsControlDown())
            {
                if (AMEOPlayerController* PC = Cast<AMEOPlayerController>(GetOwningPlayer()))
                {
                    AMEOHUD* MEOHUD = PC->GetMEOHUD();
                    const bool bIsStashOpen = MEOHUD && MEOHUD->IsUIWindowVisible(EMEOUIWindowType::Stash);

                    //  1순위: 창고가 열려 있으면 컨테이너 간 빠른 이동 최우선
                    if (bIsStashOpen)
                    {
                        if (ContainerType == EMEOItemContainerType::Inventory)
                        {
                            PC->RequestMoveItemBetweenContainers(
                                EMEOItemContainerType::Inventory,
                                OccupyingItemId,
                                EMEOItemContainerType::Stash,
                                FIntPoint(-1, -1)
                                );
                            return FReply::Handled();
                        }
                        if (ContainerType == EMEOItemContainerType::Stash)
                        {
                            PC->RequestMoveItemBetweenContainers(
                                EMEOItemContainerType::Stash,
                                OccupyingItemId,
                                EMEOItemContainerType::Inventory,
                                FIntPoint(-1, -1)
                            );
                            return FReply::Handled();
                        }
                        if (ContainerType == EMEOItemContainerType::Equipment)
                        {
                            PC->RequestMoveItemBetweenContainers(
                                EMEOItemContainerType::Equipment,
                                OccupyingItemId,
                                EMEOItemContainerType::Stash,
                                FIntPoint(-1, -1)
                            );
                            return FReply::Handled();
                        }
                    }

                    //  2순위: 창고가 닫혀 있을 때
                    //  - 장비 빠른 장착(RequestEquipItem)은 제거 (드래그 앤 드롭 전용)
                    //  - 장비 슬롯 빠른 해제 / 테스트용 젬 장착만 유지
                    if (AssignedEquipSlot != EMEOEquipmentSlot::None)
                    {
                        PC->RequestUnequipItem(AssignedEquipSlot, FIntPoint(-1, -1), OccupyingItemId);
                        return FReply::Handled();
                    }
                    else if (bIsSkillGemItem || bIsSupportGemItem)
                    {
                        PC->RequestSocketGemFromInventory(OccupyingItemId,0);
                        return FReply::Handled();
                    }
                    else if (ContainerType == EMEOItemContainerType::Inventory && !bIsCurrencyItem)
                    {
                        PC->RequestEquipItem(OccupyingItemId);
                        return FReply::Handled();
                    }
                }
            }

            //  드래그 시작 감지 (NativeOnDragDected 호출 유도)
            return UWidgetBlueprintLibrary::DetectDragIfPressed(InMouseEvent, this, EKeys::LeftMouseButton).NativeReply;
        }
    }

    return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UMEOInventorySlotWidget::NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation)
{
    UMEOItemDragDropOperation* DragOp = NewObject<UMEOItemDragDropOperation>(this);
    DragOp->SourceContainer = ContainerType;
    DragOp->SourceEquipSlot = AssignedEquipSlot;
    DragOp->ItemInstanceId = OccupyingItemId;
    DragOp->ItemRowName = OccupyingItemRowName;
    DragOp->Pivot = EDragPivot::MouseDown;

    //  드래그 중 커서를 따라다닐 임시 텍스트 비주얼
    if (UTextBlock* DragLabel = NewObject<UTextBlock>(this))
    {
        DragLabel->SetText(FText::FromName(OccupyingItemRowName));
        DragOp->DefaultDragVisual = DragLabel;
    }

    OutOperation = DragOp;
}

bool UMEOInventorySlotWidget::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
    UMEOItemDragDropOperation* DragOp = Cast<UMEOItemDragDropOperation>(InOperation);
    if (!DragOp || !DragOp->ItemInstanceId.IsValid())
    {
        return false;
    }

    AMEOPlayerController* PC = Cast<AMEOPlayerController>(GetOwningPlayer());
    if (!PC)
    {
        return false;
    }
    // 1. 인벤토리 -> 장비 슬롯 (드래그 장착)
    if (DragOp->SourceContainer == EMEOItemContainerType::Inventory &&
        ContainerType == EMEOItemContainerType::Equipment &&
        AssignedEquipSlot != EMEOEquipmentSlot::None)
    {
        PC->RequestEquipItem(DragOp->ItemInstanceId, AssignedEquipSlot);
        return true;
    }

    // 2. 장비 슬롯 -> 인벤토리 (드래그 해제)
    if (DragOp->SourceContainer == EMEOItemContainerType::Equipment &&
        ContainerType == EMEOItemContainerType::Inventory &&
        DragOp->SourceEquipSlot != EMEOEquipmentSlot::None)
    {
        PC->RequestUnequipItem(DragOp->SourceEquipSlot,FIntPoint(GridX,GridY),DragOp->ItemInstanceId);
        return true;
    }

    // 3. 인벤토리 <-> 창고 및 내부 이동
    if (DragOp->SourceContainer != EMEOItemContainerType::Equipment &&
        ContainerType != EMEOItemContainerType::Equipment)
    {
        PC->RequestMoveItemBetweenContainers(
            DragOp->SourceContainer,
            DragOp->ItemInstanceId,
            ContainerType,
            FIntPoint(GridX, GridY)
        );
        return true;
    }

    // 4. 장비 슬롯 -> 창고 (드래그 해제)
    if (DragOp->SourceContainer == EMEOItemContainerType::Equipment &&
        ContainerType == EMEOItemContainerType::Stash &&
        DragOp->SourceEquipSlot != EMEOEquipmentSlot::None)
    {
        PC->RequestMoveItemBetweenContainers(
            EMEOItemContainerType::Equipment,
            DragOp->ItemInstanceId,
            EMEOItemContainerType::Stash,
            FIntPoint(GridX, GridY)
        );
        return true;
    }

    // 5. 창고 -> 장비 슬룻  (드래그 장착)
    if (DragOp->SourceContainer == EMEOItemContainerType::Stash &&
        ContainerType == EMEOItemContainerType::Equipment &&
        AssignedEquipSlot != EMEOEquipmentSlot::None)
    {
        PC->RequestMoveItemBetweenContainers(
            EMEOItemContainerType::Stash,
            DragOp->ItemInstanceId,
            EMEOItemContainerType::Equipment,
            FIntPoint(static_cast<int32>(AssignedEquipSlot),-1)
        );
        return true;
    }


    return false;
}

void UMEOInventorySlotWidget::NativeOnDragCancelled(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
    Super::NativeOnDragCancelled(InDragDropEvent, InOperation);

    UMEOItemDragDropOperation* DragOp = Cast<UMEOItemDragDropOperation>(InOperation);
    if (!DragOp || !DragOp->ItemInstanceId.IsValid())
    {
        return;
    }
    UE_LOG(LogTemp, Warning, TEXT("[DropTest] Container=%d | ValidId=%d | PC=%d"),
        DragOp ? static_cast<int32>(DragOp->SourceContainer) : -1,
        (DragOp && DragOp->ItemInstanceId.IsValid()) ? 1 : 0,
        Cast<AMEOPlayerController>(GetOwningPlayer()) ? 1 : 0);

    //  인벤토리나 창고에서 출발한 아이템만 바닥에 버리기 허용 (장비창은 오작동 방지)
    if (DragOp->SourceContainer == EMEOItemContainerType::Inventory ||
        DragOp->SourceContainer == EMEOItemContainerType::Stash ||
		DragOp->SourceContainer == EMEOItemContainerType::Equipment)
    {
        if (AMEOPlayerController* PC = Cast<AMEOPlayerController>(GetOwningPlayer()))
        {
            PC->RequestDropItemToGround(DragOp->SourceContainer, DragOp->ItemInstanceId);
        }
    }
}

void UMEOInventorySlotWidget::UpdateHoverTooltip(const FMEOInventoryItemInstance& ItemInstance, const UDataTable* InItemBaseDatTable)
{
    if (!TooltipWidgetClass || !ItemInstance.IsValid())
    {
        SetToolTip(nullptr);
        return; 
    }

    if (!CachedTooltipWidget)
    {
        CachedTooltipWidget = CreateWidget<UMEOItemTooltipWidget>(GetOwningPlayer(), TooltipWidgetClass);
    }

    if (CachedTooltipWidget)
    {
        CachedTooltipWidget->SetupTooltip(ItemInstance, InItemBaseDatTable);
        SetToolTip(CachedTooltipWidget);
    }
}

FText UMEOInventorySlotWidget::GetEquipmentSlotPlaceholderText(EMEOEquipmentSlot SlotType)
{
    switch (SlotType)
    {
    case EMEOEquipmentSlot::MainHand1:  return FText::FromString(TEXT("[주무기 1]"));
    case EMEOEquipmentSlot::OffHand1:   return FText::FromString(TEXT("[보조무기 1]"));
    case EMEOEquipmentSlot::MainHand2:  return FText::FromString(TEXT("[주무기 2]"));
    case EMEOEquipmentSlot::OffHand2:   return FText::FromString(TEXT("[보조무기 2]"));
    case EMEOEquipmentSlot::Helmet:     return FText::FromString(TEXT("[투구]"));
    case EMEOEquipmentSlot::BodyArmor:  return FText::FromString(TEXT("[갑옷]"));
    case EMEOEquipmentSlot::Gloves:     return FText::FromString(TEXT("[장갑]"));
    case EMEOEquipmentSlot::Boots:      return FText::FromString(TEXT("[신발]"));
    case EMEOEquipmentSlot::Amulet:     return FText::FromString(TEXT("[목걸이]"));
    case EMEOEquipmentSlot::RingLeft:   return FText::FromString(TEXT("[반지 좌]"));
    case EMEOEquipmentSlot::RingRight:  return FText::FromString(TEXT("[반지 우]"));
    case EMEOEquipmentSlot::Belt:       return FText::FromString(TEXT("[허리띠]"));
    case EMEOEquipmentSlot::HealthFlask:return FText::FromString(TEXT("[생명력 플라스크]"));      
    case EMEOEquipmentSlot::ManaFlask:  return FText::FromString(TEXT("[마나 플라스크]"));
    case EMEOEquipmentSlot::Charm1:     return FText::FromString(TEXT("[호신부 1]"));
    case EMEOEquipmentSlot::Charm2:     return FText::FromString(TEXT("[호신부 2]"));
    case EMEOEquipmentSlot::Charm3:     return FText::FromString(TEXT("[호신부 3]"));
    default:                            return FText::GetEmpty();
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

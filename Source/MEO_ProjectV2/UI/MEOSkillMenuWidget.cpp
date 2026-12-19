// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/UI/MEOSkillMenuWidget.h"
#include "MEO_ProjectV2/Component/MEOSkillComponent.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerController.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/DataTable.h"

void UMEOSkillMenuWidget::NativeConstruct()
{
    Super::NativeConstruct();

    if (UnsocketActiveButton)
    {
        UnsocketActiveButton->OnClicked.RemoveDynamic(this, &UMEOSkillMenuWidget::HandleUnsocketActiveClicked);
        UnsocketActiveButton->OnClicked.AddDynamic(this, &UMEOSkillMenuWidget::HandleUnsocketActiveClicked);
    }

    RefreshSkillMenu();
}

void UMEOSkillMenuWidget::BindToSkillComponent(UMEOSkillComponent* InSkillComp)
{
    if (BoundSkillComp.IsValid())
    {
        BoundSkillComp->OnSkillSlotUpdated.RemoveDynamic(this, &UMEOSkillMenuWidget::HandleSkillSlotUpdated);
        BoundSkillComp->OnSpiritAuraToggled.RemoveDynamic(this, &UMEOSkillMenuWidget::HandleSpiritAuraToggled);
    }

    BoundSkillComp = InSkillComp;

    if (BoundSkillComp.IsValid())
    {
        BoundSkillComp->OnSkillSlotUpdated.AddDynamic(this, &UMEOSkillMenuWidget::HandleSkillSlotUpdated);
        BoundSkillComp->OnSpiritAuraToggled.AddDynamic(this, &UMEOSkillMenuWidget::HandleSpiritAuraToggled);
    }

    RefreshSkillMenu();
}

void UMEOSkillMenuWidget::RefreshSkillMenu()
{
    RebuildSlotList();
    RebuildSelectedSlotDetails();
    RebuildGemCatalogs();
}

void UMEOSkillMenuWidget::HandleSkillSlotUpdated(int32 SkillSlotIndex)
{
    RefreshSkillMenu();
}

void UMEOSkillMenuWidget::HandleSpiritAuraToggled(int32 SkillSlotIndex, bool bIsActive)
{
    RebuildSlotList();
    RebuildSelectedSlotDetails();
}

void UMEOSkillMenuWidget::HandleUnsocketActiveClicked()
{
    if (AMEOPlayerController* PC = Cast<AMEOPlayerController>(GetOwningPlayer()))
    {
        // SupportSocketIndex = -1 이면 액티브 젬 해제 후 인벤토리로 반환
        PC->RequestUnsocketGemToInventory(SelectedSlotIndex,-1);
    }
}

void UMEOSkillMenuWidget::HandleActionButtonClicked(UMEOSkillMenuActionButton* ClickedButton)
{
    if (!ClickedButton)
    {
        return;
    }

    AMEOPlayerController* PC = Cast<AMEOPlayerController>(GetOwningPlayer());
    switch (ClickedButton->ActionType)
    {
    case EMEOSkillButtonAction::SelectSlot:
        SelectedSlotIndex = ClickedButton->SlotOrSocketIndex;
        RefreshSkillMenu();
        break;
    case EMEOSkillButtonAction::SocketActiveGem:
        if (PC)
        {
            PC->RequestSocketActiveSkill(SelectedSlotIndex, ClickedButton->TargetRowName);
        }
        break;
    case EMEOSkillButtonAction::SocketSupportGem:
        if (PC)
        {
            PC->RequestSocketSupportGem(SelectedSlotIndex, ClickedButton->TargetRowName);
        }
        break;
    case EMEOSkillButtonAction::UnsocketSupportGem:
        if (PC)
        {
            PC->RequestUnsocketGemToInventory(SelectedSlotIndex, ClickedButton->SlotOrSocketIndex);
        }
        break;
    }
}

UMEOSkillMenuActionButton* UMEOSkillMenuWidget::CreateLabeledButton(UVerticalBox* ParentBox, const FString& Label, EMEOSkillButtonAction ActionType, int32 Index, FName RowName, bool bEnabled)
{
    if (!ParentBox || !WidgetTree)
    {
        return nullptr;
    }

    UMEOSkillMenuActionButton* Btn = WidgetTree->ConstructWidget<UMEOSkillMenuActionButton>();
    Btn->ActionType = ActionType;
    Btn->SlotOrSocketIndex = Index;
    Btn->TargetRowName = RowName;
    Btn->SetIsEnabled(bEnabled);
    Btn->InitActionButton();
    Btn->OnActionClicked.AddUObject(this, &UMEOSkillMenuWidget::HandleActionButtonClicked);

    UTextBlock* TextWidget = WidgetTree->ConstructWidget<UTextBlock>();
    TextWidget->SetText(FText::FromString(Label));
    Btn->AddChild(TextWidget);

    if (UVerticalBoxSlot* BoxSlot = ParentBox->AddChildToVerticalBox(Btn))
    {
        BoxSlot->SetPadding(FMargin(0.0f, 2.0f));
    }

    return Btn;
}

void UMEOSkillMenuWidget::RebuildSlotList()
{
    if (!SkillSlotListBox || !BoundSkillComp.IsValid())
    {
        return;
    }

    SkillSlotListBox->ClearChildren();

    const int32 MaxSlots = BoundSkillComp->GetMaxQuickSlots();
    const int32 MaxLinks = BoundSkillComp->GetMaxSupportLinksPerSkills();

    for (int32 SlotIdx = 0; SlotIdx < MaxSlots; ++SlotIdx)
    {
        FMEOSocketedSkillInstance Entry;
        FString Label;

        if (BoundSkillComp->GetSocketedSkillAtSlot(SlotIdx, Entry) && !Entry.ActiveSkillRowName.IsNone())
        {
            const bool bAuraOn = BoundSkillComp->IsSpiritAuraActive(SlotIdx);
            Label = FString::Printf(
                TEXT("%s[%d] %s (%d/%d)%s"),
                (SlotIdx == SelectedSlotIndex) ? TEXT("> ") : TEXT(""),
                SlotIdx,
                *Entry.ActiveSkillRowName.ToString(),
                Entry.LinkedSupportGemRowNames.Num(),
                MaxLinks,
                bAuraOn ? TEXT(" [ON]") : TEXT("")
            );
        }
        else
        {
            Label = FString::Printf(
                TEXT("%s[%d] (비어 있음)"),
                (SlotIdx == SelectedSlotIndex) ? TEXT("> ") : TEXT(""),
                SlotIdx
            );
        }
        CreateLabeledButton(SkillSlotListBox, Label, EMEOSkillButtonAction::SelectSlot, SlotIdx, NAME_None, true);
    }
}

void UMEOSkillMenuWidget::RebuildSelectedSlotDetails()
{
    if (!BoundSkillComp.IsValid())
    {
        return;
    }

    if (SelectedSlotText)
    {
        SelectedSlotText->SetText(FText::FromString(FString::Printf(TEXT("선택 슬롯: %d"), SelectedSlotIndex)));
    }

    FMEOSocketedSkillInstance Entry;
    const bool bHasSkill = BoundSkillComp->GetSocketedSkillAtSlot(SelectedSlotIndex, Entry) && !Entry.ActiveSkillRowName.IsNone();

    if (ActiveSkillText)
    {
        ActiveSkillText->SetText(FText::FromString(
            bHasSkill
            ? FString::Printf(TEXT("액티브: %s (Lv:%d)"), *Entry.ActiveSkillRowName.ToString(), Entry.SkillLevel)
            : TEXT("액티브: 없음")
        ));
    }

    if (ResourceCostText)
    {
        FMEOResourceCost Cost;
        if (bHasSkill && BoundSkillComp->BuildSkillResourceCost(SelectedSlotIndex, Cost))
        {
            const float FinalCost = Cost.BaseCost * Cost.SupportCostMultiplier * FMath::Max(0.0f, 1.0f - Cost.CostReductionPercent);
            ResourceCostText->SetText(FText::FromString(FString::Printf(TEXT("예상 소모: %.1f (배율 x%.2f)"), FinalCost, Cost.SupportCostMultiplier)));
        }
        else
        {
            ResourceCostText->SetText(FText::FromString(TEXT("예상 소모: -")));
        }
    }

    if (UnsocketActiveButton)
    {
        UnsocketActiveButton->SetIsEnabled(bHasSkill);
    }

    if (LinkedSupportsBox)
    {
        LinkedSupportsBox->ClearChildren();
        if (bHasSkill)
        {
            for (int32 Idx = 0; Idx < Entry.LinkedSupportGemRowNames.Num(); ++Idx)
            {
                const FString Label = FString::Printf(TEXT("[X] %s"), *Entry.LinkedSupportGemRowNames[Idx].ToString());
                CreateLabeledButton(LinkedSupportsBox, Label, EMEOSkillButtonAction::UnsocketSupportGem, Idx, Entry.LinkedSupportGemRowNames[Idx], true);
            }
        }
    }
}

void UMEOSkillMenuWidget::RebuildGemCatalogs()
{
    if (!BoundSkillComp.IsValid())
    {
        return;
    }

    if (ActiveGemListBox)
    {
        ActiveGemListBox->ClearChildren();
        if (UDataTable* ActiveDT = BoundSkillComp->GetActiveSkillDataTable())
        {
            const TArray<FName> RowNames = ActiveDT->GetRowNames();
            for (const FName& RowName : RowNames)
            {
                CreateLabeledButton(ActiveGemListBox, RowName.ToString(), EMEOSkillButtonAction::SocketActiveGem, SelectedSlotIndex, RowName, true);
            }
        }
    }

    if (SupportGemListBox)
    {
        SupportGemListBox->ClearChildren();
        if (UDataTable* SupportDT = BoundSkillComp->GetSupportGemDataTable())
        {
            const TArray<FName> RowNames = SupportDT->GetRowNames();
            for (const FName& RowName : RowNames)
            {
                const bool bCanSocket = BoundSkillComp->CanSocketSupportGem(SelectedSlotIndex, RowName);
                CreateLabeledButton(SupportGemListBox, RowName.ToString(), EMEOSkillButtonAction::SocketSupportGem, SelectedSlotIndex, RowName, bCanSocket);
            }
        }
    }
}


// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/UI/MEOSkillBarWidget.h"
#include "MEO_ProjectV2/UI/MEOSkillSlotWidget.h"
#include "MEO_ProjectV2/Component/MEOSkillComponent.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "MEO_ProjectV2/SubSystem/MEOTimeSubsystem.h"
#include "Engine/World.h"

void UMEOSkillBarWidget::NativeConstruct()
{
    Super::NativeConstruct();
    CollectSlotWidgets();
    RefreshAllSlots();
}

void UMEOSkillBarWidget::NativeDestruct()
{
    if (BoundSkillComp.IsValid())
    {
        BoundSkillComp->OnSkillSlotUpdated.RemoveDynamic(this, &UMEOSkillBarWidget::HandleSkillSlotUpdated);
        BoundSkillComp->OnSpiritAuraToggled.RemoveDynamic(this, &UMEOSkillBarWidget::HandleSpiritAuraToggled);
        BoundSkillComp->OnSkillExecuted.RemoveDynamic(this, &UMEOSkillBarWidget::HandleSkillExecuted);
    }
    if (BoundStatComp.IsValid())
    {
        BoundStatComp->OnManaChanged.RemoveDynamic(this, &UMEOSkillBarWidget::HandleManaChanged);
    }

    Super::NativeDestruct();
}

void UMEOSkillBarWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    RefreshCooldownStates();
}

void UMEOSkillBarWidget::CollectSlotWidgets()
{
    SlotWidgets = {
        SkillSlot_0, SkillSlot_1, SkillSlot_2,
        SkillSlot_3, SkillSlot_4, SkillSlot_5,
        SkillSlot_6, SkillSlot_7, SkillSlot_8
    };
    CachedManaCosts.Init(0.0f, SlotWidgets.Num());
    CachedBaseCooldowns.Init(0.0f, SlotWidgets.Num());

    //  이려면 스킬 메뉴에 있는 순서 = 스킬바 순서가 되는건데,
    //  흠 상관없겠지? 스킬바를 자유롭게 두고 싶은 욕망이 있을수도 있지만,
    //  뭐 스킬 메뉴에서 순서바꾸는걸로 스킬바에서도 바뀌긴 하니깐.
    //  폴리싱때 봐야할듯
}

void UMEOSkillBarWidget::BindToCharacter(APawn* TargetCharacter)
{
    if (BoundSkillComp.IsValid())
    {
        BoundSkillComp->OnSkillSlotUpdated.RemoveDynamic(this, &UMEOSkillBarWidget::HandleSkillSlotUpdated);
        BoundSkillComp->OnSpiritAuraToggled.RemoveDynamic(this, &UMEOSkillBarWidget::HandleSpiritAuraToggled);
        BoundSkillComp->OnSkillExecuted.RemoveDynamic(this, &UMEOSkillBarWidget::HandleSkillExecuted);
    }
    if (BoundStatComp.IsValid())
    {
        BoundStatComp->OnManaChanged.RemoveDynamic(this, &UMEOSkillBarWidget::HandleManaChanged);
    }

    BoundCharacter = TargetCharacter;
    BoundSkillComp = nullptr;
    BoundStatComp = nullptr;

    if (!IsValid(TargetCharacter))
    {
        RefreshAllSlots();
        return;
    }

    if (SlotWidgets.Num() == 0)
    {
        CollectSlotWidgets();
    }

    if (UMEOSkillComponent* SkillComp = TargetCharacter->FindComponentByClass<UMEOSkillComponent>())
    {
        BoundSkillComp = SkillComp;
        SkillComp->OnSkillSlotUpdated.AddDynamic(this, &UMEOSkillBarWidget::HandleSkillSlotUpdated);
        SkillComp->OnSpiritAuraToggled.AddDynamic(this, &UMEOSkillBarWidget::HandleSpiritAuraToggled);
        SkillComp->OnSkillExecuted.AddDynamic(this, &UMEOSkillBarWidget::HandleSkillExecuted);
    }

    if (UMEOStatComponent* StatComp = TargetCharacter->FindComponentByClass<UMEOStatComponent>())
    {
        BoundStatComp = StatComp;
        StatComp->OnManaChanged.AddDynamic(this, &UMEOSkillBarWidget::HandleManaChanged);
        CachedCurrentMana = StatComp->GetResourcePool().CurrentMana;
    }

    RefreshAllSlots();
}

void UMEOSkillBarWidget::RefreshAllSlots()
{
    for (int32 i = 0; i < SlotWidgets.Num(); ++i)
    {
        RefreshSingleSlot(i);
    }
    RefreshManaStates();
    RefreshCooldownStates();
}

void UMEOSkillBarWidget::RefreshSingleSlot(int32 SlotIndex)
{
    if (!SlotWidgets.IsValidIndex(SlotIndex) || !SlotWidgets[SlotIndex])
    {
        return;
    }

    UMEOSkillSlotWidget* SlotWidget = SlotWidgets[SlotIndex];
    const FText KeyLabel = GetDefaultKeyLabel(SlotIndex);

    if (!BoundSkillComp.IsValid())
    {
        CachedManaCosts[SlotIndex] = 0.0f;
        CachedBaseCooldowns[SlotIndex] = 0.0f;
        SlotWidget->SetEmptyState(KeyLabel);
        return;
    }

    FMEOSocketedSkillInstance SkillInst;
    if (!BoundSkillComp->GetSocketedSkillAtSlot(SlotIndex, SkillInst) || SkillInst.ActiveSkillRowName.IsNone())
    {
        CachedManaCosts[SlotIndex] = 0.0f;
        CachedBaseCooldowns[SlotIndex] = 0.0f;
        SlotWidget->SetEmptyState(KeyLabel);
        return;
    }

    FMEOResourceCost Cost;
    BoundSkillComp->BuildSkillResourceCost(SlotIndex, Cost);

    // 최종 소모량 계산 (기본 소모량 × 보조 젬 배율 × (1 - 소모 감소율))
    const float FinalCost = FMath::Max(
        0.0f,
        Cost.BaseCost * Cost.SupportCostMultiplier * (1.0f - FMath::Clamp(Cost.CostReductionPercent, 0.0f, 1.0f))
    );

    // 마나 소모 스킬일 때만 마나 부족 체크용으로 캐싱 (정신력/생명력 스킬 제외)
    const float ManaCostValue = (Cost.ResourceType == EMEOResource::Mana) ? FinalCost : 0.0f;
    CachedManaCosts[SlotIndex] = ManaCostValue;

    float BaseCD = 0.0f;
    if (UDataTable* SkillDT = BoundSkillComp->GetActiveSkillDataTable())
    {
        if (const FMEOActiveSkillTableRow* Row = SkillDT->FindRow<FMEOActiveSkillTableRow>(SkillInst.ActiveSkillRowName, TEXT("SkillBar")))
        {
            BaseCD = Row->BaseCooldown;
        }
    }
    CachedBaseCooldowns[SlotIndex] = BaseCD;

    SlotWidget->SetSkillState(
        KeyLabel,
        SkillInst.ActiveSkillRowName,
        SkillInst.SkillLevel,
        ManaCostValue,
        BoundSkillComp->IsSpiritAuraActive(SlotIndex)
    );
}

void UMEOSkillBarWidget::RefreshManaStates()
{
    for (int32 i = 0; i < SlotWidgets.Num(); ++i)
    {
        if (SlotWidgets[i])
        {
            const bool bInsufficient = (CachedManaCosts[i] > 0.0f) && (CachedCurrentMana < CachedManaCosts[i]);
            SlotWidgets[i]->SetInsufficientMana(bInsufficient);
        }
    }
}

void UMEOSkillBarWidget::RefreshCooldownStates()
{
    if (!BoundCharacter.IsValid())
    {
        return;
    }

    UWorld* World = GetWorld();
    const UMEOTimeSubsystem* TimeSub = World ? World->GetSubsystem<UMEOTimeSubsystem>() : nullptr;
    if (!TimeSub)
    {
        return;
    }

    for (int32 i = 0; i < SlotWidgets.Num(); ++i)
    {
        UMEOSkillSlotWidget* SlotWidget = SlotWidgets[i];
        if (!SlotWidget || !SlotWidget->HasEquippedSkill())
        {
            continue;
        }

        // MEOSkillComponent::TryActivateSkill()에서 등록한 키 형식과 동일하게 맞춤
        const FName CooldownSkillId = FName(*FString::Printf(TEXT("Slot_%d_%s"), i, *SlotWidget->GetCurrentSkillRowName().ToString()));
        const float Remaining = TimeSub->GetRemainingCooldown(BoundCharacter.Get(), CooldownSkillId);
        SlotWidget->SetCooldownState(Remaining, CachedBaseCooldowns[i]);
    }
}

FText UMEOSkillBarWidget::GetDefaultKeyLabel(int32 SlotIndex) const
{
    switch (SlotIndex)
    {
    case 0: return FText::FromString(TEXT("LMB"));
    case 1: return FText::FromString(TEXT("MMB"));
    case 2: return FText::FromString(TEXT("RMB"));
    case 3: return FText::FromString(TEXT("Q"));
    case 4: return FText::FromString(TEXT("E"));
    case 5: return FText::FromString(TEXT("R"));
    case 6: return FText::FromString(TEXT("F"));
    case 7: return FText::FromString(TEXT("C"));
    case 8: return FText::FromString(TEXT("V"));
    default: return FText::AsNumber(SlotIndex);
    }
}

void UMEOSkillBarWidget::HandleSkillSlotUpdated(int32 SkillSlotIndex)
{
    RefreshSingleSlot(SkillSlotIndex);
    RefreshManaStates();
}

void UMEOSkillBarWidget::HandleSpiritAuraToggled(int32 SkillSlotIndex, bool bIsActive)
{
    RefreshSingleSlot(SkillSlotIndex);
}

void UMEOSkillBarWidget::HandleSkillExecuted(
    int32 SkillSlotIndex,
    FName ActiveSkillRowName,
    const FMEODamagePacket& PreparedDamagePacket,
    AActor* TargetActor,
    FVector TargetLocation)
{
    RefreshCooldownStates();
}

void UMEOSkillBarWidget::HandleManaChanged(float CurrentValue, float MaxValue)
{
    CachedCurrentMana = CurrentValue;
    RefreshManaStates();
}


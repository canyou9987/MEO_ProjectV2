// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/UI/MEOSkillSlotWidget.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/Border.h"

void UMEOSkillSlotWidget::SetEmptyState(const FText& InKeyBindLabel)
{
    CurrentSkillRowName = NAME_None;

    if (KeyBindText)
    {
        KeyBindText->SetText(InKeyBindLabel);
    }
    if (SkillNameText)
    {
        SkillNameText->SetText(FText::GetEmpty());
    }
    if (SkillLevelText)
    {
        SkillLevelText->SetVisibility(ESlateVisibility::Collapsed);
    }
    if (ManaCostText)
    {
        ManaCostText->SetVisibility(ESlateVisibility::Collapsed);
    }
    if (AuraActiveBorder)
    {
        AuraActiveBorder->SetVisibility(ESlateVisibility::Collapsed);
    }
    SetCooldownState(0.0f, 0.0f);
    SetInsufficientMana(false);
}

void UMEOSkillSlotWidget::SetSkillState(
    const FText& InKeyBindLabel,
    FName InSkillRowName,
    int32 InSkillLevel,
    float InManaCost,
    bool bInAuraActive)
{
    if (InSkillRowName.IsNone())
    {
        SetEmptyState(InKeyBindLabel);
        return;
    }

    CurrentSkillRowName = InSkillRowName;

    if (KeyBindText)
    {
        KeyBindText->SetText(InKeyBindLabel);
    }
    if (SkillNameText)
    {
        SkillNameText->SetText(FText::FromName(InSkillRowName));
    }
    if (SkillLevelText)
    {
        SkillLevelText->SetText(FText::AsNumber(InSkillLevel));
        SkillLevelText->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
    if (ManaCostText)
    {
        if (InManaCost > 0.0f)
        {
            ManaCostText->SetText(FText::FromString(FString::Printf(TEXT("%.0f"), InManaCost)));
            ManaCostText->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
        else
        {
            ManaCostText->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
    if (AuraActiveBorder)
    {
        AuraActiveBorder->SetVisibility(bInAuraActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}

void UMEOSkillSlotWidget::SetCooldownState(float RemainingSeconds, float TotalSeconds)
{
    const bool bOnCooldown = RemainingSeconds > 0.01f;

    if (CooldownOverlay)
    {
        if (bOnCooldown)
        {
            const float Percent = (TotalSeconds > 0.0f) ? FMath::Clamp(RemainingSeconds / TotalSeconds, 0.0f, 1.0f) : 1.0f;
            CooldownOverlay->SetPercent(Percent);
            CooldownOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
        else
        {
            CooldownOverlay->SetPercent(0.0f);
            CooldownOverlay->SetVisibility(ESlateVisibility::Collapsed);
        }
    }

    if (CooldownText)
    {
        if (bOnCooldown)
        {
            CooldownText->SetText(FText::FromString(FString::Printf(TEXT("%.1f"), RemainingSeconds)));
            CooldownText->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
        else
        {
            CooldownText->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
}

void UMEOSkillSlotWidget::SetInsufficientMana(bool bInsufficient)
{
    if (InsufficientManaOverlay)
    {
        InsufficientManaOverlay->SetVisibility(
            (bInsufficient && HasEquippedSkill()) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed
        );
    }
}

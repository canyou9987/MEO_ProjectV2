// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/UI/MEOSkillSlotWidget.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/Border.h"

void UMEOSkillSlotWidget::SetEmptyState(const FText& InKeyBindLabel)
{
    CurrentSkillRowName = NAME_None;

    //  초기 키 바인딩
    if (KeyBindText)
    {
        KeyBindText->SetText(InKeyBindLabel);
    }
    //  나머지는 초기화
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
    //  키 이름
    if (KeyBindText)
    {
        KeyBindText->SetText(InKeyBindLabel);
    }
    //  스킬 이름 저장
    if (SkillNameText)
    {
        SkillNameText->SetText(FText::FromName(InSkillRowName));
    }
    //  스킬 레벨 저장
    if (SkillLevelText)
    {
        SkillLevelText->SetText(FText::AsNumber(InSkillLevel));
        SkillLevelText->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
    //  스킬 소모값 저장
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

    //  근데 여기서 스킬 이름,레벨,소모값은 툴팁으로 빼도 되는데?
    //  그니깐 스킬 슬룻에는 키,스킬 쿨 돌아가는거,스킬 이미지 만 들어오고
    //  나머지 세부적인거는 마우스 커서올릴때 나타나는 툴팁으로 빠져야됨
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
    //  쿨팀임 시간을 텍스트로 적을 필요까지는 없음.쿨타임 돌아가는것만 시간에 맞춰서 보여지기만 하면 됨
    //  텍스트로 보여지는거는 툴팁으로 적어도 됨.물론 롤은 스킬위에 쿨타임을 올려놓긴 한데,그건 쿨타임 자체가 길기도 하고 중요하니깐 그런거임
    //  핵앤슬레시 에는 조금 과할수도 있다고 생각함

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

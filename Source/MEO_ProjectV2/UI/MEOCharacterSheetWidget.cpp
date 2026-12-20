// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/UI/MEOCharacterSheetWidget.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "Components/TextBlock.h"

void UMEOCharacterSheetWidget::NativeDestruct()
{
    if (BoundStatComp.IsValid())
    {
        BoundStatComp->OnStateRecalculated.RemoveDynamic(this, &UMEOCharacterSheetWidget::HandleStatsRecalculated);
    }

    Super::NativeDestruct();
}

void UMEOCharacterSheetWidget::BindToStatComponent(UMEOStatComponent* InStatComp)
{
    if (BoundStatComp.IsValid())
    {
        BoundStatComp->OnStateRecalculated.RemoveDynamic(this, &UMEOCharacterSheetWidget::HandleStatsRecalculated);
    }

    BoundStatComp = InStatComp;

    if (BoundStatComp.IsValid())
    {
        BoundStatComp->OnStateRecalculated.AddDynamic(this, &UMEOCharacterSheetWidget::HandleStatsRecalculated);
    }

    RefreshCharacterSheet();
}

void UMEOCharacterSheetWidget::RefreshCharacterSheet()
{
    if (!BoundStatComp.IsValid())
    {
        return;
    }

    const UMEOStatComponent* StatComp = BoundStatComp.Get();
    const FMEOResourcePool& Pool = StatComp->GetResourcePool();
    const FMEOCombatStatSnapshot Snapshot = StatComp->GetCombatStatSnapshot();
    const FMEOComputedWeaponStats& WeaponStats = StatComp->GetActiveWeaponStats();

    auto SetIntText = [](UTextBlock* TextWidget, float Value)
        {
            if (TextWidget)
            {
                TextWidget->SetText(FText::FromString(FString::Printf(TEXT("%.0f"), Value)));
            }
        };

    auto SetPercentText = [](UTextBlock* TextWidget, float Ratio)
        {
            if (TextWidget)
            {
                TextWidget->SetText(FText::FromString(FString::Printf(TEXT("%.0f%%"), Ratio*100.0f)));
            }
        };


    // 능력치 (아직 전용 스탯 태그가 없으면 기본값 0으로 표시)
    SetIntText(StrengthText, StatComp->GetStatValueByTag(FName("Stat.Attribute.Strength")));
    SetIntText(DexterityText, StatComp->GetStatValueByTag(FName("Stat.Attribute.Dexterity")));
    SetIntText(IntelligenceText, StatComp->GetStatValueByTag(FName("Stat.Attribute.Intelligence")));

    // 자원 요약
    SetIntText(LifeSummaryText, Pool.MaxHealth);
    SetIntText(EnergyShieldSummaryText, Pool.MaxEnergyShield);
    SetIntText(ManaSummaryText, Pool.MaxMana);
    SetIntText(SpiritSummaryText, Pool.MaxSpirit);

    // 방어 요약
    SetIntText(ArmorText, Snapshot.Armor);
    SetIntText(EvasionText, Snapshot.EvasionRating);
    SetPercentText(BlockText, StatComp->GetStatValueByTag(FName("Stat.BlockChance.Percent")));

    // 저항 (MEOCombatTypes.h의 Resitances 필드 사용, -1.0 ~ 0.75)
    SetPercentText(FireResText, Snapshot.Resitances.Fire);
    SetPercentText(ColdResText, Snapshot.Resitances.Cold);
    SetPercentText(LightningResText, Snapshot.Resitances.Lightning);
    SetPercentText(ChaosResText, Snapshot.Resitances.Chaos);

    // 하단 상세 수치
    SetIntText(DetailMaxLifeText, Pool.MaxHealth);
    SetIntText(DetailMaxESText, Pool.MaxEnergyShield);
    SetIntText(DetailMaxManaText, Pool.MaxMana);
    SetIntText(DetailAccuracyText, Snapshot.AccuracyRating);
    SetPercentText(DetailCritChanceText, Snapshot.CriticalStrikeChance);
    SetPercentText(DetailCritMultiText, Snapshot.CriticalDamageMultiplier);

    if (DetailAttackSpeedText)
    {
        const float APS = WeaponStats.bHasWeapon ? WeaponStats.AttacksPerSecond : 1.0f;
        DetailAttackSpeedText->SetText(FText::FromString(FString::Printf(TEXT("%.2f"), APS)));
    }
}

void UMEOCharacterSheetWidget::HandleStatsRecalculated()
{
    RefreshCharacterSheet();
}

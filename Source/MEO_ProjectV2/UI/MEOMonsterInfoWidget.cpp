// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/UI/MEOMonsterInfoWidget.h"
#include "MEO_ProjectV2/Character/MEOMonsterBase.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/HorizontalBox.h"

void UMEOMonsterInfoWidget::NativeConstruct()
{
    Super::NativeConstruct();
    SetVisibility(ESlateVisibility::Collapsed);
}

void UMEOMonsterInfoWidget::NativeDestruct()
{
    UnbindCurrentMonster();
    Super::NativeDestruct();
}

void UMEOMonsterInfoWidget::SetTargetMonster(AActor* TargetMonster)
{
    AMEOMonsterBase* Monster = Cast<AMEOMonsterBase>(TargetMonster);

    //  같은 대상이면 불필요한 재바인딩 방지
    if (Monster == BoundMonster.Get())
    {
        return;
    }

    UnbindCurrentMonster();

    if (!IsValid(Monster) || Monster->IsCharacterDead())
    {
        SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    BoundMonster = Monster;

    //  1. 이름/레벨/등급 색상 표시
    if (MonsterNameText)
    {
        const FString DisplayName = FString::Printf(TEXT("Lv : %d %s"), Monster->GetMonsterLevel(), *Monster->GetName());
        MonsterNameText->SetText(FText::FromString(DisplayName));
    }

    if (MonsterRarityText)
    {
        FText RarirtyLabel = FText::FromString(TEXT("Normal"));
        FLinearColor RarirtyColor = FLinearColor::White;

        switch (Monster->GetMonsterRarity())
        {
        case EMEOMonseterRarity::Magic:
            RarirtyLabel = FText::FromString(TEXT("Magic"));
            RarirtyColor = FLinearColor(0.35f, 0.55f, 1.0f);
            break;
        case EMEOMonseterRarity::Rare:
            RarirtyLabel = FText::FromString(TEXT("Rare"));
            RarirtyColor = FLinearColor(1.0f, 0.85f, 0.2f);
            break;
        case EMEOMonseterRarity::UniqueBoss:
            RarirtyLabel = FText::FromString(TEXT("Boss"));
            RarirtyColor = FLinearColor(1.0f, 0.4f, 0.15f);
            break;
        default:
            break;
        }
        MonsterRarityText->SetText(RarirtyLabel);
        MonsterRarityText->SetColorAndOpacity(FSlateColor(RarirtyColor));
    }

    //  2. StatComponent 델리게이트 바인딩 및 초기값 동기화
    if (UMEOStatComponent* StatComp = Monster->FindComponentByClass<UMEOStatComponent>())
    {
        BoundStatComp = StatComp;
        BoundStatComp->OnHealthChanged.AddDynamic(this, &UMEOMonsterInfoWidget::HandleHealthChanged);
        BoundStatComp->OnEnergyShieldChanged.AddDynamic(this, &UMEOMonsterInfoWidget::HandleEnergyShieldChanged);

        const FMEOResourcePool& Pool = StatComp->GetResourcePool();
        HandleHealthChanged(Pool.CurrentHealth, Pool.MaxHealth);
        HandleEnergyShieldChanged(Pool.CurrentEnergyShield, Pool.MaxEnergyShield);
    }

    SetVisibility(ESlateVisibility::HitTestInvisible);
}
void UMEOMonsterInfoWidget::UnbindCurrentMonster()
{
    if (BoundStatComp.IsValid())
    {
        BoundStatComp->OnHealthChanged.RemoveDynamic(this, &UMEOMonsterInfoWidget::HandleHealthChanged);
        BoundStatComp->OnEnergyShieldChanged.RemoveDynamic(this, &UMEOMonsterInfoWidget::HandleEnergyShieldChanged);
    }
    BoundStatComp.Reset();
    BoundMonster.Reset();
}
void UMEOMonsterInfoWidget::HandleHealthChanged(float CurrentValue, float MaxValue)
{
    const float Percent = (MaxValue > 0.0f) ? FMath::Clamp(CurrentValue / MaxValue, 0.0f, 1.0f) : 0.0f;
    if (MonsterHealthBar)
    {
        MonsterHealthBar->SetPercent(Percent);
    }
    if (MonsterHealthText)
    {
        MonsterHealthText->SetText(FText::FromString(FString::Printf(TEXT("%.0f/%.0f"), CurrentValue, MaxValue)));
    }

    //  진짜 꼭 FText::FromString(FString::Printf())   메크로로 만들어 버리든가 해야지;;
}
void UMEOMonsterInfoWidget::HandleEnergyShieldChanged(float CurrentValue, float MaxValue)
{
    if (!MonsterESBar)
    {
        return;
    }
    const bool bHasES = (MaxValue > 0.0f);
    MonsterESBar->SetVisibility(bHasES ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (bHasES)
    {
        MonsterESBar->SetPercent(FMath::Clamp(CurrentValue / MaxValue, 0.0f, 1.0f));
    }
}

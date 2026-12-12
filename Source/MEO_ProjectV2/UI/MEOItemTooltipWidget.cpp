// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/UI/MEOItemTooltipWidget.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Engine/DataTable.h"

void UMEOItemTooltipWidget::SetupTooltip(const FMEOInventoryItemInstance& ItemInstance, const UDataTable* ItemBaseDataTable)
{
    if (!ItemInstance.IsValid())
    {
        return;
    }

    const FMEOItemBaseRow* BaseRow = ItemBaseDataTable
        ? ItemBaseDataTable->FindRow<FMEOItemBaseRow>(ItemInstance.ItemBaseRowName, TEXT("SetupTooltip"))
        : nullptr;

    //  1. 희귀도별 헤더 색상 및 아이템 이름
    if (HeaderBorder)
    {
        HeaderBorder->SetBrushColor(GetRarityHeaderColor(ItemInstance.Rarity));
    }

    if (ItemNameText)
    {
        const FString BaseName = (BaseRow && !BaseRow->DisplayName.IsEmpty())
            ? BaseRow->DisplayName.ToString()
            : ItemInstance.ItemBaseRowName.ToString();

        const FString TitleStr = (ItemInstance.StackCount > 1)
            ? FString::Printf(TEXT("%s (%d)"), *BaseName, ItemInstance.StackCount)
            : BaseName;

        ItemNameText->SetText(FText::FromString(TitleStr));
    }

    //  2. 베이스 스탯 (무기 로컬 계산 스펙/ 방어구 로컬 계산 스펙/ 화폐 안내)
    if (BaseStatsText)
    {
        TArray<FString> StatLines;

        if (BaseRow)
        {
            if (BaseRow->bIsCurrency)
            {
                StatLines.Add(FString::Printf(TEXT("화폐 오브 (최대 중첩: %d)"), BaseRow->MaxStackSize));
                StatLines.Add(TEXT("인벤토리 또는 장착 장비에 크래프팅 적용"));
            }
            else if (BaseRow->IsWeaponBase())
            {
                const FMEOComputedWeaponStats Wpn = UMEOStatComponent::ComputeWeaponStatsForItem(ItemInstance, *BaseRow);
                StatLines.Add(FString::Printf(TEXT("물리 피해: %.0f - %.0f"), Wpn.MinDamage.Physical, Wpn.MaxDamage.Physical));

                if(Wpn.MaxDamage.Fire>0.0f)
                    StatLines.Add(FString::Printf(TEXT("화염 피해: %.0f - %.0f"), Wpn.MinDamage.Fire, Wpn.MaxDamage.Fire));
                if(Wpn.MaxDamage.Cold>0.0f)
                    StatLines.Add(FString::Printf(TEXT("냉기 피해: %.0f - %.0f"), Wpn.MinDamage.Cold, Wpn.MaxDamage.Cold));
                if(Wpn.MaxDamage.Lightning>0.0f)
                    StatLines.Add(FString::Printf(TEXT("번개 피해: %.0f - %.0f"), Wpn.MinDamage.Lightning, Wpn.MaxDamage.Lightning));
                if(Wpn.MaxDamage.Chaos>0.0f)
                    StatLines.Add(FString::Printf(TEXT("카오스 피해: %.0f - %.0f"), Wpn.MinDamage.Chaos, Wpn.MaxDamage.Chaos));

                StatLines.Add(FString::Printf(TEXT("치명타 확률: %.2f%%"),Wpn.CriticalStrikeChance*100.0f));
                StatLines.Add(FString::Printf(TEXT("초당 공격 횟수: %.2f"),Wpn.AttacksPerSecond));
            }
            else if (BaseRow->IsArmorBase())
            {
                const FMEOComputedArmorStats ArmorStats = UMEOStatComponent::ComputeArmorStatsForItem(ItemInstance, *BaseRow);
                if (ArmorStats.Armor > 0.0f)
                    StatLines.Add(FString::Printf(TEXT("방어도: %.0f"), ArmorStats.Armor));
                if (ArmorStats.Evasion > 0.0f)
                    StatLines.Add(FString::Printf(TEXT("회피: %.0f"), ArmorStats.Evasion));
                if (ArmorStats.EnergyShield > 0.0f)
                    StatLines.Add(FString::Printf(TEXT("에너지 보호막: %.0f"), ArmorStats.EnergyShield));
            }
        }

        if (StatLines.Num() > 0)
        {
            BaseStatsText->SetText(FText::FromString(FString::Join(StatLines, TEXT("\n"))));
            BaseStatsText->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
        }
        else
        {
            BaseStatsText->SetVisibility(ESlateVisibility::Collapsed);
        }
    }

    //  3.요구 레벨 및 아이템 레벨(iLvl)
    if (RequirementsText)
    {
        const int32 ReqLvl = BaseRow ? BaseRow->RequiredLevel : 1;
        const FString ReqStr = FString::Printf(TEXT("아이템 레벨: %d | 요구 레벨: %d"), ItemInstance.ItemLevel, ReqLvl);
        RequirementsText->SetText(FText::FromString(ReqStr));
    }

    //  4. 고정 속성 (Implicit Modifiers)
    if (ImplicitModsText)
    {
        if (BaseRow && BaseRow->ImplicitModifiers.Num() > 0)
        {
            TArray<FString> ImplictLines;
            for (const FMEOItemModifierInstance& Mod : BaseRow->ImplicitModifiers)
            {
                ImplictLines.Add(FormatModifierLine(Mod, false));
            }
            ImplicitModsText->SetText(FText::FromString(FString::Join(ImplictLines, TEXT("\n"))));
            ImplicitModsText->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
        }
        else
        {
            ImplicitModsText->SetVisibility(ESlateVisibility::Collapsed);
        }
    }

    //  5. 접두/접미사 (Explicit Modifiers)
    if (ExplicitModsText)
    {
        if (ItemInstance.Modifiers.Num() > 0)
        {
            TArray<FString> ModLines;
            for (const FMEOItemModifierInstance& Mod : ItemInstance.Modifiers)
            {
                ModLines.Add(FormatModifierLine(Mod, true));
            }
            ExplicitModsText->SetText(FText::FromString(FString::Join(ModLines, TEXT("\n"))));
            ExplicitModsText->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
        }
        else
        {
            ExplicitModsText->SetVisibility(ESlateVisibility::Collapsed);
        }
    }

    //  6. 타락(Corrupted) 상태 표시
    if (CorruptedText)
    {
        if (ItemInstance.bIsCorrupted)
        {
            CorruptedText->SetText(FText::FromString(TEXT("타락함 (Corrupted)")));
            CorruptedText->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
        }
        else
        {
            CorruptedText->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
}

FLinearColor UMEOItemTooltipWidget::GetRarityHeaderColor(EMEOItemRarity Rarity)
{
    switch (Rarity)
    {
    case EMEOItemRarity::Normal:    return FLinearColor(0.28f, 0.28f, 0.30f, 0.95f);    //  회백색
    case EMEOItemRarity::Magic:     return FLinearColor(0.15f, 0.32f, 0.72f, 0.95f);    //  파란색
    case EMEOItemRarity::Rare:      return FLinearColor(0.68f, 0.56f, 0.12f, 0.95f);    //  노란색
    case EMEOItemRarity::Unique:    return FLinearColor(0.72f, 0.30f, 0.08f, 0.95f);    //  주황색
    default:                        return FLinearColor(0.20f, 0.20f, 0.20f, 0.95f);    //  이건 미확인 인가?
    }
}

FString UMEOItemTooltipWidget::FormatModifierLine(const FMEOItemModifierInstance& Mod, bool bShowTier)
{
    const FString TierPrefix = bShowTier ? FString::Printf(TEXT("[T%d]"), Mod.Tier) : TEXT("");
    const FName Tag = Mod.StatTag;
    const float Val = Mod.RolledValue;

    if (Tag == FName("Stat.Life.Flat"))                             return TierPrefix + FString::Printf(TEXT("최대 생명력 +%.0f"), Val);
    if (Tag == FName("Stat.Life.Increased"))                        return TierPrefix + FString::Printf(TEXT("최대 생명력 %.0f%% 증가"), Val*100.0f);
    if (Tag == FName("Stat.Mana.Flat"))                             return TierPrefix + FString::Printf(TEXT("최대 마나 +%.0f"), Val);
    if (Tag == FName("Stat.Mana.Increased"))                        return TierPrefix + FString::Printf(TEXT("최대 마나 %.0f%% 증가"), Val * 100.0f);

    if (Tag == FName("Stat.Damage.Physical.Flat"))                  return TierPrefix + FString::Printf(TEXT("물리 피해 +%.0f 추가"), Val);
    if (Tag == FName("Stat.Damage.Physical.Increased"))             return TierPrefix + FString::Printf(TEXT("물리 피해 %.0f%% 증가"), Val * 100.0f);
    if (Tag == FName("Stat.Damage.Fire.Flat"))                      return TierPrefix + FString::Printf(TEXT("화염 피해 +%.0f 추가"), Val);
    if (Tag == FName("Stat.Damage.Fire.Increased"))                 return TierPrefix + FString::Printf(TEXT("화염 피해 %.0f%% 증가"), Val * 100.0f);
    if (Tag == FName("Stat.Damage.Cold.Flat"))                      return TierPrefix + FString::Printf(TEXT("냉기 피해 +%.0f 추가"), Val);
    if (Tag == FName("Stat.Damage.Cold.Increased"))                 return TierPrefix + FString::Printf(TEXT("냉기 피해 %.0f%% 증가"), Val * 100.0f);
    if (Tag == FName("Stat.Damage.Lightning.Flat"))                 return TierPrefix + FString::Printf(TEXT("번개 피해 +%.0f 추가"), Val);
    if (Tag == FName("Stat.Damage.Lightning.Increased"))            return TierPrefix + FString::Printf(TEXT("번개 피해 %.0f%% 증가"), Val * 100.0f);
    if (Tag == FName("Stat.Damage.Chaos.Flat"))                     return TierPrefix + FString::Printf(TEXT("카오스 피해 +%.0f 추가"), Val);
    if (Tag == FName("Stat.Damage.Chaos.Increased"))                return TierPrefix + FString::Printf(TEXT("카오스 피해 %.0f%% 증가"), Val * 100.0f);

    if (Tag == FName("Stat.CritChance.Percent"))                    return TierPrefix + FString::Printf(TEXT("치명타 확률 %.0f%% 증가"), Val * 100.0f);
    if (Tag == FName("Stat.CritMulti.Percent"))                     return TierPrefix + FString::Printf(TEXT("치명타 피해 배율 +%.0f%% 증가"), Val * 100.0f);
    if (Tag == FName("Stat.AttackSpeed.Percent"))                   return TierPrefix + FString::Printf(TEXT("공격 속도 %.0f%% 증가"), Val * 100.0f);
    if (Tag == FName("Stat.Accuracy.Flat"))                         return TierPrefix + FString::Printf(TEXT("명중률 +%.0f 증가"), Val);

    if (Tag == FName("Stat.Armor.Flat"))                            return TierPrefix + FString::Printf(TEXT("방어도 +%.0f"), Val);
    if (Tag == FName("Stat.Armor.Increased"))                       return TierPrefix + FString::Printf(TEXT("방어도 %.0f%% 증가"), Val*100.0f);
    if (Tag == FName("Stat.Evasion.Flat"))                          return TierPrefix + FString::Printf(TEXT("회피 +%.0f"), Val);
    if (Tag == FName("Stat.Evasion.Increased"))                     return TierPrefix + FString::Printf(TEXT("회피 %.0f%% 증가"), Val*100.0f);
    if (Tag == FName("Stat.EnergyShield.Flat"))                     return TierPrefix + FString::Printf(TEXT("에너지 보호막 +%.0f"), Val);
    if (Tag == FName("Stat.EnergyShield.Increased"))                return TierPrefix + FString::Printf(TEXT("에너지 보호막 %.0f%% 증가"), Val*100.0f);

    if (Tag == FName("Stat.FireRes.Percent"))                       return TierPrefix + FString::Printf(TEXT("화염 저항 +%.0f%%"), Val * 100.0f);
    if (Tag == FName("Stat.ColdRes.Percent"))                       return TierPrefix + FString::Printf(TEXT("냉기 저항 +%.0f%%"), Val * 100.0f);
    if (Tag == FName("Stat.LightningRes.Percent"))                  return TierPrefix + FString::Printf(TEXT("번개 저항 +%.0f%%"), Val * 100.0f);
    if (Tag == FName("Stat.ChaosRes.Percent"))                      return TierPrefix + FString::Printf(TEXT("카오스 저항 +%.0f%%"), Val * 100.0f);

    return TierPrefix + FString::Printf(TEXT("%s : %.2f"), *Tag.ToString(), Val);
    
}

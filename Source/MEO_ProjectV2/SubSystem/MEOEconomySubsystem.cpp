// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/SubSystem/MEOEconomySubsystem.h"
#include "MEO_ProjectV2/SubSystem/MEODropSubsystem.h"
#include "MEO_ProjectV2/SubSystem/MEODiceSubsystem.h"
#include "Engine/World.h"

EMEOCraftingResult UMEOEconomySubsystem::CanApplyCurrencyOrb(const FMEOInventoryItemInstance& TargetItem, EMEOCurrencyType CurrencyType) const
{
    if (!TargetItem.IsValid())
    {
        return EMEOCraftingResult::InvalidItem;
    }

    if (TargetItem.bIsCorrupted)
    {
        return EMEOCraftingResult::ItemIsCorrupted;
    }

    int32 PrefixCount = 0;
    int32 SuffixCount = 0;
    CountAffixSlots(TargetItem, PrefixCount, SuffixCount);
    const int32 TotalExplicitAffixes = PrefixCount + SuffixCount;

    switch (CurrencyType)
    {
    case EMEOCurrencyType::Transmutation:
        return (TargetItem.Rarity == EMEOItemRarity::Normal)
            ? EMEOCraftingResult::Success
            : EMEOCraftingResult::InvalidRarityForOrb;

    case EMEOCurrencyType::Augmentation:
        if (TargetItem.Rarity != EMEOItemRarity::Magic) return EMEOCraftingResult::InvalidRarityForOrb;
        return(TotalExplicitAffixes < 2) ? EMEOCraftingResult::Success : EMEOCraftingResult::InvalidRarityForOrb;
    
    case EMEOCurrencyType::Alteration:
        return (TargetItem.Rarity == EMEOItemRarity::Magic)
            ? EMEOCraftingResult::Success
            : EMEOCraftingResult::InvalidItem;

    case EMEOCurrencyType::Regal:
        return (TargetItem.Rarity == EMEOItemRarity::Magic)
            ? EMEOCraftingResult::Success
            : EMEOCraftingResult::InvalidRarityForOrb;

    case EMEOCurrencyType::Exalted:
        if (TargetItem.Rarity != EMEOItemRarity::Rare) return EMEOCraftingResult::InvalidRarityForOrb;
        return (TotalExplicitAffixes < 6) ? EMEOCraftingResult::Success : EMEOCraftingResult::AffixSlotFull;

    case EMEOCurrencyType::Chaos:
        if (TargetItem.Rarity != EMEOItemRarity::Rare)return EMEOCraftingResult::InvalidRarityForOrb;
        return (TotalExplicitAffixes > 0) ? EMEOCraftingResult::Success : EMEOCraftingResult::NoAffixToModify;

    case EMEOCurrencyType::Vaal:
        //  타락되지 않은 모든 등급(고유 포함)에 적용 가능
        return EMEOCraftingResult::Success;

    default:
        return EMEOCraftingResult::InvalidRarityForOrb;
    }
}

EMEOCraftingResult UMEOEconomySubsystem::ApplyCurrencyOrb(
    FMEOInventoryItemInstance& TargetItem,
    EMEOCurrencyType CurrencyType,
    UDataTable* AffixDataTable,
    const UDataTable* ItemBaseDataTable)
{
    UWorld* World = GetWorld();
    // 서버 권한 검증 (클라이언트 단독 실행 차단)
    if (!World || World->GetNetMode() == NM_Client)
    {
        return EMEOCraftingResult::NotServerAuthority;
    }

    // 대상 아이템의 희귀도/타락 여부/빈 슬롯 등 화폐 적용 가능 여부 사전 검사
    const EMEOCraftingResult PreCheck = CanApplyCurrencyOrb(TargetItem, CurrencyType);
    if (PreCheck != EMEOCraftingResult::Success)
    {
        OnItemCrafted.Broadcast(TargetItem.InstanceId, CurrencyType, PreCheck);
        return PreCheck;
    }

    UMEODiceSubsystem* DiceSub = World->GetSubsystem<UMEODiceSubsystem>();
    EMEOCraftingResult FinalResult = EMEOCraftingResult::Success;

    // ItemBaseDataTable을 함께 전달하여 대상 장비의 ItemTags(무기/방어구/장신구 등)에 맞는 접사만 추첨
    switch (CurrencyType)
    {
    case EMEOCurrencyType::Transmutation:
    {
        // 진화의 오브 : 일반(Normal) -> 마법(Magic) 등급 업그레이드 후 접사 1~2개 부여 (각 슬롯 최대 1개)
        TargetItem.Rarity = EMEOItemRarity::Magic;
        const int32 RollCount = (DiceSub && DiceSub->RollChance(0.5f)) ? 2 : 1;
        for (int32 i = 0; i < RollCount; ++i)
        {
            if (!TryAddRandomAffix(TargetItem, AffixDataTable, ItemBaseDataTable, 1) && i == 0)
            {
                FinalResult = EMEOCraftingResult::NoVaildAffixInPool;
            }
        }
        break;
    }
    case EMEOCurrencyType::Augmentation:
    {
        // 확장의 오브 : 마법(Magic) 아이템의 비어 있는 슬롯(접두 또는 접미)에 접사 1개 추가
        if (!TryAddRandomAffix(TargetItem, AffixDataTable, ItemBaseDataTable, 1))
        {
            FinalResult = EMEOCraftingResult::NoVaildAffixInPool;
        }
        break;
    }
    case EMEOCurrencyType::Alteration:
    {
        // 변화의 오브 : 기존 고정 속성(Implicit)은 유지하고 접두/접미사만 모두 제거한 뒤 마법 접사 1~2개 재굴림
        TargetItem.Modifiers.RemoveAll([](const FMEOItemModifierInstance& Mod)
            {
                return Mod.SlotType != EMEOAffixSlot::Implicit;
            }
        );

        const int32 RollCount = (DiceSub && DiceSub->RollChance(0.5f)) ? 2 : 1;
        for (int32 i = 0; i < RollCount; ++i)
        {
            if (!TryAddRandomAffix(TargetItem, AffixDataTable, ItemBaseDataTable, 1) && i == 0)
            {
                FinalResult = EMEOCraftingResult::NoVaildAffixInPool;
            }
        }
        break;
    }
    case EMEOCurrencyType::Regal:
    {
        // 제왕의 오브 : 마법(Magic) -> 희귀(Rare) 등급 업그레이드 후 기존 옵션 보존 상태에서 접사 1개 추가 (슬롯당 최대 3개)
        TargetItem.Rarity = EMEOItemRarity::Rare;
        if (!TryAddRandomAffix(TargetItem, AffixDataTable, ItemBaseDataTable, 3))
        {
            FinalResult = EMEOCraftingResult::NoVaildAffixInPool;
        }
        break;
    }
    case EMEOCurrencyType::Exalted:
    {
        // 엑잘티드 오브 : 희귀(Rare) 아이템의 빈 접두/접미사 슬롯에 신규 접사 1개 추가 (최대 6개)
        if (!TryAddRandomAffix(TargetItem, AffixDataTable, ItemBaseDataTable, 3))
        {
            FinalResult = EMEOCraftingResult::NoVaildAffixInPool;
        }
        break;
    }
    case EMEOCurrencyType::Chaos:
    {
        // 카오스 오브 (PoE2 방식) : 희귀(Rare) 아이템의 기존 접사 1개를 무작위로 제거한 뒤 새로운 접사 1개 추가
        if (TryRemoveRandomAffix(TargetItem))
        {
            if (!TryAddRandomAffix(TargetItem, AffixDataTable, ItemBaseDataTable, 3))
            {
                FinalResult = EMEOCraftingResult::NoVaildAffixInPool;
            }
        }
        else
        {
            FinalResult = EMEOCraftingResult::NoAffixToModify;
        }
        break;
    }
    case EMEOCurrencyType::Vaal:
    {
        // 바알 오브 : 아이템을 타락(Corrupted) 상태로 잠그고 4가지 타락 변이 중 하나를 적용
        FinalResult = ApplyVaalCorruption(TargetItem, AffixDataTable, ItemBaseDataTable);
        break;
    }
    default:
    {
        FinalResult = EMEOCraftingResult::InvalidRarityForOrb;
        break;
    }
    }

    OnItemCrafted.Broadcast(TargetItem.InstanceId, CurrencyType, FinalResult);
    return FinalResult;
}

void UMEOEconomySubsystem::CountAffixSlots(const FMEOInventoryItemInstance& Item, int32& OutPrefixCount, int32& OutSuffixCount) const
{
    OutPrefixCount = 0;
    OutSuffixCount = 0;

    for (const FMEOItemModifierInstance& Mod : Item.Modifiers)
    {
        if (Mod.SlotType == EMEOAffixSlot::Prefix)
        {
            OutPrefixCount++;
        }
        else if (Mod.SlotType == EMEOAffixSlot::Suffix)
        {
            OutSuffixCount++;
        }
    }
}

bool UMEOEconomySubsystem::TryAddRandomAffix(FMEOInventoryItemInstance& Item, UDataTable* AffixDataTable,const UDataTable* ItemBaseDataTable, int32 MaxPerSlot) const
{
    UWorld* World = GetWorld();
    UMEODropSubsystem* DropSub = World ? World->GetSubsystem<UMEODropSubsystem>() : nullptr;
    UMEODiceSubsystem* DiceSub = World ? World->GetSubsystem<UMEODiceSubsystem>() : nullptr;
    if (!DropSub || !DiceSub || !AffixDataTable)
    {
        return false;
    }

    int32 PrefixCount = 0;
    int32 SuffixCount = 0;
    CountAffixSlots(Item, PrefixCount, SuffixCount);

    //  슬룻이 꽉찼는지 확인
    TArray<EMEOAffixSlot> AvailableSlots;
    if (PrefixCount < MaxPerSlot)AvailableSlots.Add(EMEOAffixSlot::Prefix);
    if (SuffixCount < MaxPerSlot)AvailableSlots.Add(EMEOAffixSlot::Suffix);

    if (AvailableSlots.Num() == 0)
    {
        return false;
    }

    //  비어 있는 슬룻 중 하나를 무작위 선택
    const EMEOAffixSlot ChosenSlot = (AvailableSlots.Num() == 1)
        ? AvailableSlots[0]                                         //  비어있는 슬룻이 1개라면 그 슬룻을 선택(EMEOAffixSlot[1]이 없다는뜻)
        : AvailableSlots[DiceSub->RollChance(0.5f) ? 1 : 0];        //  Prefix 와 Suffix 둘중에 빈슬룻을 선택 AvailableSlots[0] , AvailableSlots[1]

    //  이미 붙어있는동일 스텟 그룹 제외 목록 수집
    TArray<FName> ExcludedTags;
    ExcludedTags.Reserve(Item.Modifiers.Num());
    for (const FMEOItemModifierInstance& Existing : Item.Modifiers)
    {
        ExcludedTags.Add(Existing.StatTag);
    }

    FGameplayTagContainer TargetItemTags;
    if (ItemBaseDataTable)
    {
        if (const FMEOItemBaseRow* BaseRow = ItemBaseDataTable->FindRow<FMEOItemBaseRow>(Item.ItemBaseRowName, TEXT("TryAddRandomAffix")))
        {
            TargetItemTags = BaseRow->ItemTags;
        }
    }

    FMEOItemModifierInstance NewAffix;
    if (DropSub->RollRandomAffixFromTable(AffixDataTable, Item.ItemLevel, ChosenSlot, ExcludedTags,TargetItemTags,NewAffix))  
    {
        Item.Modifiers.Add(NewAffix);
        return true;
        //  왜 화폐적용해서 랜덤 돌리는게 DropSub에 있는지 잠깐 고민을 해봤는데
        //  에초에 드랍 아이템에 마법이나 희귀 아이템에 접사 붙여야하니깐 대분류로 드랍서브시스템에 있는건가?
        //  어차피 NewAffix에 랜덤 접사가 붙기만 하면 되니깐,RollRandomAffixFromTable위치 같은건 어디여도 상관없는건가?
        //  상관없다.
        
    }

    return false;
}

bool UMEOEconomySubsystem::TryRemoveRandomAffix(FMEOInventoryItemInstance& Item) const
{
    UMEODiceSubsystem* DiceSub = GetWorld()  ? GetWorld()->GetSubsystem<UMEODiceSubsystem>() : nullptr;

    if (!DiceSub)
    {
        return false;
    }

    //  고정 속성(Implicit)을 제외한 접두/접미사 인덱스만 수집
    TArray<int32> RemovableIndices;
    for (int32 i = 0; i < Item.Modifiers.Num(); ++i)
    {
        if (Item.Modifiers[i].SlotType != EMEOAffixSlot::Implicit)
        {
            RemovableIndices.Add(i);
        }
    }
    if (RemovableIndices.Num() == 0)
    {
        return false;
    }

    const int32 Pick = FMath::Clamp(FMath::RoundToInt(DiceSub->RollDice(1, RemovableIndices.Num(), -1.0f)), 0, RemovableIndices.Num() - 1);
    Item.Modifiers.RemoveAtSwap(RemovableIndices[Pick]);
    return true;
}

EMEOCraftingResult UMEOEconomySubsystem::ApplyVaalCorruption(
    FMEOInventoryItemInstance& Item,
    UDataTable* AffixDataTable,
    const UDataTable* ItemBaseDataTable) const
{
    // 타락 플래그 영구 활성화 (이후 모든 화폐 오브 사용 불가)
    Item.bIsCorrupted = true;

    UMEODropSubsystem* DropSub = GetWorld() ? GetWorld()->GetSubsystem<UMEODropSubsystem>() : nullptr;
    UMEODiceSubsystem* DiceSub = GetWorld() ? GetWorld()->GetSubsystem<UMEODiceSubsystem>() : nullptr;
    if (!DiceSub || !DropSub)
    {
        return EMEOCraftingResult::Success;
    }

    // 대상 아이템의 분류/무기군 태그(ItemTags) 조회 (타락 고정 속성 및 접사 풀 필터링용)
    FGameplayTagContainer TargetItemTags;
    if (ItemBaseDataTable)
    {
        if (const FMEOItemBaseRow* BaseRow = ItemBaseDataTable->FindRow<FMEOItemBaseRow>(Item.ItemBaseRowName, TEXT("ApplyVaalCorruption")))
        {
            TargetItemTags = BaseRow->ItemTags;
        }
    }

    // 4가지 타락 변이 결과를 각각 25% 확률로 균등 추첨
    const int32 Outcome = FMath::RoundToInt(DiceSub->RollDice(1, 4, 0.0f));
    switch (Outcome)
    {
    case 1:
        // [결과 1 - 25%] 외형/옵션 변화 없음 (타락 잠금만 적용)
        break;

    case 2:
    {
        // [결과 2 - 25%] 대상 아이템 태그에 허용된 타락 전용 고정 속성(Implicit) 1개 부여
        TArray<FName> EmptyExclusions;
        FMEOItemModifierInstance VaalImplicit;
        if (DropSub->RollRandomAffixFromTable(AffixDataTable, Item.ItemLevel, EMEOAffixSlot::Implicit, EmptyExclusions, TargetItemTags, VaalImplicit))
        {
            Item.Modifiers.Add(VaalImplicit);
        }
        break;
    }

    case 3:
    {
        // [결과 3 - 25%] 고유(Unique) 등급이 아닐 경우 기존 접사 1개 제거 후 신규 접사 1개 추가 변이
        if (Item.Rarity != EMEOItemRarity::Unique)
        {
            const int32 MaxSlot = (Item.Rarity == EMEOItemRarity::Rare) ? 3 : 1;
            TryRemoveRandomAffix(Item);
            TryAddRandomAffix(Item, AffixDataTable, ItemBaseDataTable, MaxSlot);
        }
        break;
    }

    case 4:
    default:
    {
        // [결과 4 - 25%] 고유(Unique) 등급이 아닐 경우 희귀(Rare) 등급으로 강제 변환 후 접사 4~6개 전체 재굴림 (Brick 또는 대박)
        if (Item.Rarity != EMEOItemRarity::Unique)
        {
            Item.Rarity = EMEOItemRarity::Rare;
            Item.Modifiers.RemoveAll([](const FMEOItemModifierInstance& Mod)
                {
                    return Mod.SlotType != EMEOAffixSlot::Implicit;
                });

            const int32 NewCount = FMath::RoundToInt(DiceSub->RollDice(1, 3, 3.0f)); // 4~6개
            for (int32 i = 0; i < NewCount; ++i)
            {
                TryAddRandomAffix(Item, AffixDataTable, ItemBaseDataTable, 3);
            }
        }
        break;
    }
    }

    return EMEOCraftingResult::Success;
}

// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "Net/UnrealNetwork.h"

// Sets default values for this component's properties
UMEOStatComponent::UMEOStatComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);


}


// Called when the game starts
void UMEOStatComponent::BeginPlay()
{
	Super::BeginPlay();
    if (GetOwner() && GetOwner()->HasAuthority() && !bResourceInitialized)
    {
        ResourcePool.MaxHealth = BaseMaxHealth;
        ResourcePool.CurrentHealth = BaseMaxHealth;
        ResourcePool.MaxMana = BaseMaxMana;
        ResourcePool.CurrentMana = BaseMaxMana;
    }
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(
            RegenTimerHandle,
            this,
            &UMEOStatComponent::HandleResourceRegenTick,
            0.1f,
            true
        );
    }
	
}

void UMEOStatComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(UMEOStatComponent, ActiveWeaponSet);
    DOREPLIFETIME(UMEOStatComponent, CachedStatSnapshot);
    DOREPLIFETIME(UMEOStatComponent, ResourcePool);
    DOREPLIFETIME(UMEOStatComponent, bIsDead);
    DOREPLIFETIME(UMEOStatComponent, ActiveWeaponStats);
    DOREPLIFETIME(UMEOStatComponent, bIsImmortal);
}

void UMEOStatComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UWorld* World = GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(RegenTimerHandle);
    }

    Super::EndPlay(EndPlayReason);
}

void UMEOStatComponent::RecalculateAllStats(const TMap<EMEOEquipmentSlot, FMEOInventoryItemInstance>& EquippedItems, const TArray<FName>& ActivePassiveNodes)
{
    UE_LOG(LogTemp, Warning, TEXT("[MEO RecalcEnter] Owner=%s | Auth=%d | PassiveDT=%s | ActiveCount=%d"),
        *GetNameSafe(GetOwner()),
        (GetOwner() && GetOwner()->HasAuthority()) ? 1 : 0,
        PassiveTreeDataTable ? TEXT("OK") : TEXT("NULL"),
        ActivePassiveNodes.Num()
    );

    if (!GetOwner() || !GetOwner()->HasAuthority())
    {
        return;
    }

    AggregatedTagStats.Empty();
    ActiveWeaponStats = FMEOComputedWeaponStats();
    EquipmentComputedArmor          = 0.0f;
    EquipmentComputedEvasion        = 0.0f;
    EquipmentComputedEnergyShield   = 0.0f;

    auto IsWeaponLocalTag = [](FName Tag) -> bool
        {
            return Tag == FName("Stat.Damage.Physical.Flat")
                || Tag == FName("Stat.Damage.Physical.Increased")
                || Tag == FName("Stat.Damage.Fire.Flat")
                || Tag == FName("Stat.Damage.Cold.Flat")
                || Tag == FName("Stat.Damage.Lightning.Flat")
                || Tag == FName("Stat.Damage.Chaos.Flat")
                || Tag == FName("Stat.CritChance.Percent")
                || Tag == FName("Stat.AttackSpeed.Percent");
        };

    auto IsArmorLocalTag = [](FName Tag) -> bool
        {
            return Tag == FName("Stat.Armor.Flat")
                || Tag == FName("Stat.Armor.Increased")
                || Tag == FName("Stat.Evasion.Flat")
                || Tag == FName("Stat.Evasion.Increased")
                || Tag == FName("Stat.EnergyShield.Flat")
                || Tag == FName("Stat.EnergyShield.Increased");
        };

    //  1.장착 중인 장버의 접사(Modifiers) 수치 집계 (비활성 무기 세트는 제외)
    for (const TPair<EMEOEquipmentSlot, FMEOInventoryItemInstance>& Pair : EquippedItems)
    {
        const EMEOEquipmentSlot Slot = Pair.Key;
        // 1번 세트 활성 시 -> 2번 세트(MainHand2, OffHand2) 제외
        if (ActiveWeaponSet == 1 && (Slot == EMEOEquipmentSlot::MainHand2 || Slot == EMEOEquipmentSlot::OffHand2))
        {
            continue;
        }

        // 2번 세트 활성 시 -> 1번 세트(MainHand1, OffHand1) 제외
        if (ActiveWeaponSet == 2 && (Slot == EMEOEquipmentSlot::MainHand1 || Slot == EMEOEquipmentSlot::OffHand1))
        {
            continue;
        }

        const FMEOInventoryItemInstance& Item = Pair.Value;
        if (!Item.IsValid())
        {
            continue;
        }

        const FMEOItemBaseRow* BaseRow = ItemBaseDataTable
            ? ItemBaseDataTable->FindRow<FMEOItemBaseRow>(Item.ItemBaseRowName, TEXT("RecalculateAllStats"))
            : nullptr;

        const bool bIsWeapon = BaseRow && BaseRow->IsWeaponBase();
        const bool bIsArmor = BaseRow && BaseRow->IsArmorBase();

        UE_LOG(LogTemp, Warning, TEXT("[MEO StatDebug] Slot=%d | Row=%s | DT=%s | BaseRow=%s | IsWeapon=%d"),
            (int32)Slot,
            *Item.ItemBaseRowName.ToString(),
            ItemBaseDataTable ? TEXT("OK") : TEXT("NULL"),
            BaseRow ? TEXT("OK") : TEXT("NULL"),
            bIsWeapon ? 1 : 0
        );

        if (bIsWeapon)
        {
            //  주무기 로컬 스펙 계산 (전투 Attack 스킬이 직접 참조)
            if (Slot == EMEOEquipmentSlot::MainHand1 || Slot == EMEOEquipmentSlot::MainHand2)
            {
                ActiveWeaponStats = ComputeWeaponStatsForItem(Item, *BaseRow);
            }
        }

        if (bIsArmor)
        {
            //  방어구 부위별 로컬 방어 수치 계산 후 장비 합산 풀에 누적
            const FMEOComputedArmorStats PieceArmor = ComputeArmorStatsForItem(Item, *BaseRow);
            EquipmentComputedArmor        += PieceArmor.Armor;
            EquipmentComputedEvasion      += PieceArmor.Evasion;
            EquipmentComputedEnergyShield += PieceArmor.EnergyShield;
        }

        //  로컬로 소모되지 않은 글로벌 속성(생명력,마나,저항,글로벌 피해 등)만 AggregatedTagStats에 합산
        auto AccumulateGlobalOnly = [&](const FMEOItemModifierInstance& Mod)
            {
                if (Mod.StatTag.IsNone()) return;
                if (bIsWeapon && IsWeaponLocalTag(Mod.StatTag)) return;
                if (bIsArmor && IsArmorLocalTag(Mod.StatTag)) return;

                AggregatedTagStats.FindOrAdd(Mod.StatTag) += Mod.RolledValue;

                //  범위형 접사(반지/장갑의 화염 피해 5~12 추가 등)는 최대치도 별도 키로 누적
                if (Mod.IsRangeModifier())
                {
                    const FName MaxTag = FName(*(Mod.StatTag.ToString() + TEXT(".Max")));
                    AggregatedTagStats.FindOrAdd(MaxTag) += Mod.GetEffectiveMaxValue();
                }
            };
        if (BaseRow)
        {
            for (const FMEOItemModifierInstance& ImplicitMod : BaseRow->ImplicitModifiers)
            {
                AccumulateGlobalOnly(ImplicitMod);
            }
        }
        for (const FMEOItemModifierInstance& Mod : Item.Modifiers)
        {
            AccumulateGlobalOnly(Mod);
        }
    }   //  <- 여기 까지가 EquippedItems 반복문

    //  1-2 활성화된 패시브 트리 노드의 StatModifiers 합산 (글로벌 스텟 풀에 누적)
    if (PassiveTreeDataTable)
    {
        for (const FName& NodeId : ActivePassiveNodes)
        {
            if (NodeId.IsNone())
            {
                continue;
            }

            if (const FMEOPassiveNodeTableRow* NodeRow = PassiveTreeDataTable->FindRow<FMEOPassiveNodeTableRow>(NodeId, TEXT("RecalculateAllStats")))
            {
                for (const TPair<FName, float>& StatPair : NodeRow->StatModifiers)
                {
                    if (!StatPair.Key.IsNone())
                    {
                        AggregatedTagStats.FindOrAdd(StatPair.Key) += StatPair.Value;
                    }
                }
            }
        }
        UE_LOG(LogTemp, Warning, TEXT("[MEO PassiveStat] DT=%s | ActiveCount=%d | FlatLife=%.1f | MaxHP=%.1f"),
            PassiveTreeDataTable ? TEXT("OK") : TEXT("NULL"),
            ActivePassiveNodes.Num(),
            GetStatValueByTag(FName("Stat.Life.Flat")),
            ResourcePool.MaxHealth
        );
    }

    //  2. 태그 맵에서 공격,방어 스냅샷 및 자원 상한선 재구축
    RebuildStatSnapshotFromTagMap();

    const float FlatLife = GetStatValueByTag(FName("Stat.Life.Flat"));
    const float IncLife = GetStatValueByTag(FName("Stat.Life.Increased"));
    ResourcePool.MaxHealth = FMath::Max(0.0f, (BaseMaxHealth + FlatLife) * (1.0f + IncLife));
    ResourcePool.CurrentHealth = FMath::Min(ResourcePool.CurrentHealth, ResourcePool.MaxHealth);

    const float FlatMana = GetStatValueByTag(FName("Stat.Mana.Flat"));
    const float IncMana = GetStatValueByTag(FName("Stat.Mana.Increased"));
    ResourcePool.MaxMana = FMath::Max(0.0f, (BaseMaxMana + FlatMana) * (1.0f + IncMana));
    ResourcePool.CurrentMana = FMath::Min(ResourcePool.CurrentMana, ResourcePool.MaxMana);

    const float TotalFlatES = EquipmentComputedEnergyShield + GetStatValueByTag(FName("Stat.EnergyShield.Flat"));
    const float IncEs = GetStatValueByTag(FName("Stat.EnergyShield.Increased"));
    ResourcePool.MaxEnergyShield = FMath::Max(0.0f, TotalFlatES * (1.0f + IncEs));
    ResourcePool.CurrentEnergyShield = FMath::Min(ResourcePool.CurrentEnergyShield, ResourcePool.MaxEnergyShield);

    ResourcePool.MaxSpirit = FMath::Max(0.0f, GetStatValueByTag(FName("Stat.Spirit.Flat")));

    if (PassiveTreeDataTable && ItemBaseDataTable)
    {
        if (bPendingFillToMax)
        {
            ResourcePool.CurrentHealth = ResourcePool.MaxHealth;
            ResourcePool.CurrentMana = ResourcePool.MaxMana;
            ResourcePool.CurrentEnergyShield = ResourcePool.MaxEnergyShield;
            bPendingFillToMax = false;
        }
        else if (bPendingRestoreResources)
        {
            ResourcePool.CurrentHealth = FMath::Clamp(PendingRestoreHealth, 1.0f, ResourcePool.MaxHealth);
            ResourcePool.CurrentMana = FMath::Clamp(PendingRestoreMana, 1.0f, ResourcePool.MaxMana);
            ResourcePool.CurrentEnergyShield = FMath::Clamp(PendingRestoreEnergyShield, 1.0f, ResourcePool.MaxEnergyShield);
            bResourceInitialized = true;
        }
    }

    OnRep_ResourcePool();
}

//  데미지가 들어오면 브로드 캐스트를 관리해주는 함수
void UMEOStatComponent::ApplyMitigatedDamage(float HealthDamage, float EnergyShieldDamage)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || bIsDead)
    {
        return;
    }

    //  ES에 데미지가 들어온다면?
    if (EnergyShieldDamage > 0.0f)
    {
        ResourcePool.CurrentEnergyShield = FMath::Max(0.0f, ResourcePool.CurrentEnergyShield - EnergyShieldDamage);
        OnEnergyShieldChanged.Broadcast(ResourcePool.CurrentEnergyShield, ResourcePool.MaxEnergyShield);
    }

    //  체력에 데미지가 들어온다면?
    if (HealthDamage > 0.0f)
    {
        ResourcePool.CurrentHealth = FMath::Max(0.0f, ResourcePool.CurrentHealth - HealthDamage);
        OnHealthChanged.Broadcast(ResourcePool.CurrentHealth, ResourcePool.MaxHealth);

        if (ResourcePool.CurrentHealth <= 0.0f)
        {
            if (bIsImmortal)
            {
                //  불사 대상은  사망 처리 대신 체력 즉시 풀 회복 (OnActorDied 미호출)
                ResourcePool.CurrentHealth = ResourcePool.MaxHealth;
                OnHealthChanged.Broadcast(ResourcePool.CurrentHealth, ResourcePool.MaxHealth);
            }
            else
            {
                HandleDeath();
            }
        }
    }
}
//  회복 할때 호출하는 함수.
void UMEOStatComponent::RestoreResources(float HealthRestore, float ManaRestore, float EnergySieldRestore)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || bIsDead)
    {
        return;
    }
    if (!FMath::IsNearlyZero(HealthRestore))
    {
        ResourcePool.CurrentHealth = FMath::Clamp(ResourcePool.CurrentHealth + HealthRestore, 0.0f, ResourcePool.MaxHealth);
        OnHealthChanged.Broadcast(ResourcePool.CurrentHealth, ResourcePool.MaxHealth);
    }

    if (!FMath::IsNearlyZero(ManaRestore))
    {
        ResourcePool.CurrentMana = FMath::Clamp(ResourcePool.CurrentMana + ManaRestore, 0.0f, ResourcePool.MaxMana);
        OnManaChanged.Broadcast(ResourcePool.CurrentMana, ResourcePool.MaxMana);
    }

    if (!FMath::IsNearlyZero(EnergySieldRestore))
    {
        ResourcePool.CurrentEnergyShield = FMath::Clamp(ResourcePool.CurrentEnergyShield+ EnergySieldRestore,0.0f,ResourcePool.MaxEnergyShield);
        OnEnergyShieldChanged.Broadcast(ResourcePool.CurrentEnergyShield, ResourcePool.MaxEnergyShield);
    }
}

void UMEOStatComponent::SetActiveWeaponSet(int32 NewWeaponSetIndex)
{
    if (GetOwner() && GetOwner()->HasAuthority())
    {
        ActiveWeaponSet = FMath::Clamp(NewWeaponSetIndex, 1, 2);
    }
}

FMEOCombatStatSnapshot UMEOStatComponent::GetCombatStatSnapshot() const
{
    FMEOCombatStatSnapshot Snapshot = CachedStatSnapshot;
    //  최신 잔여 에너지 보호막 수치를 실시간 동기화
    Snapshot.CurrentEnergyShield = ResourcePool.CurrentEnergyShield;
    return Snapshot;
}

FMEODamagePool UMEOStatComponent::GetAddedFlatDamagePool() const
{
    FMEODamagePool FlatPool;
    FlatPool.Physical   = GetStatValueByTag(FName("Stat.Damage.Physical.Flat"));
    FlatPool.Fire       = GetStatValueByTag(FName("Stat.Damage.Fire.Flat"));
    FlatPool.Cold       = GetStatValueByTag(FName("Stat.Damage.Cold.Flat"));
    FlatPool.Lightning  = GetStatValueByTag(FName("Stat.Damage.Lightning.Flat"));
    FlatPool.Chaos      = GetStatValueByTag(FName("Stat.Damage.Chaos.Flat"));

    return FlatPool;
}

FMEODamagePool UMEOStatComponent::GetAddedFlatDamageMaxPool() const
{
    const FMEODamagePool MinPool = GetAddedFlatDamagePool();
    FMEODamagePool MaxPool;
    MaxPool.Physical    = FMath::Max(MinPool.Physical,      GetStatValueByTag(FName("Stat.Damage.Physical.Flat.Max")));
    MaxPool.Fire        = FMath::Max(MinPool.Fire,          GetStatValueByTag(FName("Stat.Damage.Fire.Flat.Max")));
    MaxPool.Cold        = FMath::Max(MinPool.Cold,          GetStatValueByTag(FName("Stat.Damage.Cold.Flat.Max")));
    MaxPool.Lightning   = FMath::Max(MinPool.Lightning,     GetStatValueByTag(FName("Stat.Damage.Lightning.Flat.Max")));
    MaxPool.Chaos       = FMath::Max(MinPool.Chaos,         GetStatValueByTag(FName("Stat.Damage.Chaos.Flat.Max")));

    return MaxPool;
}

float UMEOStatComponent::GetStatValueByTag(FName StatTag, float DefaultValue) const
{
    if (const float* Found = AggregatedTagStats.Find(StatTag))
    {
        return *Found;
    }
    return DefaultValue;

    //  슬슬 DB를 어떻게 구성해야할지 고민할때가 다가 오는것 같긴하네,
    //  오브를 바르는 행위는 장비 종류별(DT_CrowsBowOrb,DT_RingOrb 등등)DT를 찾아서 발라주면 될것 같은 느낌이 드는데,
    //  그 발라지는 주체는 동적 데이터라 DT로 구성하면 펑크날게 뻔하니깐,DA로 구성해줘야하나?
    //  예를들어 희귀 석궁이 있으면 레벨 이동할때나 게임을 끝때에는 저장이 되있어야하지만,
    //  오브를 바를때난 개조를 할때는 동적으로 변해야한단말이지?
    //  스킬은 말할것도 없지,예를 들어 '폭발 유탄' 이라는 스킬을 장착중이면
    //  해당 화염피해나,물리피해는 런타임에서 플레이어의 장비,저주,인게임 환경에따라 계속 동적으로 변할수있게 만들어야 한단말이지?
    //  근데이걸 DT로 정적변수로 만들면 큰일이 날수 있단말이지? 반드시 인게임에서 동적으로 값이 바뀌도록 해줘야하는데,이건 스킬을 만들때 주의깊게 파도록하자.
    //  스킬도 DA로 만들어야하나?흠....이 데이터를 다루는 것들이 뭐가있지?DT는 써봤고,DA는 쓴다면 이번이 처음이고, 다른툴이나 유틸리티가 존재할까?
    //  아니면 유틸리트를 만들어야할까? 만들어야한다면 만들예정
}
void UMEOStatComponent::SetItemBaseDataTable(UDataTable* InItemBaseDataTable)
{
    ItemBaseDataTable = InItemBaseDataTable;
}

FMEOComputedWeaponStats UMEOStatComponent::ComputeWeaponStatsForItem(const FMEOInventoryItemInstance& Item, const FMEOItemBaseRow& BaseRow)
{
    FMEOComputedWeaponStats Result;
    if (!Item.IsValid() || !BaseRow.IsWeaponBase())
    {
        return Result;
    }

    Result.bHasWeapon = true;

    float LocalFlatPhysMin = 0.0f,          LocalFlatPhysMax = 0.0f;
    float LocalIncPhys = 0.0f;
    float LocalFlatFireMin = 0.0f,          LocalFlatFireMax = 0.0f;
    float LocalFlatColdMin = 0.0f,          LocalFlatColdMax = 0.0f;
    float LocalFlatLightningMin = 0.0f,     LocalFlatLightningMax = 0.0f;
    float LocalFlatChaosMin = 0.0f,         LocalFlatChaosMax = 0.0f;
    float LocalIncCrit = 0.0f;
    float LocalIncAttackSpeed = 0.0;
    //  원소 %피해 증가가 빠져있는데? 그리고 여기서 이렇게 변수 코딩하는게 맞아? <- 맞는듯?
    //  이걸 구조체로 만들어서 관리할수는 없었을까?

    auto AccumulateLocalMod = [&](const FMEOItemModifierInstance& Mod)
        {
            const float MinVal = Mod.RolledValue;
            const float MaxVal = Mod.GetEffectiveMaxValue();

            if (Mod.StatTag == FName("Stat.Damage.Physical.Flat"))
            {
                LocalFlatPhysMin += MinVal;
                LocalFlatPhysMax += MaxVal;
            }
            else if (Mod.StatTag == FName("Stat.Damage.Physical.Increased"))    LocalIncPhys += Mod.RolledValue;
            else if (Mod.StatTag == FName("Stat.Damage.Fire.Flat"))
            {
                LocalFlatFireMin += MinVal;
                LocalFlatFireMax += MaxVal;
            }
            else if (Mod.StatTag == FName("Stat.Damage.Cold.Flat"))
            {
                LocalFlatColdMin += MinVal;
                LocalFlatColdMax += MaxVal;
            }
            else if (Mod.StatTag == FName("Stat.Damage.Lightning.Flat"))
            {
                LocalFlatLightningMin += MinVal;
                LocalFlatLightningMax += MaxVal;
            }
            else if (Mod.StatTag == FName("Stat.Damage.Chaos.Flat"))
            {
                LocalFlatChaosMin += MinVal;
                LocalFlatChaosMax += MaxVal;
            }
            else if (Mod.StatTag == FName("Stat.CritChance.Percent"))           LocalIncCrit += Mod.RolledValue;
            else if (Mod.StatTag == FName("Stat.AttackSpeed.Percent"))          LocalIncAttackSpeed += Mod.RolledValue;
        };
    //  흠....이걸 Function Library로 만들 필요까진 없으려나?
    //  만든 다면 어떻게 만들지?
    //  한다면 AccumulateLocalMod이게 아니라 ComputeWeaponStatsForItem 이쪽인가? 근데 어차피 캐릭터들은 다 UMEOStatComponent이걸 가지고 있을거니 상관없나?

    for (const FMEOItemModifierInstance& ImplicitMod : BaseRow.ImplicitModifiers)
    {
        AccumulateLocalMod(ImplicitMod);
    }
    for (const FMEOItemModifierInstance& Mod : Item.Modifiers)
    {
        AccumulateLocalMod(Mod);
    }

    // 물리 피해: 베이스 Min/Max에 각각의 로컬 플랫 Min/Max를 더한 뒤 물리 % 증가 곱연산
    const float PhysScale = FMath::Max(0.0f, 1.0f + LocalIncPhys);
    Result.MinDamage.Physical = (BaseRow.BasePhysicalDamageMin + LocalFlatPhysMin) * PhysScale;
    Result.MaxDamage.Physical = (BaseRow.BasePhysicalDamageMax + LocalFlatPhysMax) * PhysScale;

    //  원소/카오스 플랫 피해는 무기의 로컬 속성 피해로 합산
    Result.MinDamage.Fire       = LocalFlatFireMin;
    Result.MaxDamage.Fire       = LocalFlatFireMax;
    Result.MinDamage.Cold       = LocalFlatColdMin;
    Result.MaxDamage.Cold       = LocalFlatColdMax;
    Result.MinDamage.Lightning  = LocalFlatLightningMin;
    Result.MaxDamage.Lightning  = LocalFlatLightningMax;
    Result.MinDamage.Chaos      = LocalFlatChaosMin;
    Result.MaxDamage.Chaos      = LocalFlatChaosMax;
    //  음 이게 맞아? 이러면 (화염피해 10~10) 이 되버리는거 아니야? 원래는 (화염피해 3~18) 같이 나와야 하는데?
    //  <-반영이 되서 수정되었음.

    Result.CriticalStrikeChance = FMath::Clamp(BaseRow.BaseCritChance * (1.0f + LocalIncCrit), 0.0f, 1.0f);
    Result.AttacksPerSecond = FMath::Max(0.1f,BaseRow.BaseAttacksPerSecond * (1.0f + LocalIncAttackSpeed));

    return Result;
}

FMEOComputedArmorStats UMEOStatComponent::ComputeArmorStatsForItem(const FMEOInventoryItemInstance& Item, const FMEOItemBaseRow& BaseRow)
{
    FMEOComputedArmorStats Result;
    if (!Item.IsValid() || !BaseRow.IsArmorBase())
    {
        return Result;
    }

    float LocalFlatArmor = 0.0f, LocalIncArmor = 0.0f;
    float LocalFlatEvasion = 0.0f, LocalIncEvasion = 0.0f;
    float LocalFlatES = 0.0f, LocalIncES = 0.0f;

    auto AccumulateLocalMod = [&](const FMEOItemModifierInstance& Mod)
        {
            if (Mod.StatTag == FName("Stat.Armor.Flat"))                      LocalFlatArmor += Mod.RolledValue;
            else if (Mod.StatTag == FName("Stat.Armor.Increased"))            LocalIncArmor += Mod.RolledValue;     //  근데 RolledValue 이거 언제 돌리는거지?
            else if (Mod.StatTag == FName("Stat.Evasion.Flat"))               LocalFlatEvasion += Mod.RolledValue;
            else if (Mod.StatTag == FName("Stat.Evasion.Increased"))          LocalIncEvasion += Mod.RolledValue;
            else if (Mod.StatTag == FName("Stat.EnergyShield.Flat"))          LocalFlatES += Mod.RolledValue;
            else if (Mod.StatTag == FName("Stat.EnergyShield.Increased"))     LocalIncES += Mod.RolledValue;
        };

    for (const FMEOItemModifierInstance& ImplicitMod : BaseRow.ImplicitModifiers)
    {
        AccumulateLocalMod(ImplicitMod);
    }
    for (const FMEOItemModifierInstance& Mod : Item.Modifiers)
    {
        AccumulateLocalMod(Mod);
    }

    Result.Armor        = FMath::Max(0.0f, (BaseRow.BaseArmor + LocalFlatArmor)     * (1.0f + LocalIncArmor));
    Result.Evasion      = FMath::Max(0.0f, (BaseRow.BaseEvasion + LocalFlatEvasion) * (1.0f + LocalIncEvasion));
    Result.EnergyShield = FMath::Max(0.0f, (BaseRow.BaseEnergyShield + LocalFlatES) * (1.0f + LocalIncES));

    return Result;
}

void UMEOStatComponent::SetPassiveTreeDataTable(UDataTable* InPassiveTreeDataTable)
{
    PassiveTreeDataTable = InPassiveTreeDataTable;
}

void UMEOStatComponent::FillResourcesToMax()
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || bIsDead)
    {
        return;
    }

    ResourcePool.CurrentHealth = ResourcePool.MaxHealth;
    ResourcePool.CurrentMana = ResourcePool.MaxMana;
    ResourcePool.CurrentEnergyShield = ResourcePool.MaxEnergyShield;
    bResourceInitialized = true;

    // 아직 Passive/Item 테이블 계산 전(MaxHealth == BaseMaxHealth)이면
    // 다음 RecalculateAllStats()에서 최종 Max 기준으로 한 번 더 풀피 보정
    bPendingFillToMax = (!PassiveTreeDataTable || !ItemBaseDataTable);

    OnRep_ResourcePool();
}

void UMEOStatComponent::ApplyRestoredResources(float InHealth, float InMana, float InEnergyShield)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || bIsDead)
    {
        return;
    }

    //  아직 Passive/Item 테이블 계산 전이면 MaxHealth(100)에 잘리지 않도록 보류
    if (!PassiveTreeDataTable || !ItemBaseDataTable)
    {
        bPendingRestoreResources = true;
        PendingRestoreHealth = InHealth;
        PendingRestoreMana = InMana;
        PendingRestoreEnergyShield = InEnergyShield;
    }


    ResourcePool.CurrentHealth =            FMath::Clamp(InHealth, 1.0f, ResourcePool.MaxHealth);
    ResourcePool.CurrentMana =              FMath::Clamp(InMana, 1.0f, ResourcePool.MaxMana);
    ResourcePool.CurrentEnergyShield =      FMath::Clamp(InEnergyShield, 1.0f, ResourcePool.MaxEnergyShield);
    bResourceInitialized = true;
    OnRep_ResourcePool();
}


void UMEOStatComponent::OnRep_ResourcePool()
{
    OnHealthChanged.Broadcast(ResourcePool.CurrentHealth, ResourcePool.MaxHealth);
    OnManaChanged.Broadcast(ResourcePool.CurrentMana, ResourcePool.MaxMana);
    OnEnergyShieldChanged.Broadcast(ResourcePool.CurrentEnergyShield, ResourcePool.MaxEnergyShield);
    OnStateRecalculated.Broadcast();
}

void UMEOStatComponent::RebuildStatSnapshotFromTagMap()
{
    //  공격 스텟 집계 (무기 장착 시 무기 기본 치멍타 확률을 베이스로 사용)
    const float BaseCrit = ActiveWeaponStats.bHasWeapon ? ActiveWeaponStats.CriticalStrikeChance : 0.05f;
    const float GlobalIncCrit = GetStatValueByTag(FName("Stat.CritChance.Percent"));
    CachedStatSnapshot.AccuracyRating = FMath::Max(0.0f, 1000.0f + GetStatValueByTag(FName("Stat.Accuracy.Flat")));
    CachedStatSnapshot.CriticalStrikeChance = FMath::Clamp(BaseCrit * (1.0f+GlobalIncCrit),0.0f,1.0f);
    CachedStatSnapshot.CriticalDamageMultiplier = FMath::Max(1.0f, 1.5f + GetStatValueByTag(FName("Stat.CritMulti.Percent")));

    CachedStatSnapshot.IncreasedDamagePercent.Physical  = GetStatValueByTag(FName("Stat.Damage.Physical.Increased"));
    CachedStatSnapshot.IncreasedDamagePercent.Fire      = GetStatValueByTag(FName("Stat.Damage.Fire.Increased"));
    CachedStatSnapshot.IncreasedDamagePercent.Cold      = GetStatValueByTag(FName("Stat.Damage.Cold.Increased"));
    CachedStatSnapshot.IncreasedDamagePercent.Lightning = GetStatValueByTag(FName("Stat.Damage.Lightning.Increased"));
    CachedStatSnapshot.IncreasedDamagePercent.Chaos     = GetStatValueByTag(FName("Stat.Damage.Chaos.Increased"));
    //  지금 퍼센트 증가(예시:화염피해 30%증가 )만 보이고 플랫증가(예시: 화염피해(3~18)추가)는 보이지이 않는것같은데, 포함하고 있는건가??
    //  포함 되있음

    //  방어 및 속성별 저항 집계 (MEOCombatTypes.h의 Resitances 필드 사용)
    const float TotalFlatArmor = EquipmentComputedArmor + GetStatValueByTag(FName("Stat.Armor.Flat"));
    const float IncArmor = GetStatValueByTag(FName("Stat.Armor.Increased"));
    CachedStatSnapshot.Armor = FMath::Max(0.0f, TotalFlatArmor * (1.0f + IncArmor));

    const float TotalFlatEvasion = EquipmentComputedEvasion + GetStatValueByTag(FName("Stat.Evasion.Flat"));
    const float IncEvasion = GetStatValueByTag(FName("Stat.Evasion.Increased"));
    CachedStatSnapshot.EvasionRating = FMath::Max(0.0f, TotalFlatEvasion * (1.0f + IncEvasion));

    //  여기는 플랫 증가는 있는데, 퍼센트 증가는 없네? 방어에서는 퍼센트증가는안쓰기로 했었나? <- 반영 완료
    //  ES는?마나는?정신력은? 여기가 아닌가? <- 아님

    CachedStatSnapshot.Resitances.Fire = FMath::Clamp(GetStatValueByTag(FName("Stat.Resistance.Fire")), -1.0f, 0.75f);
    CachedStatSnapshot.Resitances.Cold = FMath::Clamp(GetStatValueByTag(FName("Stat.Resistance.Cold")), -1.0f, 0.75f);
    CachedStatSnapshot.Resitances.Lightning = FMath::Clamp(GetStatValueByTag(FName("Stat.Resistance.Lightning")), -1.0f, 0.75f);
    CachedStatSnapshot.Resitances.Chaos = FMath::Clamp(GetStatValueByTag(FName("Stat.Resistance.Chaos")), -1.0f, 0.75f);


}

void UMEOStatComponent::HandleDeath()
{
    if (bIsDead)
    {
        return;
    }
    bIsDead = true;
    OnActorDied.Broadcast(GetOwner());
}

void UMEOStatComponent::HandleResourceRegenTick()
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || bIsDead)
    {
        return;
    }

    const float DeltaTime = 0.1f;

    //  마나 리젠 : (기본 MaxMana * 비율 + 플랫 리젠) * (1 + 리젠 증가%)
    if (ResourcePool.CurrentMana < ResourcePool.MaxMana)
    {
        const float FlatManaRegen = GetStatValueByTag(FName("Stat.ManaRegen.Flat"));
        const float IncManaRegen = GetStatValueByTag(FName("Stat.ManaRegen.Increased"));
        const float ManaRegenPerSec = (ResourcePool.MaxMana * BaseManaRegenPercentPerSec + FlatManaRegen) * (1.0f + IncManaRegen);

        if (ManaRegenPerSec > 0.0f)
        {
            RestoreResources(0.0f, ManaRegenPerSec * DeltaTime, 0.0f);
        }
    }

    //  생명력 리젠
    if (ResourcePool.CurrentHealth < ResourcePool.MaxHealth)
    {
        const float FlatLifeRegen = GetStatValueByTag(FName("Stat.LifeRegen.Flat"));
        const float LifeRegenPerSec = BaseLifeRegenPerSec + FlatLifeRegen;

        if (LifeRegenPerSec > 0.0f)
        {
            RestoreResources(LifeRegenPerSec * DeltaTime, 0.0f, 0.0f);
        }
    }
}



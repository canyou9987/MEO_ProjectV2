// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/Character/MEOMonsterBase.h"
#include "MEO_ProjectV2/Character/MEOPlayerCharacter.h" //  <- 인터페이스로 대체가 가능하지 않을까?
#include "MEO_ProjectV2/Component/MEOSkillComponent.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "MEO_ProjectV2/Combat//MEOProjectileBase.h"
#include "MEO_ProjectV2/SubSystem/MEOPoolingSubsystem.h"
#include "MEO_ProjectV2/SubSystem/MEOMapManagerSubsystem.h"
#include "MEO_ProjectV2/SubSystem/MEODropSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "TimerManager.h"

AMEOMonsterBase::AMEOMonsterBase()
{
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
}

void AMEOMonsterBase::BeginPlay()
{
    Super::BeginPlay();

    if (SkillComponent)
    {
        SkillComponent->SetSkillDataTables(ActiveSkillDataTable, SupportGemDataTable);
    }

    if (HasAuthority())
    {
        InitializeMonster(MonsterLevel, MonsterRarity);
    }
}

void AMEOMonsterBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UWorld * World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(TimerHandle_CorpseCleanup);
    }

    Super::EndPlay(EndPlayReason);
}

void AMEOMonsterBase::InitializeMonster(int32 InMonsterLevel, EMEOMonsterRarity InRarity)
{
    if (!HasAuthority())
    {
        return;
    }

    MonsterLevel = FMath::Max(1, InMonsterLevel);
    MonsterRarity = InRarity;

    //  1.등급별 생명력/방어도 스케일링 배율 결정
    float HealthMultiplier = 1.0f;
    float ArmorMultiplier = 1.0f;
    float BaseElementalRes = 0.0f;

    switch (MonsterRarity)  //  <- 등급별 능력치 뻥튀기?,등급별로 몬스터 속성(예시: 추가 화염 피해,화염 저항,추가 투사체 등등)은 어디서 붙이지?
    {
    case EMEOMonsterRarity::Magic:
        HealthMultiplier = 1.8f;
        ArmorMultiplier = 1.3f;
        BaseElementalRes = 0.15f;
        break;
    case EMEOMonsterRarity::Rare:
        HealthMultiplier = 4.0f;
        ArmorMultiplier = 2.0f;
        BaseElementalRes = 0.30f;
        break;
    case EMEOMonsterRarity::UniqueBoss:
        HealthMultiplier = 12.0f;
        ArmorMultiplier = 3.0;
        BaseElementalRes = 0.45f;
        break;
    default:
        break;
    }

    //  2.UMEOStatComponent 태그 파이프라인을 통해 몬스터 스탯을 일관되게 계산
    if (StatComponent)
    {
        const float ScaledLifeBonus = ((BaseMaxHealth + (HealthPerLevel * (MonsterLevel - 1))) * HealthMultiplier) - 100.0f;
        const float ScaledArmor = (BaseArmor + (MonsterLevel * 5.0f)) * ArmorMultiplier;

        FMEOInventoryItemInstance VirtualMonsterModItem;
        VirtualMonsterModItem.InstanceId = FGuid::NewGuid();
        VirtualMonsterModItem.ItemBaseRowName = FName("MonsterBaseStats");

        auto AddMod = [&VirtualMonsterModItem](FName Tag, float Val)
            {
                FMEOItemModifierInstance Mod;
                Mod.StatTag = Tag;
                Mod.RolledValue = Val;
                VirtualMonsterModItem.Modifiers.Add(Mod);
            };
        AddMod(FName("Stat.Life.Flat"), FMath::Max(0.0f, ScaledLifeBonus));
        AddMod(FName("Stat.Armor.Flat"), ScaledArmor);
        AddMod(FName("Stat.FireRes.Percent"), BaseElementalRes);
        AddMod(FName("Stat.ColdRes.Percent"), BaseElementalRes);
        AddMod(FName("Stat.Lightning.Percent"), BaseElementalRes);
        AddMod(FName("Stat.ChaosRes.Percent"), BaseElementalRes * 0.5f);

        TMap<EMEOEquipmentSlot, FMEOInventoryItemInstance> VirtualEquipMap;
        VirtualEquipMap.Add(EMEOEquipmentSlot::BodyArmor, VirtualMonsterModItem);

        const TArray<FName> EmptyPassives;
        StatComponent->RecalculateAllStats(VirtualEquipMap, EmptyPassives);

        //StatComponent->RestoreResources(999999.0f, 999999.0f, 999999.0f);
        //  체력 지연 복원용 변수·함수로 대체
        if (bHasPendingRestoreResources)
        {
            const FMEOResourcePool& Pool = StatComponent->GetResourcePool();
            const float HealthDelta = PendingRestoreHealth - Pool.CurrentHealth;
            const float ESDelta = PendingRestoreEnergyShield - Pool.CurrentEnergyShield;
            StatComponent->RestoreResources(HealthDelta, 0.0f, ESDelta);
            bHasPendingRestoreResources = false;
        }
        else
        {
            //  방어코드
            StatComponent->RestoreResources(999999.0f, 999999.0f, 999999.0f);
        }
        
    }

    //  3. 기본 공격 스킬을 0번 퀵슬롯에 장착
    if (SkillComponent && !DefaultSkillRowName.IsNone())
    {
        SkillComponent->SocketActiveSkill(0, DefaultSkillRowName, MonsterLevel);
    }
}

AActor* AMEOMonsterBase::FindNearestPlayerTarget()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }

    TArray<AActor*> FoundPlayers;
    UGameplayStatics::GetAllActorsOfClass(World, AMEOPlayerCharacter::StaticClass(), FoundPlayers);     //  음...그니깐 월드에 존재하는 AMEOPlayerCharacter가 들어있는 액터를 FoundPlayers 배열에 넣는다는 말인가?

    AActor* NearestTarget = nullptr;
    float BestDistSq = FMath::Square(AggroRadius);  //  그 어그로 반경이 사각형이야?
    const FVector MyLoc = GetActorLocation();

    for (AActor* Candidate : FoundPlayers)
    {
        AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(Candidate);
        if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead())  
        {
            continue;
        }

        const float DistSq = FVector::DistSquared2D(MyLoc, PlayerChar->GetActorLocation());
        if (DistSq <= BestDistSq)   //  그니깐 이게 어그로 범위 안에 들어왔으니 해당 플레이어를 가장 가까운 플레이어로 지정한다는건가?그럼 이걸 데코레이터와 테스크한테도 넘겨야하는거 아니야?
        {
            BestDistSq = DistSq;    
            NearestTarget = PlayerChar;
        }
    }

    CurrentAggroTarget = NearestTarget;
    return NearestTarget;
}

bool AMEOMonsterBase::TryAttackCurrentTarget()
{
    if (!HasAuthority() || IsCharacterDead()||!SkillComponent)
    {
        return false;
    }

    AActor* Target = CurrentAggroTarget.Get();
    if (!IsValid(Target))
    {
        //  CurrentAggroTarget이 있어서 TryAttackCurrentTarget이 실행이 된거 아니였어?,근데 Target이 없어서 검색을 다시 실행하는 경우가 생길수가 있나?
        Target = FindNearestPlayerTarget();
    }

    AMEOCharacterBase* TargetChar = Cast<AMEOCharacterBase>(Target);
    //  만약 공격대상이 없거나 죽었다면 어그로 해제및 공격취소
    if (!IsValid(TargetChar) || TargetChar->IsCharacterDead())  
    {
        CurrentAggroTarget = nullptr;
        return false;
    }

    //  타겟 방향으로 몬스터 회전
    const FVector TargetLoc = TargetChar->GetActorLocation();
    const FVector LookDir = (TargetLoc-GetActorLocation()).GetSafeNormal2D();
    if (!LookDir.IsNearlyZero())
    {
        SetActorRotation(LookDir.Rotation());
    }

    return SkillComponent->TryActivateSkill(0, TargetChar, TargetLoc);
}

void AMEOMonsterBase::SetPendingRestoreResources(float InHealth, float InEnergyShield)
{
    PendingRestoreHealth = InHealth;
    PendingRestoreEnergyShield = InEnergyShield;

    //  이미 BeginPlay(InitializeMonster)가 끝난 상태라면 즉시 반영
    if (HasActorBegunPlay() && StatComponent)
    {
        const FMEOResourcePool& Pool = StatComponent->GetResourcePool();
        StatComponent->RestoreResources(InHealth - Pool.CurrentHealth, 0.0f, InEnergyShield - Pool.CurrentEnergyShield);
        bHasPendingRestoreResources = false;
        return;
    }

    bHasPendingRestoreResources = true;
}

void AMEOMonsterBase::HandleSkillExecuted(int32 SkillSlotIndex, FName ActiveSkillRowName, const FMEODamagePacket& PreparedDamagePacket, AActor* TargetActor, FVector TargetLocation)
{
    if (!HasAuthority())
    {
        return;
    }

    //  1.데이터 테이블에서 투사체 클래스가 지정된 원거리 몬스터라면 풀에서 투사체 발사
    if (ActiveSkillDataTable)
    {
        const FMEOActiveSkillTableRow* SkillRow = ActiveSkillDataTable->FindRow<FMEOActiveSkillTableRow>(
            ActiveSkillRowName,
            TEXT("MonsterHandleSkillExecuted")
        );

        if (SkillRow && SkillRow->ProjectileClass)
        {
            if (UMEOPoolingSubsystem* PoolSub = GetWorld()->GetSubsystem<UMEOPoolingSubsystem>())
            {
                const FVector LaunchOrigin = GetActorLocation() + (GetActorForwardVector() * 80.0f) + FVector(0.0f, 0.0f, 30.0f);
                FVector LaunchDir = (TargetLocation - LaunchOrigin).GetSafeNormal2D();
                if (LaunchDir.IsNearlyZero())
                {
                    LaunchDir = GetActorForwardVector().GetSafeNormal2D();
                }

                AActor* PooledActor = PoolSub->AcquireFromPool(SkillRow->ProjectileClass, LaunchOrigin, LaunchDir.Rotation());
                if (AMEOProjectileBase* Projectile = Cast<AMEOProjectileBase>(PooledActor))
                {
                    Projectile->ActivateProjectile(
                        LaunchOrigin,
                        LaunchDir,
                        PreparedDamagePacket,
                        TargetActor,
                        SkillRow->ProjectileSpeed,
                        SkillRow->BasePierceCount,
                        SkillRow->ExplosionRadius,
                        SkillRow->ProjectileLifeSpan
                    );
                }
            }
            return;
        }
    }
    //  2. 투사체가 없는 근접 몬스터라면 전방 타격 반경 오버랩 판정 실행
    ExecuteMeleeArcHit(PreparedDamagePacket);
}
void AMEOMonsterBase::ExecuteMeleeArcHit(const FMEODamagePacket& PreparedDamagePacket)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const FVector HitCenter = GetActorLocation() + (GetActorForwardVector() * (MeleeAttackRange * 0.6f));

    TArray<FOverlapResult> Overlaps;
    FCollisionQueryParams QueryParams;
    QueryParams.AddIgnoredActor(this);

    const bool bHasOverlaps = World->OverlapMultiByChannel(     
        Overlaps,
        HitCenter,
        FQuat::Identity,
        ECC_Pawn,
        FCollisionShape::MakeSphere(MeleeHitRadius),
        QueryParams
    );
    //  오 공격하는 몬스터 전방에 스피어를 만들어서 거기에 오버랩되면 데미지를 입히는구조? 근데 몬스터가 스윙형 공격이라면?
    //  또는 창의 찌르기는? 이라고 할려했는데 MeleeAttackRange * 0.6f 이게 있긴하구나?
    //  아무튼 공격 궤도에대한 참조를 안하는 방식이긴한데....뭐 지금은 상관없지 않을까?필요하면 만들자고
    //  뭐 스윙형 공격이 생기거나 아니면 찌르기가 나오면 말이지 ㅎㅎ
    //  (몬스터의 공격유형도 픽스도 안했다니,확실히 부실하긴 하네.....)

    if (!bHasOverlaps)
    {
        return;
    }

    TSet<AActor*> HitTargets;
    for(const FOverlapResult& Result : Overlaps)
    {
        AActor* OverlappedActor = Result.GetActor();
        if (!IsValid(OverlappedActor) || HitTargets.Contains(OverlappedActor))
        {
            continue;
        }

        //  몬스터 간 팀킬 방지: 플레이어 진영 캐릭터만 타격
        if (AMEOPlayerCharacter* PlayerTarget = Cast<AMEOPlayerCharacter>(OverlappedActor))
        {
            if (!PlayerTarget->IsCharacterDead())
            {
                HitTargets.Add(PlayerTarget);

                FMEODamagePacket HitPacket = PreparedDamagePacket;
                HitPacket.TargerActor = PlayerTarget;
                PlayerTarget->ReceiveDamagePacket(HitPacket);       //  <-이거 Protected 라서 접근을 이렇게하면 안될거같은데? <- public으로 빼는걸로 수정,부모도 public으로 되있었더라,작성오류...
            }
        }
    }
}

void AMEOMonsterBase::HandleDeath(AActor* KillerActor)
{
    if (bIsDeadHandled)
    {
        return;
    }

    Super::HandleDeath(KillerActor);

    if (!HasAuthority())
    {
        return;
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    //  1. 맵 매니저 서브시스템에 희귀/보스 몬스터 처치 진행도 보고
    UMEOMapManagerSubsystem* MapSub = nullptr;
    if (UGameInstance* GI = World->GetGameInstance())
    {
        MapSub = GI->GetSubsystem<UMEOMapManagerSubsystem>();
    }
    if (MapSub)
    {
        MapSub->MarkMonsterDead(GetFName());
        if (MonsterRarity == EMEOMonsterRarity::Rare)
        {
            MapSub->NotifyRareMonsterKilled();
        }
        else if (MonsterRarity == EMEOMonsterRarity::UniqueBoss)
        {
            MapSub->NotifyMapBossDefeated();
        }
    }

    //  2. 루트 드랍 테이블이 설정된 경우 IIQ/IIR 반영 아이템 추첨 및 델리게이트 브로드캐스트
    if (LootDropTable)
    {
        if (UMEODropSubsystem* DropSub = World->GetSubsystem<UMEODropSubsystem>())
        {
            float KillerIIQ = 0.0f;
            float KillerIIR = 0.0f;
            if (IsValid(KillerActor))
            {
                if (const UMEOStatComponent* KillerStat = KillerActor->FindComponentByClass<UMEOStatComponent>())
                {
                    KillerIIQ = KillerStat->GetStatValueByTag(FName("Stat.IIQ.Percent"), 0.0f);
                    KillerIIR = KillerStat->GetStatValueByTag(FName("Stat.IIR.Percent"), 0.0f);
                }
            }

            //  등급별 드랍 수량/희귀도 보정 추가
            int32 BaseRolls = 1;
            if (MonsterRarity == EMEOMonsterRarity::Magic)
            {
                KillerIIR += 0.5f;
            }
            else if (MonsterRarity == EMEOMonsterRarity::Rare)
            {
                BaseRolls = 2;
                KillerIIR += 1.5f;
            }
            else if (MonsterRarity == EMEOMonsterRarity::UniqueBoss)
            {
                BaseRolls = 4;
                KillerIIR += 3.0f;
            }

            const FMEOLootGenerationContext LootCtx = MapSub        //  드랍시 계산해야하는 IIQ,IIR을 맵+플레이어+몬스터 등을 합쳐서 만든건가?
                ? MapSub->BuildLootContextForCurrentZone(KillerIIQ, KillerIIR)
                : FMEOLootGenerationContext{ MonsterLevel,KillerIIQ,KillerIIR };

            TArray<FMEOLootTableEntry> TableEntries;
            for (const FName& RowName : LootDropTable->GetRowNames())   //  드랍 항목을 가져오는것 같다.
            {
                if (const FMEOLootTableEntry* Entry = LootDropTable->FindRow<FMEOLootTableEntry>(RowName, TEXT("MonsterLoot")))
                {
                    TableEntries.Add(*Entry);
                }
            }

            if (TableEntries.Num() > 0)
            {
                const TArray<FMEOInventoryItemInstance> DroppedItems = DropSub->GenerateLootDrops(TableEntries, LootCtx, BaseRolls,ItemBaseDataTable,AffixDataTable);
                if (DroppedItems.Num() > 0) //  드랍아이템할 아이템이 있다면 브로드 캐스트로 아이템을 드랍한다.
                {
                    OnMonsterLootDropped.Broadcast(this, GetActorLocation(), DroppedItems);
                }
            }
        }
    }
    //  3. 시체 정리 타이머 예약
    World->GetTimerManager().SetTimer(
        TimerHandle_CorpseCleanup,
        this,
        &AMEOMonsterBase::CleanupDeadMonster,
        FMath::Max(0.5f, CorpseLifeSpan),
        false
    );
}

void AMEOMonsterBase::CleanupDeadMonster()
{
    Destroy();
}

// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/Character/MEOPlayerCharacter.h"
#include "MEO_ProjectV2/Component/MEOInventoryComponent.h"
#include "MEO_ProjectV2/Component/MEOPassiveTreeComponent.h"
#include "MEO_ProjectV2/Component/MEOSkillComponent.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerState.h"
#include "MEO_ProjectV2/SubSystem/MEOPoolingSubsystem.h"
#include "MEO_ProjectV2/Combat/MEOProjectileBase.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "MEO_ProjectV2/GameMode/MEOGameMode.h"
#include "MEO_ProjectV2/SaveGame/MEOGameInstance.h"
#include "MEO_ProjectV2/SubSystem/MEOTimeSubsystem.h"

AMEOPlayerCharacter::AMEOPlayerCharacter()
{
    InventoryComponent = CreateDefaultSubobject<UMEOInventoryComponent>(TEXT("InventoryComponent"));
    PassiveTreeComponent = CreateDefaultSubobject<UMEOPassiveTreeComponent>(TEXT("PassiveTreeComponent"));

    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        //  독립 카메라(CameraPawn) 구조로 인해 PlayerController가 직접 Possess 하지 않더라도
        //  이동 입력(AddMovementInput) 및 구르기(LaunchCharacter) 물리 연산이 정상 실행되도록 허용
        MoveComp->bRunPhysicsWithNoController = true;
        MoveComp->bOrientRotationToMovement = false;
        MoveComp->RotationRate = FRotator(0.0f, 720.0f, 0.0f);
        MoveComp->MaxWalkSpeed = 600.0f;
    }
}

void AMEOPlayerCharacter::BeginPlay()
{
    UE_LOG(LogTemp, Warning, TEXT("[MEO CharBeginPlay] %s | Auth=%d | Stat=%d | PassiveDT_Prop=%s"),
        *GetName(),
        HasAuthority() ? 1 : 0,
        StatComponent ? 1 : 0,
        PassiveDataTable ? TEXT("OK") : TEXT("NULL")
    );
    //  데이터 주입전 StatComponent를 확실하게 생성.
    if (!StatComponent)
    {
        StatComponent = FindComponentByClass<UMEOStatComponent>();
    }
    //  아 또 이것 때문이야? 데이터 주입전에는 Component를 확실하게 생성합시다.....
    if (!SkillComponent)
    {
        SkillComponent = FindComponentByClass<UMEOSkillComponent>();
    }
    //  1. 블루프린트 디폴트로 주입된 마스터 데이터 테이블을 각 Layer 3 컴포넌트에 전달
    if (InventoryComponent)
    {
        InventoryComponent->SetItemDataTables(ItemBaseDataTable, AffixDataTable);
    }
    if (StatComponent)
    {
        StatComponent->SetItemBaseDataTable(ItemBaseDataTable);
        StatComponent->SetPassiveTreeDataTable(PassiveDataTable);   //  <-- 패시브트리 추가
    }
    if (PassiveTreeComponent)
    {
        PassiveTreeComponent->SetPassiveTreeDataTable(PassiveDataTable);
    }
    if (SkillComponent)
    {
        SkillComponent->SetSkillDataTables(ActiveSkillDataTable, SupportGemDataTable);
    }

    Super::BeginPlay();

    //  2. 서버 권한에서 컴포넌트 변화 감지 델리게이트 바인딩 (PlayerState 실시간 백업용)
    if (HasAuthority())
    {
        const AMEOGameMode* MEOGM = GetWorld()->GetAuthGameMode<AMEOGameMode>();
        UE_LOG(LogTemp, Warning, TEXT("[MEO CharBeginPlay Auth] GM=%s | GM_PassiveDT=%s"),
            *GetNameSafe(MEOGM),
            (MEOGM && MEOGM->GetPassiveTreeDataTable()) ? TEXT("OK") : TEXT("NULL")
        );

        if (MEOGM)
        {
            if (InventoryComponent)
            {
                InventoryComponent->SetItemDataTables(MEOGM->GetItemBaseDataTable(), MEOGM->GetAffixDataTable());
            }

            if (StatComponent)
            {
                StatComponent->SetItemBaseDataTable(MEOGM->GetItemBaseDataTable());
                StatComponent->SetPassiveTreeDataTable(MEOGM->GetPassiveTreeDataTable());   //  얘도 패시브트리 DT가 필요함;;
            }
            if (PassiveTreeComponent)
            {
                PassiveTreeComponent->SetPassiveTreeDataTable(MEOGM->GetPassiveTreeDataTable()); 
            }
            if (SkillComponent)
            {
                SkillComponent->SetSkillDataTables(MEOGM->GetActiveSkillDataTable(), MEOGM->GetSupportGemDataTable());
            }
        }

        if (InventoryComponent)
        {
            InventoryComponent->OnInventoryUpdated.AddDynamic(this, &AMEOPlayerCharacter::HandleInventoryOrEquipmentChanged);
            InventoryComponent->OnEquipmentUpdated.AddDynamic(this, &AMEOPlayerCharacter::HandleEquipmentSlotChanged);
            InventoryComponent->OnWeaponSetSwapped.AddDynamic(this, &AMEOPlayerCharacter::HandleWeaponSetSwapped);
        }
        if (PassiveTreeComponent)
        {
            PassiveTreeComponent->OnPassiveNodeAllocated.AddDynamic(this, &AMEOPlayerCharacter::HandlePassiveNodeChanged);
            PassiveTreeComponent->OnPassiveNodeRefunded.AddDynamic(this, &AMEOPlayerCharacter::HandlePassiveNodeChanged);
        }

        if (SkillComponent)
        {
            SkillComponent->OnSkillSlotUpdated.AddDynamic(this, &AMEOPlayerCharacter::HandleSkillSlotUpdated);
        }

        //  이미 PlayerState가 연결된 상태로 스폰된 경우 초기 데이터 동기화
        if (AMEOPlayerState* PS = GetPlayerState<AMEOPlayerState>())
        {
            InitializeFromPlayerState(PS);
        }

        if (StatComponent && InventoryComponent && PassiveTreeComponent)
        {
            StatComponent->RecalculateAllStats(
                InventoryComponent->GetEquippedItemsMap(),
                PassiveTreeComponent->GetActivePassiveNodes()
            );
        }
    }

}

void AMEOPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{

    //  타이머 해제
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(TimerHandle_DodgeFrames);
        World->GetTimerManager().ClearTimer(TimerHandle_DodgeEnd);
    }

    //  델리게이트 바인딩 해제
    if (HasAuthority())
    {
        if (InventoryComponent)
        {
            InventoryComponent->OnInventoryUpdated.RemoveDynamic(this, &AMEOPlayerCharacter::HandleInventoryOrEquipmentChanged);
            InventoryComponent->OnEquipmentUpdated.RemoveDynamic(this, &AMEOPlayerCharacter::HandleEquipmentSlotChanged);
            InventoryComponent->OnWeaponSetSwapped.RemoveDynamic(this, &AMEOPlayerCharacter::HandleWeaponSetSwapped);
        }
        if (PassiveTreeComponent)
        {
            PassiveTreeComponent->OnPassiveNodeAllocated.RemoveDynamic(this, &AMEOPlayerCharacter::HandlePassiveNodeChanged);
            PassiveTreeComponent->OnPassiveNodeRefunded.RemoveDynamic(this, &AMEOPlayerCharacter::HandlePassiveNodeChanged);
        }

        if (SkillComponent)
        {
            SkillComponent->OnSkillSlotUpdated.RemoveDynamic(this, &AMEOPlayerCharacter::HandleSkillSlotUpdated);
        }
    }
    Super::EndPlay(EndPlayReason);
}

void AMEOPlayerCharacter::InitializeFromPlayerState(AMEOPlayerState* InPlayerState)
{
    if (!HasAuthority() || !IsValid(InPlayerState))
    {
        return;
    }

    // BeginPlay보다 먼저 호출되는 경우를 대비해 컴포넌트 포인터 먼저 확보
    if (!StatComponent)
    {
        StatComponent = FindComponentByClass<UMEOStatComponent>();
    }
    if (!SkillComponent)
    {
        SkillComponent = FindComponentByClass<UMEOSkillComponent>();
    }

    //  1. 인벤토리 및 장착 장비 복원 (RestoreInventoryFromSave가 비상수 참조를 받으므로 로컬 복사본 전달)
    if (InventoryComponent)
    {
        TArray<FMEOInventoryItemInstance> InvCopy = InPlayerState->MainInventoryData;
        TMap<EMEOEquipmentSlot, FMEOInventoryItemInstance> EquipCopy = InPlayerState->EquippedItemsData;
        InventoryComponent->RestoreInventoryFromSave(InvCopy, EquipCopy);
    }

    //  2.패시브 트리 및 잔여 포인트 복원
    if (PassiveTreeComponent)
    {
        PassiveTreeComponent->RestorePassiveTreeFromSave(
            InPlayerState->LevelData,
            InPlayerState->CommonPassiveNodes,
            InPlayerState->WeaponSet1PassiveNodes,
            InPlayerState->WeaponSet2PassiveNodes
        );
    }

    //  3. 액티브/보조 젬 스킬 소켓 구성 복원
    if (SkillComponent)
    {
        SkillComponent->RestoreSkillsFromSave(InPlayerState->EquippedSkillsData);
    }


    //  StatComponent의 테이블이 아직 비어 있었다면 먼저 넣고 재계산하도록 보강
    if (StatComponent && InventoryComponent && PassiveTreeComponent)
    {
        StatComponent->RecalculateAllStats(
            InventoryComponent->GetEquippedItemsMap(),
            PassiveTreeComponent->GetActivePassiveNodes()
        );
        UE_LOG(LogTemp, Warning, TEXT("[MEO InitVitals] AfterRecalc MaxHP=%.1f CurHP=%.1f PendingTravel=%d"),
            StatComponent->GetResourcePool().MaxHealth,
            StatComponent->GetResourcePool().CurrentHealth,
            GetGameInstance<UMEOGameInstance>() ? (int32)GetGameInstance<UMEOGameInstance>()->bHasPendingTravelVitals : -1
        );
    }

    //  4. 장비 + 패시브 노드 통합 전투 스텟 최종 재계산
    if (StatComponent && InventoryComponent && PassiveTreeComponent)
    {
        StatComponent->RecalculateAllStats(
            InventoryComponent->GetEquippedItemsMap(),
            PassiveTreeComponent->GetActivePassiveNodes()
        );
    }

    //  5. 최초 스폰이면 풀피/풀마나/풀ES, 레벨 이동 복귀면 백업된 잔여 자우너 및 쿨타임 복원
    if (UMEOGameInstance* MEOGI = GetGameInstance<UMEOGameInstance>())
    {
        if (StatComponent)
        {
            //  레벨 이동 또는 복귀인가?(레벨 이동일 경우 이함수가 호출되기 전에 bHasPendingTravelVitals 가 true로 되있어야함)
            if (MEOGI->bHasPendingTravelVitals)
            {
                StatComponent->ApplyRestoredResources(
                    MEOGI->PendingTravelHealth,
                    MEOGI->PendingTravelMana,
                    MEOGI->PendingTravelEnergyShield
                );
                MEOGI->bHasPendingTravelVitals = false;
            }
            else
            {
                StatComponent->FillResourcesToMax();
            }
        }

        if (!MEOGI->PendingTravelCooldowns.IsEmpty())
        {
            if (UMEOTimeSubsystem* TimeSub = GetWorld() ? GetWorld()->GetSubsystem<UMEOTimeSubsystem>() : nullptr)
            {
                for (const TPair<FName, float>& Pair : MEOGI->PendingTravelCooldowns)
                {
                    if (!Pair.Key.IsNone() && Pair.Value > 0.0f)
                    {
                        TimeSub->StartCooldown(this, Pair.Key, Pair.Value, 1.0f);
                    }
                }
            }
            MEOGI->PendingTravelCooldowns.Empty();
        }
    }
}

void AMEOPlayerCharacter::BackupStateToPlayerState()
{
    if (!HasAuthority())
    {
        return;
    }

    AMEOPlayerState* PS = GetPlayerState<AMEOPlayerState>();
    if (!IsValid(PS))
    {
        //  독립 카메라 구조 대응: Owenr(PlayerController)를 통해 PlayerState 조회
        if (AController* OwnerController = Cast<AController>(GetOwner()))
        {
            PS = OwnerController->GetPlayerState<AMEOPlayerState>();
        }
    }

    if (!IsValid(PS))
    {
        UE_LOG(LogTemp, Error, TEXT("[Persistence] BackupStateToPlayerState 실패: PlayerState를 찾을 수 없음"));
        return;
    }

    if (InventoryComponent)
    {
        TMap<EMEOEquipmentSlot, FMEOInventoryItemInstance> TempEquipMap;
        InventoryComponent->ExportInventoryForSave(PS->MainInventoryData, TempEquipMap);
        PS->SetEquippedItemsFromMaps(TempEquipMap);
    }

    if (PassiveTreeComponent)
    {
        PassiveTreeComponent->ExportPassiveTreeForSave(
            PS->LevelData,
            PS->CommonPassiveNodes,
            PS->WeaponSet1PassiveNodes,
            PS->WeaponSet2PassiveNodes
            );
    }

    if (SkillComponent)
    {
        SkillComponent->ExportSkillsForSave(PS->EquippedSkillsData);
    }
}

bool AMEOPlayerCharacter::ExecuteSkillCastFromController(int32 SkillSlotIndex, const FVector& TargetLocation, AActor* TargetActor)
{
    if (!HasAuthority() || IsCharacterDead() || bIsDodgeRolling || !SkillComponent)
    {
        return false;
    }

    //  시전 방향으로 캐릭터 회전 (쿼터뷰 마우스 커서 조준)
    const FVector LookDir = (TargetLocation - GetActorLocation()).GetSafeNormal2D();
    if (!LookDir.IsNearlyZero())
    {
        SetActorRotation(LookDir.Rotation());
    }

    return SkillComponent->TryActivateSkill(SkillSlotIndex, TargetActor, TargetLocation);
}

bool AMEOPlayerCharacter::ExecuteDodgeRoll(const FVector& RollDirection)
{
    if (!HasAuthority() || IsCharacterDead() || bIsDodgeRolling)
    {
        return false;
    }

    UWorld* World = GetWorld();
    UCharacterMovementComponent* MoveComp = GetCharacterMovement();
    if (!World || !MoveComp)
    {
        return false;
    }
    const FVector SafeDir = RollDirection.GetSafeNormal2D();
    const FVector FinalDir = SafeDir.IsNearlyZero() ? GetActorForwardVector().GetSafeNormal2D() : SafeDir;

    bIsDodgeRolling = true;
    bHasDodgeIFrames = true;

    SetActorRotation(FinalDir.Rotation());

    //  구르기 중 일반 몬스터(Pawn) 캡슐과 걸리지 않고 통과하도록 채널 무시 설정
    if (UCapsuleComponent* Capsule = GetCapsuleComponent())
    {
        Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
    }
    //  흠 무시 못하게 만들건데? 구르는 중에 일반몬스터와 부딫히더라도 쭉 직진 못하도록,
    //  뭐 막혀서 방향이 틀어지는건 자연스럽게 나뚜고
    //  그래서 둘러싸이면 죽이는것 밖에 답이 없도록,둘러싸여도 계속 굴러서 무적으로 유지하는것은 X,쿨타임 같은거를 0.2정도 주면 될것같은데?
    //  그리고 광역피해는 구르는 상태여도 데미지를 입는게 맞는것같은데,아닌가?
    //  바로 때리는것도 아니고,"여기 운석떨어져요"하는데 그건 피해서 굴러야지?

    LaunchCharacter(FinalDir * DodgeRollImpulse, true, false);

    World->GetTimerManager().SetTimer(
        TimerHandle_DodgeFrames,
        this,
        &AMEOPlayerCharacter::EndDodgeRollFrames,
        DodgeIFrameDuration,
        false
    );

    World->GetTimerManager().SetTimer(
        TimerHandle_DodgeEnd,
        this,
        &AMEOPlayerCharacter::EndDodgeRoll,
        DodgeRollDuration,
        false
    );

    return true;
}

void AMEOPlayerCharacter::ExecuteWeaponSwap()
{
    if (!HasAuthority() || IsCharacterDead() || bIsDodgeRolling)
    {
        return;
    }

    if (InventoryComponent)
    {
        InventoryComponent->SwapWeaponSet();
    }
}

bool AMEOPlayerCharacter::ReceiveDamagePacket(FMEODamagePacket& InOutDamagePacket)
{
    //  구르기 무적 프레임(i-Frame) 구간 동안 투사체,타격,피해 회피
    if (bHasDodgeIFrames)
    {
        InOutDamagePacket.bIsEvaded = true;
        InOutDamagePacket.TotalFinalDamage = 0.0f;
        OnCharacterDamaged.Broadcast(InOutDamagePacket.InstigatorActor, InOutDamagePacket);
        return true;
    }

    return Super::ReceiveDamagePacket(InOutDamagePacket);
}

void AMEOPlayerCharacter::HandleSkillExecuted(int32 SkillSlotIndex, FName ActiveSkillRowName, const FMEODamagePacket& PreparedDamagePacket, AActor* TargetActor, FVector TargetLocation)
{
    //-------------------------------------------------------------------------------------------------
    // TODO: [Layer 4 (3부) AMEOProjectileBase 및 UMEOPoolingSubsystem 구현 후 연동]
    // ActiveSkillDataTable에서 스킬 태그(Skill.Projectile / Skill.AoE / Skill.Melee)를 조회하여
    // 투사체 액터 풀 스폰 또는 범위 오버랩 피격 판정을 실행합니다.
    //-------------------------------------------------------------------------------------------------
    //Super::HandleSkillExecuted(SkillSlotIndex, ActiveSkillRowName, PreparedDamagePacket, TargetActor, TargetLocation);

    if (!HasAuthority() || !ActiveSkillDataTable)
    {
        return;
    }

    const FMEOActiveSkillTableRow* SkillRow = ActiveSkillDataTable->FindRow<FMEOActiveSkillTableRow>
        (
            ActiveSkillRowName,
            TEXT("HandleSkillExecuted")
        );
    if (!SkillRow || !SkillRow->ProjectileClass)
    {
        return;
    }

    UWorld* World = GetWorld();
    UMEOPoolingSubsystem* PoolSub = World ? World->GetSubsystem<UMEOPoolingSubsystem>() : nullptr;
    if (!PoolSub)
    {
        return;
    }

    //  캐릭터 전방 80cm 지점에서 조준 방향 계산
    const FVector LaunchOrigin = GetActorLocation() + (GetActorForwardVector() * 80.0f) + FVector(0.0f, 0.0f, 30.0f);
    FVector LaunchDir = (TargetLocation - LaunchOrigin).GetSafeNormal2D();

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

void AMEOPlayerCharacter::HandleDeath(AActor* KillerActor)
{
    //  사망 직전 획득한 아이템 및 상태 변호를 PlayerState(SSOT)에 최종 백업
    BackupStateToPlayerState();

    Super::HandleDeath(KillerActor);

    //  서버 권환에서 GameMode의 사망 처리(포탈 차감 + 사망 UI 표시) 호출
    if (HasAuthority())
    {
        if (UWorld* World = GetWorld())
        {
            if (AMEOGameMode* MEOGM = World->GetAuthGameMode<AMEOGameMode>())
            {
                AController* OwnerController = GetController();
                if (!OwnerController)
                {
                    OwnerController = Cast<AController>(GetOwner());
                }

                if (OwnerController)
                {
                    MEOGM->HandlePlayerDeath(OwnerController, KillerActor);
                }
            }
        }
    }
}

void AMEOPlayerCharacter::HandleInventoryOrEquipmentChanged()
{
    BackupStateToPlayerState();
}

void AMEOPlayerCharacter::HandleEquipmentSlotChanged(EMEOEquipmentSlot ChangeSlot)
{
    if (StatComponent && InventoryComponent && PassiveTreeComponent)
    {
        StatComponent->RecalculateAllStats(
            InventoryComponent->GetEquippedItemsMap(),
            PassiveTreeComponent->GetActivePassiveNodes()
        );
    }
    BackupStateToPlayerState();
}

void AMEOPlayerCharacter::HandleWeaponSetSwapped(int32 NewWeaponSetIndex)
{
    if (PassiveTreeComponent)
    {
        PassiveTreeComponent->SetActiveWeaponSet(NewWeaponSetIndex);
    }

    if (StatComponent && InventoryComponent && PassiveTreeComponent)
    {
        StatComponent->RecalculateAllStats(
            InventoryComponent->GetEquippedItemsMap(),
            PassiveTreeComponent->GetActivePassiveNodes()
        );
    }

    BackupStateToPlayerState();
    //  무기 스왑 시에도 백업.

    // Handle 자체가 지금 당장 할게 없어서 이렇게 많이 빈건가??
    // 심지어 다이나믹으로 연결되서 밖에서 브로드케스트 되면 여기로 뭔가 할려고 했던건데?
}

void AMEOPlayerCharacter::HandlePassiveNodeChanged(FName NodeId, int32 WeaponSetIndex)
{
    if (StatComponent && InventoryComponent && PassiveTreeComponent)
    {
        //StatComponent->RecalculateAllStats(
        //    InventoryComponent->GetEquippedItemsMap(),
        //    PassiveTreeComponent->GetActivePassiveNodes()
        //);

        const TArray<FName> ActiveNodes = PassiveTreeComponent->GetActivePassiveNodes();
        StatComponent->RecalculateAllStats(
            InventoryComponent->GetEquippedItemsMap(),
            ActiveNodes
        );

        UE_LOG(LogTemp, Warning, TEXT("[MEO PassiveDebug] Node=%s | Set=%d | ActiveCount=%d | MaxHP=%.1f"),
            *NodeId.ToString(),
            WeaponSetIndex,
            ActiveNodes.Num(),
            StatComponent->GetResourcePool().MaxHealth
        );
    }
    BackupStateToPlayerState();

    //  여기도 갱신만하고 뭐가 없네?
    //  TODO라도 적어야할것같은데?
    //  <-없다
}

void AMEOPlayerCharacter::HandleSkillSlotUpdated(int32 SkillSlotIndex)
{
    BackupStateToPlayerState();

    //  HandleSkillSlotUpdated(int32 SkillSlotIndex)인데
    //  백업만 다야? 더 할게 있어야하는거 아니야? 왤케 비엇지?
    //  하다 못해 TODO라도 적어야 할것 같은데?
}

void AMEOPlayerCharacter::EndDodgeRollFrames()
{
    bHasDodgeIFrames = false;
}

void AMEOPlayerCharacter::EndDodgeRoll()
{
    bIsDodgeRolling = false;
    bHasDodgeIFrames = false;

    if (UCapsuleComponent* Capsule = GetCapsuleComponent())
    {
        Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    }
    //  그냥 통과 되도록 하는게 낫나? 뭐 완전히 따라할 필요는 없긴한데?
}

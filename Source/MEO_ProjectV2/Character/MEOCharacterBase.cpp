// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/Character/MEOCharacterBase.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "MEO_ProjectV2/Component/MEOSkillComponent.h"
#include "MEO_ProjectV2/SubSystem/MEODamageSubsystem.h"
#include "MEO_ProjectV2/SubSystem/MEOAilmentSubsystem.h"
#include "MEO_ProjectV2/SubSystem/MEOTimeSubsystem.h"
#include "MEO_ProjectV2/SubSystem/MEOTriggerSubsystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MEO_ProjectV2/Character/MEOMonsterBase.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

// Sets default values
AMEOCharacterBase::AMEOCharacterBase()
{
 	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;

    StatComponent = CreateDefaultSubobject<UMEOStatComponent>(TEXT("StatComponent"));
    SkillComponent = CreateDefaultSubobject<UMEOSkillComponent>(TEXT("SkillComponent"));

    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->MaxWalkSpeed = BaseMoveSpeed;
        MoveComp->bOrientRotationToMovement = true;
    }
}

// Called when the game starts or when spawned
void AMEOCharacterBase::BeginPlay()
{
	Super::BeginPlay();

    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->MaxWalkSpeed = BaseMoveSpeed;
    }
    if (HasAuthority())
    {
        if (SkillComponent)
        {
            SkillComponent->OnSkillExecuted.AddDynamic(this, &AMEOCharacterBase::HandleSkillExecuted);
        }

        if (UWorld* World = GetWorld())
        {
            if (UMEOAilmentSubsystem* AilmentSub = World->GetSubsystem<UMEOAilmentSubsystem>())
            {
                AilmentSub->OnAilmentStateChanged.AddDynamic(this, &AMEOCharacterBase::HandleAilmentStateChanged);
            }
        }
    }
}

void AMEOCharacterBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (HasAuthority())
    {
        if (SkillComponent)
        {
            SkillComponent->OnSkillExecuted.RemoveDynamic(this, &AMEOCharacterBase::HandleSkillExecuted);
        }

        if (UWorld* World = GetWorld())
        {
            if (UMEOAilmentSubsystem* AilmentSub = World->GetSubsystem<UMEOAilmentSubsystem>())
            {
                AilmentSub->OnAilmentStateChanged.RemoveDynamic(this, &AMEOCharacterBase::HandleAilmentStateChanged);
            }
        }
    }

    Super::EndPlay(EndPlayReason);
}

bool AMEOCharacterBase::ReceiveDamagePacket(FMEODamagePacket& InOutDamagePacket)
{
    if (!HasAuthority() || IsCharacterDead() || !StatComponent)
    {
        return false;
    }

    UWorld* World = GetWorld();
    UMEODamageSubsystem* DamageSub = World ? World->GetSubsystem<UMEODamageSubsystem>() : nullptr;
    if (!DamageSub)
    {
        return false;
    }

    //  1.피격자(본인)의 최신 방어 스텟 스냅샷을 패킷 방어자 슬룻에 주입
    const FMEOCombatStatSnapshot DefenderSnapshot = StatComponent->GetCombatStatSnapshot();
    InOutDamagePacket.TargerActor = this;
    InOutDamagePacket.StatSnapShot.Armor = DefenderSnapshot.Armor;
    InOutDamagePacket.StatSnapShot.EvasionRating = DefenderSnapshot.EvasionRating;
    InOutDamagePacket.StatSnapShot.Resitances = DefenderSnapshot.Resitances;
    InOutDamagePacket.StatSnapShot.CurrentEnergyShield = DefenderSnapshot.CurrentEnergyShield;

    //  2. 6단계 데미지 연산 파이프 라인 실행
    InOutDamagePacket = DamageSub->CalculateDamage(InOutDamagePacket);

    //  회피 성공 시 0 데미지로 즉시 종료
    if (InOutDamagePacket.bIsEvaded)
    {
        OnCharacterDamaged.Broadcast(InOutDamagePacket.InstigatorActor, InOutDamagePacket);
        NotifyMonsterHitToController(InOutDamagePacket);
        return true;
    }

    //  3.감전(Shock)등 받는 피해 증폭 디버프 반영 후 최종 ES/생명력 차감
    UMEOAilmentSubsystem* AilmentSub = World->GetSubsystem<UMEOAilmentSubsystem>();
    const float ShockMult = AilmentSub ? AilmentSub->GetShockDamageTakenMultiplier(this) : 1.0f;

    const float FinalESDamage = InOutDamagePacket.FinalDamageToEnergyShield * ShockMult;
    const float FinalLifeDamage = InOutDamagePacket.FinalDamageToLife * ShockMult;
    InOutDamagePacket.FinalDamageToEnergyShield = FinalESDamage;
    InOutDamagePacket.FinalDamageToLife = FinalLifeDamage;
    InOutDamagePacket.TotalFinalDamage = FinalESDamage + FinalLifeDamage;

    StatComponent->ApplyMitigatedDamage(FinalLifeDamage, FinalESDamage);

    //  4. 5대 속성 실피해 기반 상태이상(점화,동결,감전,중독) 판정 및 부여
    if (AilmentSub)
    {
        FMEOAilmentEvaluationParams EvalParams;
        EvalParams.TargetAilmentThreshold = FMath::Max(1.0f, StatComponent->GetResourcePool().MaxHealth);

        if (IsValid(InOutDamagePacket.InstigatorActor))
        {
            if (const UMEOStatComponent* AttackStat = InOutDamagePacket.InstigatorActor->FindComponentByClass<UMEOStatComponent>())
            {
                EvalParams.AilmentChanceBonus = AttackStat->GetStatValueByTag(FName("Stat.AilmentChance.Percent"), 0.0f);
                EvalParams.DurationMultiplier = FMath::Max(0.1f, 1.0f + AttackStat->GetStatValueByTag(FName("Stat.AilmentDuration.Percent"), 0.0f));
                EvalParams.MagnitudeMultiplier = FMath::Max(0.1f, 1.0f + AttackStat->GetStatValueByTag(FName("Stat.AilmentEffect.Percent"), 0.0f));
            }
        }
        AilmentSub->EvaluateAndApplyAilments(InOutDamagePacket, EvalParams);
    }

    //  5. 트리거 서브시스템(메타 젬) 전투 이벤트 전파
    if (UMEOTriggerSubsystem* TriggerSub = World->GetSubsystem<UMEOTriggerSubsystem>())
    {
        //  5-A. 피격자 기준 누적 피해 발동(Cast When Damage Taken)
        if (InOutDamagePacket.TotalFinalDamage > 0.0f)
        {
            FMEOTriggerEventContext DamageTakenCtx;
            DamageTakenCtx.Condition = EMEOTriggerCondition::OnDamageTaken;
            DamageTakenCtx.SourceActor = this;
            DamageTakenCtx.TargetActor = InOutDamagePacket.InstigatorActor;
            DamageTakenCtx.EventLocation = GetActorLocation();
            DamageTakenCtx.EventValue = InOutDamagePacket.TotalFinalDamage;
            TriggerSub->NotifyCombatEvent(DamageTakenCtx);
        }

        //  5-B. 공격자 기준 치명타 적중 발동(Cast on Critical Strike)
        if (InOutDamagePacket.bIsCriticalHit && IsValid(InOutDamagePacket.InstigatorActor))
        {
            FMEOTriggerEventContext CritCtx;
            CritCtx.Condition = EMEOTriggerCondition::OnCriticalHit;
            CritCtx.SourceActor = InOutDamagePacket.InstigatorActor;
            CritCtx.TargetActor = this;
            CritCtx.EventLocation = GetActorLocation();
            CritCtx.EventValue = InOutDamagePacket.TotalFinalDamage;
            TriggerSub->NotifyCombatEvent(CritCtx);
        }
    }
    OnCharacterDamaged.Broadcast(InOutDamagePacket.InstigatorActor, InOutDamagePacket);
    NotifyMonsterHitToController(InOutDamagePacket);
    //  6.피격 결과 생명력 0 이하가 된 경우 사망 및 처치(OnKill) 트리거 처리
    if (StatComponent->isDead() && !bIsDeadHandled)
    {
        if (UMEOTriggerSubsystem* TriggerSub = World->GetSubsystem<UMEOTriggerSubsystem>())
        {
            if (IsValid(InOutDamagePacket.InstigatorActor))
            {
                FMEOTriggerEventContext KillCtx;
                KillCtx.Condition = EMEOTriggerCondition::OnKill;
                KillCtx.SourceActor = InOutDamagePacket.InstigatorActor;
                KillCtx.TargetActor = this;
                KillCtx.EventLocation = GetActorLocation();
                KillCtx.EventValue = 1.0f;
                TriggerSub->NotifyCombatEvent(KillCtx);
            }
        }
        HandleDeath(InOutDamagePacket.InstigatorActor);
    }
    return true;

    //  그니깐 이게 몬스터,플레이어 상관없이 일어나는 일들인거지?
}

void AMEOCharacterBase::NotifyMonsterHitToController(FMEODamagePacket& InOutDamagePacket)
{
    if (!this->IsA<AMEOMonsterBase>())
    {
        return;
    }

    AMEOPlayerController* PC = nullptr;
    if (const APawn* InstigatorPawn = Cast<APawn>(InOutDamagePacket.InstigatorActor))
    {
        PC = Cast<AMEOPlayerController>(InstigatorPawn->GetController());
    }

    // 독립 카메라 구조에서는 전투 캐릭터의 GetController()가 nullptr이므로 폴백 처리
    if (!PC && GetWorld())
    {
        PC = Cast<AMEOPlayerController>(GetWorld()->GetFirstPlayerController());
    }

    if (PC && PC->IsLocalController())
    {
        PC->NotifyMonsterHit(this);
    }
}

bool AMEOCharacterBase::IsCharacterDead() const
{
    return bIsDeadHandled||(StatComponent&&StatComponent->isDead());
}

void AMEOCharacterBase::RefreshMovementSpeedFromActionSpeed()
{
    UCharacterMovementComponent* MoveComp = GetCharacterMovement();
    if (!MoveComp)
    {
        return;
    }

    float ActionSpeedMult = 1.0f;
    if (UWorld* World = GetWorld())
    {
        if (const UMEOTimeSubsystem* TimeSub = World->GetSubsystem<UMEOTimeSubsystem>())
        {
            ActionSpeedMult = TimeSub->GetEffectiveActionSpeed(this);
        }
    }

    MoveComp->MaxWalkSpeed = BaseMoveSpeed * ActionSpeedMult;
}

void AMEOCharacterBase::HandleSkillExecuted(int32 SkillSlotIndex, FName ActiveSkillRowName, const FMEODamagePacket& PreparedDamagePacket, AActor* TargetActor, FVector TargetLocation)
{
    //  기본 구현: 대상 액터가 직접 지정된 즉시 타격형 스킬의 경우 바로 피격 정산 호출
    //  (투사체,범위 스폰은 하위 클래스 AMEOPlayerChar/ AMEOMonsterCharacter에서 오버라이드)
    if (AMEOCharacterBase* TargetChar = Cast<AMEOCharacterBase>(TargetActor))
    {
        FMEODamagePacket MutablePacket = PreparedDamagePacket;
        TargetChar->ReceiveDamagePacket(MutablePacket);
    }

    //  그냥 즉시 타격형이고 맞은놈은 데미지 받는 함수를 FMEODamagePacket를 넣어서 호출하는거네?
    //  뭐 세부적인건 그 하위 클래스에서 구현하면 된다고는 생가하고 있긴하다.
    //  뭐 몽타주를 활용한 Notify 형식이나 그런걸로?
    //  근데 갑자기 생각났는데 애니메이션 처리를 어떻게하지?
    //  AnimInstance도 작성해야하는거 아닌가?그리고 애니메이션 처리를 한곳에서 하는 AnimComponent도 작성을 해야하는것일까?
    //  막 HandleAnimState 같은걸로 함수를 만들어서 통제해야하나?
}

void AMEOCharacterBase::HandleAilmentStateChanged(AActor* TargetActor, EMEOAilmentType AilmentType, bool bApplied)
{
    if (TargetActor != this)
    {
        return;
    }
    
    // 동결(Freeze) 부여,해제 시 즉시 이동 속도를 0 또는 정상 배율로 갱신
    if (AilmentType == EMEOAilmentType::Freeze)
    {
        RefreshMovementSpeedFromActionSpeed();
    }
    /*
    //  상태이상 신규 유발 시 공격자의 Cast on Freeze/Shock/Ignite 트리거 통지 
    if (bApplied && HasAuthority())
    {
        if (UWorld* World = GetWorld())
        {
            if (UMEOTriggerSubsystem* TriggerSub = World->GetSubsystem<UMEOTriggerSubsystem>())
            {
                FMEOTriggerEventContext AilmentCtx;
                AilmentCtx.Condition = EMEOTriggerCondition::OnAilmentInflicted;
                AilmentCtx.SourceActor = this;
                AilmentCtx.TargetActor = this;  //  <- 목표물도 this라고 왜? TargetActor 아니야?이건 적용 대상 아니야? 위가 발생 시킨 원인이고?
                AilmentCtx.EventLocation = GetActorLocation();
                TriggerSub->NotifyCombatEvent(AilmentCtx);
            }
        }
    }
    */
}

void AMEOCharacterBase::HandleDeath(AActor* KillerActor)
{
    if (bIsDeadHandled)
    {
        return;
    }
    bIsDeadHandled = true;

    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->DisableMovement();
        MoveComp->StopMovementImmediately();
    }

    if (UCapsuleComponent* Capsule = GetCapsuleComponent())
    {
        Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }

    OnCharacterDied.Broadcast(this, KillerActor);
}

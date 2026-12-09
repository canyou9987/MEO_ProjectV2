// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/Combat/MEOProjectileBase.h"
#include "MEO_ProjectV2/Character/MEOCharacterBase.h"
#include "MEO_ProjectV2/Character/MEOMonsterBase.h"     //  <- 이것도 인터페이스로 대체가 가능하지 않을까?
#include "MEO_ProjectV2/SubSystem/MEOPoolingSubsystem.h"
#include "Components/SphereComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "TimerManager.h"
#include "GameplayTagContainer.h"

// Sets default values
AMEOProjectileBase::AMEOProjectileBase()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicateMovement(true);

    //  1. 충돌 구체 컴포넌트 설정
    CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSpher"));
    CollisionSphere->InitSphereRadius(24.0f);
    CollisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    CollisionSphere->SetCollisionObjectType(ECC_WorldDynamic);
    CollisionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
    CollisionSphere->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
    CollisionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    CollisionSphere->SetGenerateOverlapEvents(true);
    RootComponent = CollisionSphere;

    //  2. 투사체 이동 컴포넌트 설정 (풀 대기 상태에서는 비활성)
    ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
    ProjectileMovement->UpdatedComponent = CollisionSphere;
    ProjectileMovement->InitialSpeed = 1800.0f;
    ProjectileMovement->MaxSpeed = 1800.0f;
    ProjectileMovement->bRotationFollowsVelocity = true;
    ProjectileMovement->bShouldBounce = false;
    ProjectileMovement->ProjectileGravityScale = 0.0f;
    ProjectileMovement->bAutoActivate = false;

    //  근데 이것은 그냥 베이스 투사체인거지,이것을 특정한 발사체로 만들려면 이 발사체를 상속받아야지않을까?
    //  예를들어 석궁 볼트 발사체는 BoltProjectile.h 나 유탄은 GranadeProjectile 같이 목적과 기능에 맞는 발사체를 이 AMEOProjectileBase를 상속받아서 만들어야하는거네?
    //  그렇다면 개별적인 발사체 클래스를 만들어야 하는건 필수적 일텐데, 왜 AMEOProjectileBase를 추상클래스로 만들지 않았을까?
    //  그것은 만약 캐릭터가 발사채를 발사하는 스킬을 썻는데 해당스킬에 발사체가 등록이 안되있다면 디폴트로 AMEOProjectileBase가 발사되도록 일부러 그런게 아닐까?
    //  즉 특성화된 발사체를 만들려면,유탄,석궁 볼트,파이어볼,유탄,레일건 등등을 만들려면 거기에 맞는 발사체 클래스를 만들어야하고
    //  이 AMEOProjectileBase는 가장 기본적으로,가장 포괄적으로,가장 기초가되는 클래스로 설계되는건가?
}

// Called when the game starts or when spawned
void AMEOProjectileBase::BeginPlay()
{
	Super::BeginPlay();

    if (CollisionSphere)
    {
        CollisionSphere->OnComponentBeginOverlap.AddDynamic(this, &AMEOProjectileBase::HandleSphereBeginOverlap);
        //  와 오버랩 이벤트를 만들지 않고 오버랩이 되면 이 이벤트가 실행되도록 하는거네? 신기하다....
        CollisionSphere->OnComponentHit.AddDynamic(this, &AMEOProjectileBase::HandleSphereHit);
    }
	
}

void AMEOProjectileBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(TimerHandle_LifeSpan);
    }

    if (CollisionSphere)
    {
        CollisionSphere->OnComponentBeginOverlap.RemoveDynamic(this, &AMEOProjectileBase::HandleSphereBeginOverlap);
        CollisionSphere->OnComponentHit.RemoveDynamic(this, &AMEOProjectileBase::HandleSphereHit);
    }

    Super::EndPlay(EndPlayReason);
}

void AMEOProjectileBase::ActivateProjectile(const FVector& SpawnLocation, const FVector& LaunchDirection, const FMEODamagePacket& InDamagePacket, AActor* InHomingTarget, float InSpeed, int32 InPierceCount, float InExplosionRadius, float InMaxLifeSpan)
{
    //  1. 상태 및 데미지 패킷 초기화
    CachedDamagePacket = InDamagePacket;
    RemainingPierceCount = FMath::Max(0, InPierceCount);
    ExplosionRadius = FMath::Max(0.0f, InExplosionRadius);
    AlreadyHitActors.Reset();
    bIsActiveInWorld = true;

    const FVector SafeDir = LaunchDirection.GetSafeNormal2D();
    const FVector FinalDir = SafeDir.IsNearlyZero() ? GetActorForwardVector() : SafeDir;

    SetActorLocationAndRotation(SpawnLocation, FinalDir.Rotation());
    SetActorHiddenInGame(false);

    //  2.서버 권한에서만 피격/충돌 판정 활성화 (클라이언트는 시각 이동만 수행)
    if (CollisionSphere)
    {
        CollisionSphere->SetCollisionEnabled(HasAuthority() ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
    }

    //  3. 이동 컴포넌트 속도 및 유도 타겟 설정
    if (ProjectileMovement)
    {
        ProjectileMovement->InitialSpeed = InSpeed;
        ProjectileMovement->MaxSpeed = InSpeed;
        ProjectileMovement->Velocity = FinalDir * InSpeed;

        const bool bShouldHome = CachedDamagePacket.DamageTags.HasTag(FGameplayTag::RequestGameplayTag(FName("Skill.Homing"), false));
        if (bShouldHome && IsValid(InHomingTarget) && InHomingTarget->GetRootComponent())
        {
            ProjectileMovement->bIsHomingProjectile = true;
            ProjectileMovement->HomingTargetComponent = InHomingTarget->GetRootComponent();
            ProjectileMovement->HomingAccelerationMagnitude = InSpeed * 4.0f;
        }
        else
        {
            ProjectileMovement->bIsHomingProjectile = false;
            ProjectileMovement->HomingTargetComponent = nullptr;
        }

        ProjectileMovement->Activate(true);
    }

    //  4. 서버 기준 최대 생존 타이머 가동 (만료 시 풀로 자동 반납)
    if (HasAuthority())
    {
        if (UWorld* World = GetWorld())
        {
            World->GetTimerManager().ClearTimer(TimerHandle_LifeSpan);
            World->GetTimerManager().SetTimer(
                TimerHandle_LifeSpan,
                this,
                &AMEOProjectileBase::DeactiveAndReturnToPool,
                FMath::Max(0.1f, InMaxLifeSpan),
                false
            );
        }
    }
}

void AMEOProjectileBase::DeactiveAndReturnToPool()
{
    if (!bIsActiveInWorld)
    {
        return;
    }

    bIsActiveInWorld = false;
    AlreadyHitActors.Reset();

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(TimerHandle_LifeSpan);
    }

    if (CollisionSphere)
    {
        CollisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }

    if (ProjectileMovement)
    {
        ProjectileMovement->StopMovementImmediately();
        ProjectileMovement->bIsHomingProjectile = false;
        ProjectileMovement->HomingTargetComponent = nullptr;
        ProjectileMovement->Deactivate();
    }

    //  UMEOPoolingSubsystem으로 반납 (풀이 가득 찼거나 없으면 내부에서 안전하게 Destory 처리 )
    if (UWorld* World = GetWorld())
    {
        if (UMEOPoolingSubsystem* PoolSub = World->GetSubsystem<UMEOPoolingSubsystem>())
        {
            PoolSub->ReturnToPool(this);
            return;
        }
    }

    Destroy();
}

void AMEOProjectileBase::HandleSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
    if (!HasAuthority() || !bIsActiveInWorld || !IsValid(OtherActor) || OtherActor == this)
    {
        return;
    }

    //  발사자 본인 제외
    if (OtherActor == CachedDamagePacket.InstigatorActor)
    {
        return;
    }

    //  1.캐릭터(적)와 충돌한 경우
    if (AMEOCharacterBase* HitChar = Cast<AMEOCharacterBase>(OtherActor))
    {
        if (!IsVaildEntryTarget(HitChar))
        {
            return;
        }

        //  관통 투사체가 이미 타격한 대상인지 중복 검사
        for (const TWeakObjectPtr<AActor>& PrevHit : AlreadyHitActors)
        {
            if (PrevHit.Get() == HitChar)
            {
                return;
            }
        }
        AlreadyHitActors.Add(HitChar);

        //  관통 패킷 복사본을 조립하여 피격 정산 허브 호출 (원본 CachedDamagePacket 보존)
        FMEODamagePacket HitPacket = CachedDamagePacket;
        HitPacket.TargerActor = HitChar;
        HitChar->ReceiveDamagePacket(HitPacket);

        //  폭발 반경이 설정된 투사체라면 직격 위치 기준 범위 폭발 동시 발동
        if (ExplosionRadius > 0.0f)
        {
            TriggerAoEExplosion(GetActorLocation());
        }

        //  관통 횟수가 남아 있으면 차감 후 계속 비행, 0이면 풀로 반납
        if (RemainingPierceCount > 0)
        {
            --RemainingPierceCount;
            return;
        }

        DeactiveAndReturnToPool();
        return;
    }

    //  2.  벽,지형(WorldStatic)에 부딫힌 경우 폭발 처리 후 풀로 반납
    if (ExplosionRadius > 0.0f)
    {
        TriggerAoEExplosion(GetActorLocation());
    }

    DeactiveAndReturnToPool();
}

void AMEOProjectileBase::HandleSphereHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
    if (!HasAuthority() || !bIsActiveInWorld || OtherActor == CachedDamagePacket.InstigatorActor)
    {
        return;
    }

    if (ExplosionRadius > 0.0f)
    {
        TriggerAoEExplosion(Hit.ImpactPoint);
    }

    DeactiveAndReturnToPool();
}

void AMEOProjectileBase::TriggerAoEExplosion(const FVector& ExplosionCenter)
{
    UWorld* World = GetWorld();
    if (!World || ExplosionRadius <= 0.0f)
    {
        return;
    }

    TArray<FOverlapResult> Overlaps;
    FCollisionQueryParams QueryParams;
    QueryParams.AddIgnoredActor(this);
    if (IsValid(CachedDamagePacket.InstigatorActor))
    {
        QueryParams.AddIgnoredActor(CachedDamagePacket.InstigatorActor);
        //  시전자는 예외 처리
    }

    const bool bHasOverlaps = World->OverlapMultiByChannel(         //  오버렙을 시킬 스피어 제작?
        Overlaps,
        ExplosionCenter,
        FQuat::Identity,
        ECC_Pawn,
        FCollisionShape::MakeSphere(ExplosionRadius),
        QueryParams
    );

    if (!bHasOverlaps)
    {
        return;
    }

    TSet<AActor*> ProcessedTargets;
    for (const FOverlapResult& Result : Overlaps)
    {
        AActor* OverlappedActor = Result.GetActor();
        if (!IsValid(OverlappedActor) || ProcessedTargets.Contains(OverlappedActor))
        {
            continue;
        }

        if (AMEOCharacterBase* TargetChar = Cast<AMEOCharacterBase>(OverlappedActor))
        {
            if (IsVaildEntryTarget(TargetChar))
            {
                ProcessedTargets.Add(TargetChar);

                FMEODamagePacket AoEPacket = CachedDamagePacket;
                AoEPacket.TargerActor = TargetChar;
                TargetChar->ReceiveDamagePacket(AoEPacket);
            }
        }
    }
}

bool AMEOProjectileBase::IsVaildEntryTarget(AActor* CandidateActor) const
{
    AMEOCharacterBase* CandidateChar = Cast<AMEOCharacterBase>(CandidateActor);
    if (!IsValid(CandidateChar) || CandidateChar->IsCharacterDead())
    {
        return false;
    }

    //  발사자 본인 제외
    if (CandidateChar == CachedDamagePacket.InstigatorActor)
    {
        return false;
    }

    // TODO: [AMEOMonsterBase / 진영 태그(Faction) 도입 시 플레이어 간 아군 오사(Friendly Fire) 차단 로직 추가]
    //  음? 그러게? 지금 그냥 플레이어,몬스터 베이스밖에 없고,발사체에서 체크하는건 내가 쏜건지 체크하는거라
    //  아군 오사,NPC 오사가 일어나지 않도록 예외처리 잘해야겠네?
    //  반대로 적 몬스터 끼리도 오사가 안일어나도록 처리를 잘해줘야겟네?

    //  추가 : 발사자와 피격 대상의 진영 판별 (몬스터 간 팀킬 및 플레이어 간 아군 오사 차단)
    const AMEOMonsterBase* InstigatorMonster = Cast<AMEOMonsterBase>(CachedDamagePacket.InstigatorActor);
    const AMEOMonsterBase* CandidateMonster = Cast<AMEOMonsterBase>(CandidateChar);

    const EMEOCharacterFaction InstigatorFaction = InstigatorMonster
        ? InstigatorMonster->GetFaction()
        : EMEOCharacterFaction::Player;

    const EMEOCharacterFaction CandidateFaction = CandidateMonster
        ? CandidateMonster->GetFaction()
        : EMEOCharacterFaction::Player;

    if (CandidateFaction == EMEOCharacterFaction::Neutral || InstigatorFaction == CandidateFaction)
    {
        return false;
    }

    return true;
}


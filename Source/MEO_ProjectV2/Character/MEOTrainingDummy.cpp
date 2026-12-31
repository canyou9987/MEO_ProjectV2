// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/Character/MEOTrainingDummy.h"
#include "MEO_ProjectV2/Character/MEOPlayerCharacter.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/CharacterMovementComponent.h"   
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AMEOTrainingDummy::AMEOTrainingDummy()
{
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;

    //  AI 이동/회전 비활성화 (제자리 고정)
    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->DisableMovement();
        MoveComp->bOrientRotationToMovement = false;
        //  근데 이렇게 설정을 해줘야하지 고정 되는건가?
        //  그냥 내뚸도 안움직이지 않을까? Posses도 안하고 잇으면?
    }

    //  드랍 방지
    LootDropTable = nullptr;

    InteractProximitySphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractProximitySphere"));
    InteractProximitySphere->SetupAttachment(RootComponent);
    InteractProximitySphere->SetSphereRadius(InteractProximityRadius);
    InteractProximitySphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    InteractProximitySphere->SetCollisionResponseToAllChannels(ECR_Ignore);
    InteractProximitySphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
}

void AMEOTrainingDummy::BeginPlay()
{
    Super::BeginPlay();

    if (InteractProximitySphere)
    {
        InteractProximitySphere->SetSphereRadius(InteractProximityRadius);
        InteractProximitySphere->OnComponentBeginOverlap.AddDynamic(this, &AMEOTrainingDummy::OnInteractSphereBeginOverlap);    //  이렇게 오버랩 이벤트를 연결할수가 있구나?
        InteractProximitySphere->OnComponentEndOverlap.AddDynamic(this, &AMEOTrainingDummy::OnInteractSphereEndOverlap);
    }

    if (HasAuthority() && StatComponent)
    {
        const FMEOResourcePool& Pool = StatComponent->GetResourcePool();
        PrevHealth = Pool.CurrentHealth;
        PrevEnergyShield = Pool.CurrentEnergyShield;

        StatComponent->SetImmortal(true);
        StatComponent->OnHealthChanged.AddDynamic(this, &AMEOTrainingDummy::HandleHealthChanged);
        StatComponent->OnEnergyShieldChanged.AddDynamic(this, &AMEOTrainingDummy::HandleEnergyShieldChanged);
    }
}

void AMEOTrainingDummy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(TimerHandle_AutoReset);
    }

    Super::EndPlay(EndPlayReason);
}

void AMEOTrainingDummy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AMEOTrainingDummy, TotalDamage);
    DOREPLIFETIME(AMEOTrainingDummy, LastHitDamage);
    DOREPLIFETIME(AMEOTrainingDummy, CurrentDPS);
    DOREPLIFETIME(AMEOTrainingDummy, ElapsedCombatTime);

}

void AMEOTrainingDummy::ResetDummy()
{
    if (!HasAuthority())
    {
        return;
    }

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(TimerHandle_AutoReset);
    }

    //  변수들 모두 초기화
    bInCombat = false;
    CombatStartTime = 0.0;
    TotalDamage = 0.0f;
    LastHitDamage = 0.0f;
    CurrentDPS = 0.0f;
    ElapsedCombatTime = 0.0f;

    //  그리고 다시 HP/ES 채우기
    RefillDummyResource();

    OnDummyDamageRecorded.Broadcast(0.0f, 0.0f, 0.0f);
    BP_OnDummyReset();
}

void AMEOTrainingDummy::HandleDeath(AActor* KillerActor)
{
    //  부모(AMEOMonsterBase::HandleDeath)의 시체 타이머/드랍/스냅샷 사망 기록을 호출하지 않고
    //  즉시 체력/ES를 복구해 불사 상태 유지
    if (!HasAuthority())
    {
        return;
    }

    //  죽었다고 함수 호출되면 바로 복구
    RefillDummyResource();
}

void AMEOTrainingDummy::HandleHealthChanged(float CurrentValue, float MaxValue)
{
    if (!HasAuthority() || bIsRefillingInternally)
    {
        PrevHealth = CurrentValue;
        return;
    }

    // 불사 즉시 회복 등 체력이 증가한 경우 데미지 계산 제외
    if (CurrentValue > PrevHealth)
    {
        PrevHealth = CurrentValue;
        return;
    }

    const float DamageDelta = PrevHealth - CurrentValue;
    PrevHealth = CurrentValue;

    if (DamageDelta > 0.0f)
    {
        RecordDamageDelta(DamageDelta);
    }

}

void AMEOTrainingDummy::HandleEnergyShieldChanged(float CurrentValue, float MaxValue)
{
    if (!HasAuthority() || bIsRefillingInternally)
    {
        PrevEnergyShield = CurrentValue;
        return;
    }

    const float DamageDelta = PrevEnergyShield - CurrentValue;
    PrevEnergyShield = CurrentValue;

    if (DamageDelta > 0.0f)
    {
        RecordDamageDelta(DamageDelta);
    }
}

void AMEOTrainingDummy::OnInteractSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
    if (Cast<AMEOPlayerCharacter>(OtherActor))
    {
        BP_OnInteractionProximityChanged(true, OtherActor);
    }
}

void AMEOTrainingDummy::OnInteractSphereEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
    if (Cast<AMEOPlayerCharacter>(OtherActor))
    {
        BP_OnInteractionProximityChanged(false, OtherActor);
    }
}

void AMEOTrainingDummy::RecordDamageDelta(float DamageDelta)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const double Now = World->GetTimeSeconds();
    if (!bInCombat)
    {
        bInCombat = true;
        CombatStartTime = Now;
        ElapsedCombatTime = 0.0f;
    }
    else
    {
        ElapsedCombatTime = static_cast<float>(Now - CombatStartTime);
    }

    TotalDamage += DamageDelta;
    LastHitDamage = DamageDelta;

    const float EffectiveSeconds = FMath::Max(1.0f, ElapsedCombatTime);
    CurrentDPS = TotalDamage / EffectiveSeconds;

    OnDummyDamageRecorded.Broadcast(TotalDamage, LastHitDamage, CurrentDPS);
    BP_OnDummyHit(DamageDelta, TotalDamage, CurrentDPS);

    UE_LOG(LogTemp, Warning, TEXT("[Dummy] Hit=%.1f | Total=%.1f | DPS=%.1f"), DamageDelta, TotalDamage, CurrentDPS);

    //  비전투 자동 리셋 타이머 갱신
    World->GetTimerManager().SetTimer(
        TimerHandle_AutoReset,
        this,
        &AMEOTrainingDummy::HandleAutoResetTimer,
        FMath::Max(1.0f, CombatResetDelay),
        false
    );
}

void AMEOTrainingDummy::HandleAutoResetTimer()
{
    ResetDummy();
}

void AMEOTrainingDummy::RefillDummyResource()
{
    if (!StatComponent)
    {
        return;
    }

    bIsRefillingInternally = true;
    StatComponent->FillResourcesToMax();

    const FMEOResourcePool& Pool = StatComponent->GetResourcePool();
    PrevHealth = Pool.CurrentHealth;
    PrevEnergyShield = Pool.CurrentEnergyShield;
    bIsRefillingInternally = false;
}

/*
*   #include "GameFramework/CharacterMovementComponent.h"   //  <-이거 필요한가?
    <- 필요하다.
    ACharacter는 해당 컴포넌트를 전방 선언만 해두기 때문에 멤버 함수(DisableMovement, bOrientRotationToMovement)를 쓰려면 include가 있어야 하고,
    Possess를 안 해도 나중에 넉백이나 밀림/물리 충격이 들어올 때 제자리에 고정하려면 꺼두는 게 안전합니다.
*/

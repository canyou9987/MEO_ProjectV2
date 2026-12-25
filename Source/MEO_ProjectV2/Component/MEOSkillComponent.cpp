// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/Component/MEOSkillComponent.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "MEO_ProjectV2/SubSystem/MEOResourceSubsystem.h"
#include "MEO_ProjectV2/SubSystem/MEOTimeSubsystem.h"
#include "MEO_ProjectV2/SubSystem/MEOTriggerSubsystem.h"
#include "MEO_ProjectV2/SubSystem/MEODiceSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"

// Sets default values for this component's properties
UMEOSkillComponent::UMEOSkillComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.

	PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);

	
}


// Called when the game starts
void UMEOSkillComponent::BeginPlay()
{
	Super::BeginPlay();

	//  서버 권한에서 메타 젬(Trigger) 자동 시전 이벤트 구독
    if (GetOwner() && GetOwner()->HasAuthority())
    {
        if (UWorld* World = GetWorld())
        {
            if (UMEOTriggerSubsystem* TriggerSub = World->GetSubsystem<UMEOTriggerSubsystem>())
            {
                TriggerSub->OnMetaSkillTriggered.AddDynamic(this, &UMEOSkillComponent::HandleMetaSkillTriggered);
                //  그니깐,HandleMetaSkillTriggered가 일어나면 자동으로 TriggerSub의 OnMetaSkillTriggered 브로드케스트가 나간다는 말이야?
                //  그럼 브로드케스트에서 날려야할 그 내용은 어떻게 전달하는거지?
                //  아 반대구나? UMEOTriggerSubsystem에서 OnMetaSkillTriggered 브로드케스트하는걸
                //  UMEOSkillComponent::HandleMetaSkillTriggered가 사용되도록? 구독을 하겠다는거구나?
                //  OnMetaSkillTriggered 브로드케스트 될때 날리는 변수들과 함께?
            }
        }
    }
	
}

void UMEOSkillComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (GetOwner() && GetOwner()->HasAuthority())
    {
        if (UWorld* World = GetWorld())
        {
            if (UMEOTriggerSubsystem* TriggerSub = World->GetSubsystem<UMEOTriggerSubsystem>())
            {
                TriggerSub->OnMetaSkillTriggered.RemoveDynamic(this, &UMEOSkillComponent::HandleMetaSkillTriggered);
                TriggerSub->ClearAllBindingForActor(GetOwner());
            }
        }
    }

    Super::EndPlay(EndPlayReason);

}

void UMEOSkillComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(UMEOSkillComponent, SocketedSkills);
    DOREPLIFETIME(UMEOSkillComponent, ActiveSpiritAuraSlots);
}

void UMEOSkillComponent::SetSkillDataTables(UDataTable* InActiveSkillDataTable, UDataTable* InSupportGemDataTable)
{
    ActiveSkillDataTable = InActiveSkillDataTable;
    SupportGemDataTable = InSupportGemDataTable;

    //  SetSkillDataTables이 데이터 테이블을 꼳아서 진행을 하는건데,
    //  다음을 했으면 좀더 편하게 작업을 편하게 할수있지않았을까 생각하는데?
    //  1.SetSkillDataTables을 BeginPlay() 안에서 구동하게 한다. <- 하지만 어떤 데이터 테이블을 넣는지 모르죠?
    //  2.Socket을 만들어서 처음부터 거기다가 넣고 BeginPlay() 함수안에 넣는다. <- 정말 좋은 생각이지만,런타임에서 데이터를 받아야한다면?
    //  근데 마스터 데이터 테이블이잖아?그러면 이 데이터 테이블을 넣으면 다른거 다 필요없다는거 아니야?
    //  <-그냥 BP에서 작업을 하십쇼.그 일본 아저씨들이 손으로 가리키면서 작업하는것처럼 점검하면서 작업하는것처럼
    //  BP에서 넣을때 마지막으로 확인 할수있게 해.
}

bool UMEOSkillComponent::SocketActiveSkill(int32 SkillSlotIndex, FName ActiveSkillRowName, int32 SkillLevel)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !IsValidSlotIndex(SkillSlotIndex))
    {
        return false;
    }

    if (!ActiveSkillDataTable || ActiveSkillRowName.IsNone())
    {
        UE_LOG(LogTemp, Error, TEXT("[SocketActiveSkill] FAIL: DT=%s, Row=%s"),
            *GetNameSafe(ActiveSkillDataTable), *ActiveSkillRowName.ToString());
        return false;
    }

    if (!ActiveSkillDataTable->FindRow<FMEOActiveSkillTableRow>(ActiveSkillRowName, TEXT("SocketActiveSkill")))
    {
        UE_LOG(LogTemp, Error, TEXT("[SocketActiveSkill] FAIL: Row '%s' not found in DT '%s'"),
            *ActiveSkillRowName.ToString(), *GetNameSafe(ActiveSkillDataTable));
        return false;
    }

    //  동일 액티브 스킬 중복 차단 (다른 슬룻에 이미 존재 시 실패)
    for (const FMEOSocketedSkillInstance& Existing : SocketedSkills)
    {
        if (Existing.SkillSlotIndex != SkillSlotIndex && Existing.ActiveSkillRowName == ActiveSkillRowName)
        {
            UE_LOG(LogTemp, Warning, TEXT("[SocketActiveSkill] FAIL: Duplicate active skill '%s' already in slot %d"),
                *ActiveSkillRowName.ToString(), Existing.SkillSlotIndex);
            return false;
        }
    }

    //  기존 슬룻에 장착된 스킬이 있다면 오라 정신력 및 메타 트리거 선행 정리
    if (FindSlotEntry(SkillSlotIndex) != nullptr)
    {
        UnsocketActiveSkill(SkillSlotIndex);
    }
    
    FMEOSocketedSkillInstance NewEntry;
    NewEntry.SkillSlotIndex = SkillSlotIndex;
    NewEntry.ActiveSkillRowName = ActiveSkillRowName;
    NewEntry.SkillLevel = FMath::Max(1, SkillLevel);   // 만약 "스킬 레벨 2증가" 가 붙어있다면 이거 반영이 되는건가?
    SocketedSkills.Add(NewEntry);

    OnSkillSlotUpdated.Broadcast(SkillSlotIndex);
    return true;
    //  여기서 true가 안나오면 장착은 되있는데 비활성화인건가?
    //  아니면 장착 자체가 안되는건가?
}

bool UMEOSkillComponent::UnsocketActiveSkill(int32 SkillSlotIndex)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !IsValidSlotIndex(SkillSlotIndex))
    {
        return false;
    }

    const FMEOSocketedSkillInstance* ExistingEntry = FindSlotEntry(SkillSlotIndex);
    if (!ExistingEntry)
    {
        return false;
    }
    //  활성화 중인 정신력(Spirit) 오라가 있다면 점유 해제
    if (ActiveSpiritAuraSlots.Contains(SkillSlotIndex))
    {
        if (UWorld* World = GetWorld())
        {
            if (UMEOResourceSubsystem* ResourceSub = World->GetSubsystem<UMEOResourceSubsystem>())
            {
                const FName ReservationId = FName(*FString::Printf(TEXT("SkillSlot_%d_%s"), SkillSlotIndex, *ExistingEntry->ActiveSkillRowName.ToString()));
                ResourceSub->UnreserveSpirit(GetOwner(), ReservationId);
            }
        }
        ActiveSpiritAuraSlots.Remove(SkillSlotIndex);
        OnSpiritAuraToggled.Broadcast(SkillSlotIndex, false);
    }
    //  연결된 메타 트리거 바인딩 제거
    ClearMetaTriggerBindingsForSlot(SkillSlotIndex);

    SocketedSkills.RemoveAll([SkillSlotIndex](const FMEOSocketedSkillInstance& Entry)
        {
            return Entry.SkillSlotIndex == SkillSlotIndex;
        });

    OnSkillSlotUpdated.Broadcast(SkillSlotIndex);
    return true;
    //  true가 나오면 퀵슬룻에서 액티브 스킬이 제거되는건데,여기서 false가 나오면 무슨 경우인거지?
    //  그리고 여기가 "퀵슬룻" 이지 스킬을 장착하는 "스킬슬룻"이 아닌건가?
    //  "퀵 슬룻은"스킬 슬룻에 장착된 스킬과 포션,발사,무기전환,포탈 등등의 키들의 집합 아닌가?
    //  <-이거는 패드일 경우에는 그렇게 작동을하긴 하다
    //  키마,WASD 조작일경우 "전투만" 퀵슬룻에 바인딩 되는걸로 안다.
    //  그래서 스킬슬룻에 있는 스킬 + 무기사용 을 키바인딩 하고 정신력 점유를 관리하는 곳이라고 생각은 한다.(추정)
    //  그러므로 여기서 나오는 퀵슬룻의 정의가 무엇인지 다시 정의내릴 필요가 있다고 생각한다.
    //  내가아는 스킬 슬룻 : 스킬을 장착하는 곳,내가아는 퀵 슬룻: 장착되 있는 것들을 키바인딩 하는곳
}

bool UMEOSkillComponent::CanSocketSupportGem(int32 SkillSlotIndex, FName SupportGemRowName) const
{
    if (!ActiveSkillDataTable || !SupportGemDataTable || !IsValidSlotIndex(SkillSlotIndex) || SupportGemRowName.IsNone())
    {
        return false;
    }

    const FMEOSocketedSkillInstance* SlotEntry = FindSlotEntry(SkillSlotIndex);
    if (!SlotEntry || SlotEntry->ActiveSkillRowName.IsNone())
    {
        return false;
    }

    // 최대 링크 수 초과 및 동일 보조 젬 중복 장착 차단
    if (SlotEntry->LinkedSupportGemRowNames.Num() >= MaxSupportLinksPerSkill ||
        SlotEntry->LinkedSupportGemRowNames.Contains(SupportGemRowName))
        {
            return false;
        }

    const  FMEOActiveSkillTableRow* ActiveRow = ActiveSkillDataTable->FindRow<FMEOActiveSkillTableRow>(
        SlotEntry->ActiveSkillRowName, TEXT("CanSocketSupportGem")
    );
    const FMEOSupportGemTableRow* SupportRow = SupportGemDataTable->FindRow<FMEOSupportGemTableRow>(
        SupportGemRowName, TEXT("CanSocketSupportGem")
    );

    //  CanSocketSupportGem이 RowName으로 저장되있는걸 찾으라는건가? 이걸 찾는것에 무슨의미가 있고 그 데이터는 왜 CanSocketSupportGem라고 저장되있을까?

    if (!ActiveRow || !SupportRow)
    {
        return false;
    }

    //  액티브 스킬 태그 + 이미 연결된 보조 젬들이 부여한 태그 합집합 구성
    FGameplayTagContainer EffectiveSkillTags = ActiveRow->SkillTags;
    for (const FName& LinkedSupportName : SlotEntry->LinkedSupportGemRowNames)
    {
        if (const FMEOSupportGemTableRow* LinkedRow = SupportGemDataTable->FindRow<FMEOSupportGemTableRow>(
            LinkedSupportName, TEXT("CanSocketSupportGem_Linked")
        ))  
        {
            EffectiveSkillTags.AppendTags(LinkedRow->GrantedSkillTags);

        }
        //  <- 그 액티브 스킬과 보조젬이 연결이 가능한지 검사하는거 아닌가? 근데 CanSocketSupportGem_Linked 검사가 이게 끝이야?
        //  막 폭발 유탄이랑 검사를 하려면 "Grande_CanSocketSupportGem_Linked" 같이 검사해야하는거 아니야?
        //  "%s_CanSocketSupportGem_Linked" 처럼? "CanSocketSupportGem"도 같은 맥락이야.그냥 보조젬을 넣을수 있나? 만 체크를 하지
        //  누가,이 보조젬을 소켓을 넣을수 있나? 체크를 하는게 아닌것 처럼 보이는데??
    }

    // 필수 요구 태그 충족 및 제외 태그 미 보유 검증
    if (!SupportRow->RequiredSkillTags.IsEmpty() && !EffectiveSkillTags.HasAll(SupportRow->RequiredSkillTags))
    {
        return false;
    }

    if (!SupportRow->ExcludedSkillTags.IsEmpty() && EffectiveSkillTags.HasAny(SupportRow->ExcludedSkillTags))
    {
        return false;
    }
    //  EffectiveSkillTags가 보조젬의 요구치를 충족하는지,보조젬을 장착할수없는 태그 가 있는지 검사하는건가?
    //  HasAny는 EffectiveSkillTags가 SupportRow가 요구하는 태그를 가지고 있지 않다면 false -> 요구사항 미충족
    //  그리고 EffectiveSkillTags가 SupportRow가 제외하는 태그를 하나라도 가지고있으면 true -> 제외태그 보유로 장착 불가.
    //  그렇다면 EffectiveSkillTags이건 뭐지?
    //  if (const FMEOSupportGemTableRow* LinkedRow = SupportGemDataTable->FindRow<FMEOSupportGemTableRow>(LinkedSupportName, TEXT("CanSocketSupportGem_Linked")
    //  여기서 검사된거는 보조젬을 장착할수 있는 상태인지를 물어본거가?아니면 이미 장착한다는 가정하에,합집합을 구성한건가?
    //  근데 합집합을 구성하기 전에 요구 태그 충족 검사와 제외 태그 충족을 먼저 해야하는것 아닌가?
    //  이렇게 검사하는 이유가 있을까?
    //  이미 액티브 스킬에 관여되는 GrantedSkillTags를 합치고 난뒤에, "이거 되는거 맞아?" 검사하는게 이해가 잘 가진 않는다.

    return true;
}

bool UMEOSkillComponent::SocketSupportGem(int32 SkillSlotIndex, FName SupportGemRowName)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !CanSocketSupportGem(SkillSlotIndex, SupportGemRowName))
    {
        return false;
    }

    FMEOSocketedSkillInstance* SlotEntry = FindMutableSlotEntry(SkillSlotIndex);
    if (!SlotEntry)
    {
        return false;
    }

    SlotEntry->LinkedSupportGemRowNames.Add(SupportGemRowName);
    SyncMetaTriggerBindingsForSlot(SkillSlotIndex);

    OnSkillSlotUpdated.Broadcast(SkillSlotIndex);
    return true;
}

bool UMEOSkillComponent::UnsocketSupportGem(int32 SkillSlotIndex, int32 SupportSocketIndex)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !IsValidSlotIndex(SkillSlotIndex))
    {
        return false;
    }

    FMEOSocketedSkillInstance* SlotEntry = FindMutableSlotEntry(SkillSlotIndex);    //  <- 합쳤던,그니깐 변했던 변수들을 찾는건가?
    if (!SlotEntry || !SlotEntry->LinkedSupportGemRowNames.IsValidIndex(SupportSocketIndex))
    {
        return false;
    }

    SlotEntry->LinkedSupportGemRowNames.RemoveAt(SupportSocketIndex);
    SyncMetaTriggerBindingsForSlot(SkillSlotIndex);

    OnSkillSlotUpdated.Broadcast(SkillSlotIndex);
    return true;
}

bool UMEOSkillComponent::TryActivateSkill(int32 SkillSlotIndex, AActor* TargetActor, FVector TargetLocation)
{
    AActor* OwnerActor = GetOwner();
    if (!OwnerActor || !OwnerActor->HasAuthority() || !ActiveSkillDataTable || !IsValidSlotIndex(SkillSlotIndex))
    {
        return false;
    }

    const FMEOSocketedSkillInstance* SlotEntry = FindSlotEntry(SkillSlotIndex);
    if (!SlotEntry || SlotEntry->ActiveSkillRowName.IsNone())
    {
        return false;
    }

    UMEOStatComponent* StatComp = OwnerActor->FindComponentByClass<UMEOStatComponent>();
    if (!StatComp || StatComp->isDead())
    {
        return false;
    }

    const FMEOActiveSkillTableRow* ActiveRow = ActiveSkillDataTable->FindRow<FMEOActiveSkillTableRow>(
        SlotEntry->ActiveSkillRowName, TEXT("TryActivateSkill")
    );
    if (!ActiveRow)
    {
        return false;
    }

    UWorld* World = GetWorld();
    UMEOResourceSubsystem* ResourceSub = World ? World->GetSubsystem<UMEOResourceSubsystem>() : nullptr;
    UMEOTimeSubsystem* TimeSub = World ? World->GetSubsystem<UMEOTimeSubsystem>() : nullptr;
    if (!ResourceSub)
    {
        return false;
    }

    //  1.쿨타임 잔여 여부 검사
    const FName ColldownSkillId = SlotEntry->ActiveSkillRowName;
    if (TimeSub && TimeSub->IsOnCooldown(OwnerActor, ColldownSkillId))
    {
        return false;
    }

    //  2.보조 젬 배율이 반영된 최종 자원 명세 산출
    FMEOResourceCost ResourceCost;
    if (!BuildSkillResourceCost(SkillSlotIndex, ResourceCost))
    {
        return false;
    }

    //  3.정신력(Spirit) 점유형 오라/버프 스킬인 경우 On/Off 토글 처리
    if (ResourceCost.ResourceType == EMEOResource::Sprit)
    {
        const FName ReseravtionId = FName(*FString::Printf(TEXT("Slot_%d_%s"), SkillSlotIndex, *SlotEntry->ActiveSkillRowName.ToString()));
        if (ActiveSpiritAuraSlots.Contains(SkillSlotIndex)) 
        {
            ResourceSub->UnreserveSpirit(OwnerActor, ReseravtionId);
            ActiveSpiritAuraSlots.Remove(SkillSlotIndex);
            OnSpiritAuraToggled.Broadcast(SkillSlotIndex, false);
            return true;
            //  내용물 보니깐 스킬을 Off하는건데?
        }
        else
        {
            const float RequiredSpirit = ResourceSub->CalculateFinalResourceCost(ResourceCost);
            const float MaxSpirt = StatComp->GetResourcePool().MaxSpirit;
            if (!ResourceSub->ReserveSpirit(OwnerActor, ReseravtionId, RequiredSpirit, MaxSpirt))
            {
                return false;
            }
            ActiveSpiritAuraSlots.Add(SkillSlotIndex);
            OnSpiritAuraToggled.Broadcast(SkillSlotIndex, true);
            return true;
        }
    }

    //  4. 일반 액티브 스킬 자원(마나/생명력/ES) 검증 및 차감
    const FMEOResourcePool& Pool = StatComp->GetResourcePool();
    float CurrentResource = 0.0f;
    switch (ResourceCost.ResourceType)
    {
    case EMEOResource::Mana:            CurrentResource = Pool.CurrentMana;             break;
    case EMEOResource::Life:            CurrentResource = Pool.CurrentHealth;           break;
    case EMEOResource::EnergyShiel:     CurrentResource = Pool.CurrentEnergyShield;     break;
    default: break; // 디폴트 처리가 되는경우가 있을까? 있어도 마나로 처리해야하는건 아닌가?
    }

    const float BeforeResource = CurrentResource;
    if (!ResourceSub->ValidateAndConsumeCost(OwnerActor, ResourceCost, CurrentResource))
    {
        return false;
    }

    const float ConsumedAmount = BeforeResource - CurrentResource;
    if (ConsumedAmount > 0.0f)
    {
        switch (ResourceCost.ResourceType)
        {
        case EMEOResource::Mana:           StatComp->RestoreResources(0.0f, -ConsumedAmount, 0.0f); break;
        case EMEOResource::Life:           StatComp->RestoreResources(-ConsumedAmount, 0.0f, 0.0f); break;
        case EMEOResource::EnergyShiel:    StatComp->RestoreResources(0.0f, 0.0f, -ConsumedAmount); break;
        default: break; 
        }
    }

    //  5. 쿨타임 등록 및 최종 데미지 패킷 조립 후 실행 이벤트 브로드캐스트
    if (TimeSub && ActiveRow->BaseCooldown > 0.0f)
    {
        const float CooldownRecovery = FMath::Max(0.1f, 1.0f + StatComp->GetStatValueByTag(FName("Stat.CooldownRecovery"), 0.0f));
        TimeSub->StartCooldown(OwnerActor, ColldownSkillId, ActiveRow->BaseCooldown, CooldownRecovery);
    }

    FMEODamagePacket PreParedPacket;
    BuildSkillDamagePacket(SkillSlotIndex, TargetActor, PreParedPacket);

    OnSkillExecuted.Broadcast(SkillSlotIndex, SlotEntry->ActiveSkillRowName, PreParedPacket, TargetActor, TargetLocation);
    return true;
}

bool UMEOSkillComponent::ExecuteTriggeredSkill(FName ActiveSkillRowName, AActor* TargetActor, FVector TargetLocation)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || ActiveSkillRowName.IsNone())
    {
        return false;
    }

    //  장착된 퀵슬룻 중 해당 액티브 스킬이 있으면 슬룻 기반 시전, 없으면 데이터 테이블 직접 발동
    for (const FMEOSocketedSkillInstance& Entry : SocketedSkills)
    {
        if (Entry.ActiveSkillRowName == ActiveSkillRowName)
        {
            return TryActivateSkill(Entry.SkillSlotIndex, TargetActor, TargetLocation);
        }
    }

    if (!ActiveSkillDataTable)
    {
        return false;
    }

    const FMEOActiveSkillTableRow* ActiveRow = ActiveSkillDataTable->FindRow<FMEOActiveSkillTableRow>(
        ActiveSkillRowName, TEXT("ExcuteTriggeredSkil"));
    UMEOStatComponent* StatComp = GetOwner()->FindComponentByClass<UMEOStatComponent>();
    if (!ActiveRow || !StatComp || StatComp->isDead())
    {
        return false;
    }

    //  스킬 적용 구성
    FMEODamagePacket TriggeredPacket;
    TriggeredPacket.InstigatorActor = GetOwner();
    TriggeredPacket.TargerActor = TargetActor;
    TriggeredPacket.DamageTags = ActiveRow->SkillTags;
    TriggeredPacket.bCanBeEvaded = ActiveRow->bCanBeEvaded;
    TriggeredPacket.BaseDamage = ActiveRow->BaseSpellDamage;
    TriggeredPacket.AddedFlatDamage = StatComp->GetAddedFlatDamagePool();
    TriggeredPacket.ConverasionRules = ActiveRow->SkillConversionRules;
    TriggeredPacket.StatSnapShot = StatComp->GetCombatStatSnapshot();

    OnSkillExecuted.Broadcast(-1, ActiveSkillRowName, TriggeredPacket, TargetActor, TargetLocation);
    return true;
}

bool UMEOSkillComponent::BuildSkillResourceCost(int32 SkillSlotIndex, FMEOResourceCost& OutResourceCost) const
{
    if (!ActiveSkillDataTable || !IsValidSlotIndex(SkillSlotIndex))
    {
        return false;
    }

    const FMEOSocketedSkillInstance* SlotEntry = FindSlotEntry(SkillSlotIndex);
    if(!SlotEntry||SlotEntry->ActiveSkillRowName.IsNone())
    {
        return false;
    }

    const FMEOActiveSkillTableRow* ActiveRow = ActiveSkillDataTable->FindRow<FMEOActiveSkillTableRow>(
        SlotEntry->ActiveSkillRowName, TEXT("BuildSkillResouceCost"));  //  아! FindRow가 해당 데이터테이블 칸의 이름을 찾는거였지? 난 왜 이걸 까먹고잇엇지?

    if (!ActiveRow)
    {
        return false;
    }

    //  젬 레벨당 기본 소모량 5% 스케일링
    const float LevelScale = 1.0f + (FMath::Max(1, SlotEntry->SkillLevel) - 1) * 0.05f;
    float CombinedSupportMultiplier = 1.0f;

    if (SupportGemDataTable)
    {
        for (const FName& SupportName : SlotEntry->LinkedSupportGemRowNames)
        {
            if (const FMEOSupportGemTableRow* SupportRow = SupportGemDataTable->FindRow<FMEOSupportGemTableRow>(
                SupportName, TEXT("BuildSkillResourceCost_Support")))
            {
                CombinedSupportMultiplier *= FMath::Max(0.0f, SupportRow->CostMultiplier);
            }
        }
    }

    float ReductionPercent = 0.0f;
    if (const AActor* OwnerActor = GetOwner())
    {
        if (const UMEOStatComponent* StatComp =OwnerActor->FindComponentByClass<UMEOStatComponent>())
        {
            ReductionPercent = StatComp->GetStatValueByTag(FName("Stat.ResourceCostReduction"), 0.0f);
        }
    }

    OutResourceCost.ResourceType = ActiveRow->CostResourceType;
    OutResourceCost.BaseCost = ActiveRow->BaseResourceCost * LevelScale;
    OutResourceCost.SupportCostMultiplier = CombinedSupportMultiplier;
    OutResourceCost.CostReductionPercent = ReductionPercent;
    return true;

}

bool UMEOSkillComponent::BuildSkillDamagePacket(int32 SkillSlotIndex, AActor* TargetActor, FMEODamagePacket& OutDamagePacket) const
{
    if (!ActiveSkillDataTable || !IsValidSlotIndex(SkillSlotIndex))
    {
        return false;
    }

    const FMEOSocketedSkillInstance* SlotEntry = FindSlotEntry(SkillSlotIndex);
    const AActor* OwnerActor = GetOwner();
    const UMEOStatComponent* StatComp = OwnerActor ? OwnerActor->FindComponentByClass<UMEOStatComponent>() : nullptr;
    if (!SlotEntry || !StatComp)
    {
        return false;
    }

    const FMEOActiveSkillTableRow* ActiveRow = ActiveSkillDataTable->FindRow<FMEOActiveSkillTableRow>(
        SlotEntry->ActiveSkillRowName, TEXT("BuildSkillDamagePacket")
    );
    if (!ActiveRow)
    {
        return false;
    }

    //  스킬 레벨 증가시 올라가는 데미지 스케일
    const float LevelDamageScale = 1.0f + (FMath::Max(1, SlotEntry->SkillLevel) - 1) * 0.12f;

    OutDamagePacket = FMEODamagePacket();
    OutDamagePacket.InstigatorActor     = const_cast<AActor*>(OwnerActor);
    OutDamagePacket.TargerActor         = TargetActor;
    OutDamagePacket.DamageTags          = ActiveRow->SkillTags;
    OutDamagePacket.bCanBeEvaded        = ActiveRow->bCanBeEvaded;
    OutDamagePacket.ConverasionRules    = ActiveRow->SkillConversionRules;
    OutDamagePacket.StatSnapShot        = StatComp->GetCombatStatSnapshot();

    //  연결된 보조 젬들의 부여 태그까지 합산해 Attack / Spell 여부 판별
    FGameplayTagContainer EffectiveTags = ActiveRow->SkillTags;
    if (SupportGemDataTable)
    {
        for (const FName& SupportName : SlotEntry->LinkedSupportGemRowNames)
        {
            if (const FMEOSupportGemTableRow* SupportRow = SupportGemDataTable->FindRow<FMEOSupportGemTableRow>(
                SupportName, TEXT("BuildSkillDamagePacket_TagCheck")))
            {
                EffectiveTags.AppendTags(SupportRow->GrantedSkillTags);
            }
        }
    }

    const FGameplayTag AttackTag = FGameplayTag::RequestGameplayTag(FName("Skill.Attack"),false);
    bool bIsAttackSkill = AttackTag.IsValid() && EffectiveTags.HasTag(AttackTag);

    //  DefaultGameplayTags.ini에 태그가 미등록되어 있어도 Skill.Attack을 놓치지 않도록 문자열 폴백 검사 추가
    if (!bIsAttackSkill)
    {
        for (const FGameplayTag& Tag : EffectiveTags)
        {
            if (Tag.ToString().Contains(TEXT("Attack")))
            {
                bIsAttackSkill = true;
                break;
            }
        }
    }


    UMEODiceSubsystem* DiceSub = GetWorld() ? GetWorld()->GetSubsystem<UMEODiceSubsystem>() : nullptr;

    auto RollRange = [DiceSub](float MinVal, float MaxVal)->float
        {
            if (MaxVal <= MinVal) return MinVal;
            const float Alpha = DiceSub ? (DiceSub->RollDice(1, 1000, -1.0f) / 999.0f) : FMath::FRand();
            return FMath::Lerp(MinVal, MaxVal, FMath::Clamp(Alpha, 0.0f, 1.0f));
        };

    if (bIsAttackSkill)
    {
        //  [Attack 스킬 분기] 활성 무기의 로컬 계산 피해(Min~Max)를 굴린 뒤 스킬 무기 피해 계수 x 젬 레벨 배율을 곱함
        const FMEOComputedWeaponStats& WeaponStats = StatComp->GetActiveWeaponStats();
        const float WpnMult = FMath::Max(0.0f, ActiveRow->WeaponDamageMultiplier * LevelDamageScale);

        OutDamagePacket.BaseDamage.Physical     = RollRange(WeaponStats.MinDamage.Physical,  WeaponStats.MaxDamage.Physical)     * WpnMult;
        OutDamagePacket.BaseDamage.Fire         = RollRange(WeaponStats.MinDamage.Fire,      WeaponStats.MaxDamage.Fire)         * WpnMult;
        OutDamagePacket.BaseDamage.Cold         = RollRange(WeaponStats.MinDamage.Cold,      WeaponStats.MaxDamage.Cold)         * WpnMult;
        OutDamagePacket.BaseDamage.Lightning    = RollRange(WeaponStats.MinDamage.Lightning, WeaponStats.MaxDamage.Lightning)    * WpnMult;
        OutDamagePacket.BaseDamage.Chaos        = RollRange(WeaponStats.MinDamage.Chaos,     WeaponStats.MaxDamage.Chaos)        * WpnMult;

        //  장신구,장갑 등 글로벌 플랫 피해 Min~Max 범위 롤링 합산
        const FMEODamagePool AddedMin = StatComp->GetAddedFlatDamagePool();
        const FMEODamagePool AddedMax = StatComp->GetAddedFlatDamageMaxPool();
        OutDamagePacket.AddedFlatDamage.Physical    = RollRange(AddedMin.Physical, AddedMax.Physical);
        OutDamagePacket.AddedFlatDamage.Fire        = RollRange(AddedMin.Fire, AddedMax.Fire);
        OutDamagePacket.AddedFlatDamage.Cold        = RollRange(AddedMin.Cold, AddedMax.Cold);
        OutDamagePacket.AddedFlatDamage.Lightning   = RollRange(AddedMin.Lightning, AddedMax.Lightning);
        OutDamagePacket.AddedFlatDamage.Chaos       = RollRange(AddedMin.Chaos, AddedMax.Chaos);
    }
    else
    {
        //  [Spell 스킬 분기] 무기 피해를 무시하고 스킬 젬 자체 BaseSpellDamage를 레벨 스케일링하여 사용 <- 정확히는 "무도 무기"인데;;
        OutDamagePacket.BaseDamage.Physical     = ActiveRow->BaseSpellDamage.Physical   * LevelDamageScale;
        OutDamagePacket.BaseDamage.Fire         = ActiveRow->BaseSpellDamage.Fire       * LevelDamageScale;
        OutDamagePacket.BaseDamage.Cold         = ActiveRow->BaseSpellDamage.Cold       * LevelDamageScale;
        OutDamagePacket.BaseDamage.Lightning    = ActiveRow->BaseSpellDamage.Lightning  * LevelDamageScale;
        OutDamagePacket.BaseDamage.Chaos        = ActiveRow->BaseSpellDamage.Chaos      * LevelDamageScale;

        //  주문 전용 글로벌 플랫 피해(Stat.Spell.Damage.*.Flat) 합산
        OutDamagePacket.AddedFlatDamage.Physical    = StatComp->GetStatValueByTag(FName("Stat.Spell.Damage.Physical.Flat"));
        OutDamagePacket.AddedFlatDamage.Fire        = StatComp->GetStatValueByTag(FName("Stat.Spell.Damage.Fire.Flat"));
        OutDamagePacket.AddedFlatDamage.Cold        = StatComp->GetStatValueByTag(FName("Stat.Spell.Damage.Cold.Flat"));
        OutDamagePacket.AddedFlatDamage.Lightning   = StatComp->GetStatValueByTag(FName("Stat.Spell.Damage.Lightning.Flat"));
        OutDamagePacket.AddedFlatDamage.Chaos       = StatComp->GetStatValueByTag(FName("Stat.Spell.Damage.Chaos.Flat"));
    }
    

    //  연결된 모든 보조 젬의 태그, 플랫 피해, 속성 전환, 곱연산 증폭(More) 배율 누적 적용
    if (SupportGemDataTable)
    {
        for (const FName& SupportName : SlotEntry->LinkedSupportGemRowNames)
        {
            const FMEOSupportGemTableRow* SupportRow = SupportGemDataTable->FindRow<FMEOSupportGemTableRow>(
                SupportName, TEXT("BuildSkillDamagePacket_Support")
            );
            if (!SupportRow)
            {
                continue;
            }
            //  보조젬에서 받는 데미지 태그 추가
            OutDamagePacket.DamageTags.AppendTags(SupportRow->GrantedSkillTags);

            //  보조젬에서 받는 플랫 데미지 증가
            OutDamagePacket.AddedFlatDamage.Physical += SupportRow->AddedFlatDamage.Physical;
            OutDamagePacket.AddedFlatDamage.Fire += SupportRow->AddedFlatDamage.Fire;
            OutDamagePacket.AddedFlatDamage.Cold += SupportRow->AddedFlatDamage.Cold;
            OutDamagePacket.AddedFlatDamage.Lightning += SupportRow->AddedFlatDamage.Lightning;
            OutDamagePacket.AddedFlatDamage.Chaos += SupportRow->AddedFlatDamage.Chaos;

            //  보조젬에서 받는 데미지 변환 규칙 추가
            OutDamagePacket.ConverasionRules.Append(SupportRow->AddedConversionRules);

            //  보조젬에서 받는 데미지 증가 곱연산 추가?
            OutDamagePacket.StatSnapShot.MoreDamageMultiplier.Physical *= SupportRow->MoreDamageMultiplier.Physical;
            OutDamagePacket.StatSnapShot.MoreDamageMultiplier.Fire *= SupportRow->MoreDamageMultiplier.Fire;
            OutDamagePacket.StatSnapShot.MoreDamageMultiplier.Cold *= SupportRow->MoreDamageMultiplier.Cold;
            OutDamagePacket.StatSnapShot.MoreDamageMultiplier.Lightning *= SupportRow->MoreDamageMultiplier.Lightning;
            OutDamagePacket.StatSnapShot.MoreDamageMultiplier.Chaos *= SupportRow->MoreDamageMultiplier.Chaos;
        }

    }

    UE_LOG(LogTemp, Log, TEXT("[MEO Combat | 1.PacketBuild] Caster=%s | Skill=%s (%s) | BasePhys=%.1f, BaseFire=%.1f | AddedPhys=%.1f, AddedFire=%.1f | CritChance=%.1f%%, IncPhys=%.0f%%"),
        *GetNameSafe(OwnerActor),
        *SlotEntry->ActiveSkillRowName.ToString(),
        bIsAttackSkill ? TEXT("ATTACK") : TEXT("SPELL"),
        OutDamagePacket.BaseDamage.Physical,
        OutDamagePacket.BaseDamage.Fire,
        OutDamagePacket.AddedFlatDamage.Physical,
        OutDamagePacket.AddedFlatDamage.Fire,
        OutDamagePacket.StatSnapShot.CriticalStrikeChance * 100.0f,
        OutDamagePacket.StatSnapShot.IncreasedDamagePercent.Physical * 100.0f
    );


    return true;

    //  그럼 여기서 문제:
    //  아이템과 패시브 트리에서 추가되는 데미지 증가나 효과증가는 어디서 이루어 지는걸까요?
    //  지금 보이는 데미지 추가나 기능 추가는 "보조 젬"에 의한거지,아이템과 패시브트리에서 받는것 처럼은 안보이는데?
    //  장착한 아이템과 패시브트리에서 효과를 받을수 있는것인지 체크할 필요가 있다고 생각한다.
}

void UMEOSkillComponent::ExportSkillsForSave(TArray<FMEOSocketedSkillInstance>& OutSavedSkills) const
{
    OutSavedSkills = SocketedSkills;
}

void UMEOSkillComponent::RestoreSkillsFromSave(const TArray<FMEOSocketedSkillInstance>& InSavedSkills)
{
    if (!GetOwner() || !GetOwner()->HasAuthority())
    {
        return;
    }

    //  기존 바인딩 및 오라 전체 정리 후 복원
    for (int32 SlotIdx = 0; SlotIdx < MaxQuickSlots; ++SlotIdx)
    {
        ClearMetaTriggerBindingsForSlot(SlotIdx);
    }
    ActiveSpiritAuraSlots.Empty();

    SocketedSkills = InSavedSkills;

    for (const FMEOSocketedSkillInstance& Entry : SocketedSkills)
    {
        SyncMetaTriggerBindingsForSlot(Entry.SkillSlotIndex);
        OnSkillSlotUpdated.Broadcast(Entry.SkillSlotIndex);
    }

    UE_LOG(LogTemp, Warning, TEXT("[SkillRestore] In=%d | Restored=%d"),
        InSavedSkills.Num(), SocketedSkills.Num());
}

bool UMEOSkillComponent::GetSocketedSkillAtSlot(int32 SkillSlotIndex, FMEOSocketedSkillInstance& OutSkillInstance) const
{
    if (const FMEOSocketedSkillInstance* Found = FindSlotEntry(SkillSlotIndex))
    {
        OutSkillInstance = *Found;
        return true;
    }
    return false;
}

void UMEOSkillComponent::OnRep_SocketedSkills()
{
    for (const FMEOSocketedSkillInstance& Entry : SocketedSkills)
    {
        OnSkillSlotUpdated.Broadcast(Entry.SkillSlotIndex);
    }
}

void UMEOSkillComponent::OnRep_ActiveSpiritAuraSlots()
{
    for (int32 SlotIdx = 0; SlotIdx < MaxQuickSlots; ++SlotIdx)
    {
        OnSpiritAuraToggled.Broadcast(SlotIdx, ActiveSpiritAuraSlots.Contains(SlotIdx));
    }
}

FMEOSocketedSkillInstance* UMEOSkillComponent::FindMutableSlotEntry(int32 SkillSlotIndex)
{
    for (FMEOSocketedSkillInstance& Entry : SocketedSkills)
    {
        if (Entry.SkillSlotIndex == SkillSlotIndex)
        {
            return &Entry;
        }
    }
    return nullptr;
}

const FMEOSocketedSkillInstance* UMEOSkillComponent::FindSlotEntry(int32 SkillSlotIndex) const
{
    for (const FMEOSocketedSkillInstance& Entry : SocketedSkills)
    {
        if (Entry.SkillSlotIndex == SkillSlotIndex)
        {
            return &Entry;
        }
    }
    return nullptr;
}

void UMEOSkillComponent::SyncMetaTriggerBindingsForSlot(int32 SkillSlotIndex)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !SupportGemDataTable)
    {
        return;
    }

    ClearMetaTriggerBindingsForSlot(SkillSlotIndex);

    const FMEOSocketedSkillInstance* SlotEntry = FindSlotEntry(SkillSlotIndex);
    UWorld* World = GetWorld();
    UMEOTriggerSubsystem* TriggerSub = World ? World->GetSubsystem<UMEOTriggerSubsystem>() : nullptr;
    if (!SlotEntry || !TriggerSub || SlotEntry->ActiveSkillRowName.IsNone())
    {
        return;
    }

    for (const FName& SupportName : SlotEntry->LinkedSupportGemRowNames)
    {
        const FMEOSupportGemTableRow* SupportRow = SupportGemDataTable->FindRow<FMEOSupportGemTableRow>(
            SupportName, TEXT("SyncMetaTriggerBindingsForSlot")
        );
        if (!SupportRow || !SupportRow->bIsMetaTrigger || SupportRow->TriggerCondition == EMEOTriggerCondition::None)   // 이게 안되는 놈은 넘긴다는 뜻이구나,return이 아니라 
        {
            continue;
        }

        //  해당되는 스킬에는 트리거 바인딩을 등록함
        FMEOMetaTriggerBinding NewBinding;
        NewBinding.BindingId = FName(*FString::Printf(TEXT("Slot%d_%s_%s"), SkillSlotIndex, *SupportName.ToString(), *SlotEntry->ActiveSkillRowName.ToString()));
        NewBinding.TriggerCondition = SupportRow->TriggerCondition;
        NewBinding.TriggeredSkillRowName = SlotEntry->ActiveSkillRowName;
        NewBinding.TriggerChance = SupportRow->TriggerChance;
        NewBinding.InternalCooldown = SupportRow->TriggerInternalCooldown;
        NewBinding.RequiredAccumulatedValue = SupportRow->RequiredAccumulatedDamage;

        TriggerSub->RegisterTriggerBinding(GetOwner(), NewBinding);

    }
}

void UMEOSkillComponent::ClearMetaTriggerBindingsForSlot(int32 SkillSlotIndex)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !SupportGemDataTable)
    {
        return;
    }

    const FMEOSocketedSkillInstance* SlotEntry = FindSlotEntry(SkillSlotIndex);
    UWorld* World = GetWorld();
    UMEOTriggerSubsystem* TriggerSub = World ? World->GetSubsystem<UMEOTriggerSubsystem>() : nullptr;
    if (!SlotEntry || !TriggerSub)
    {
        return;
    }

    for (const FName& SupportName : SlotEntry->LinkedSupportGemRowNames)
    {
        const FName BindingId = FName(*FString::Printf(TEXT("Slot%d_%s_%s"), SkillSlotIndex, *SupportName.ToString(), *SlotEntry->ActiveSkillRowName.ToString()));
        TriggerSub->UnregisterTriggerBinding(GetOwner(), BindingId);
    }
}

void UMEOSkillComponent::HandleMetaSkillTriggered(AActor* CasterActor, FName SkillRowName, const FMEOTriggerEventContext& EventContext)
{
    if (CasterActor == GetOwner())
    {
        ExecuteTriggeredSkill(SkillRowName, EventContext.TargetActor, EventContext.EventLocation);
    }
}


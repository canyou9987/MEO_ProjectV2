// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MEOCombatTypes.generated.h"

//	5대 피해 속성 구분
UENUM(BlueprintType)
enum class EMEODamageType : uint8
{
	Physical,			//	물리
	Fire,				//	화염
	Cold,				//	냉기
	Lightning,			//	번개
	Chaos				//	카오스 (ES 관통 속성)
};

UENUM(BlueprintType)
enum class EMEOResource : uint8
{
	Life,				//	생명력 
	Mana,				//	마나
	EnergyShiel,		//	에너지 보호막  = Es
	Sprit				//	정신력 (오라,버프,소환수,영구 점유 자원)
};

//	5대 속성별 데미지 수치 컨테이너
USTRUCT(BlueprintType)
struct FMEODamagePool
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float Physical = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float Fire = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float Cold = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float Lightning = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float Chaos = 0.0f;

	//	특정 속성 수치 조회 핼퍼
	float GetByType(EMEODamageType type) const
	{
		switch (type)
		{
		case EMEODamageType::Physical:			return Physical;
		case EMEODamageType::Fire:				return Fire;
		case EMEODamageType::Cold:				return Cold;
		case EMEODamageType::Lightning:			return Lightning;
		case EMEODamageType::Chaos:				return Chaos;
		default:	return 0.0f;
		}
	}
	//	EMEODamageType 타입을 조회하면 FMEODamagePool에서 값을 조회한다?

	//	특정 속성 수치 설정 핼퍼
	void SetByType(EMEODamageType type,float Value)
	{
		switch (type)
		{
		case EMEODamageType::Physical:			Physical = Value; break;
		case EMEODamageType::Fire:				Fire = Value; break;
		case EMEODamageType::Cold:				Cold = Value; break;
		case EMEODamageType::Lightning:			Lightning = Value; break;
		case EMEODamageType::Chaos:				Chaos = Value; break;
		default:	break;
		}
	}
	//	설정할 EMEODamageType 타입을 조회하면 FMEODamagePool의 값을 Value만큼 설정한다?

	//	모든 속성 피해 합계 반환
	float GeTotal() const
	{
		return Physical + Fire + Cold + Lightning + Chaos;
	}
	//	이렇게 모든 피해를 합계해서 보내버리면,
	//  플레이어가 A몬스터에게 얼만큼의 화염피해를 줬는지를 알수가있나?아니면 번개피해를?
	//	그래야지 감전 확율과 인화성 확률과 점화 확률,동결 퍼센트를 어떻게 아는거지?
	//	그렇다고 데미지를 한번에 안입히는것도 이상한데?
	//	여기서는 걱정안해도 되는일인가? 나중에 데미지 설정할때만 보면 되나?
};

//	속성 전환 규칙 (예 : 물리 피해의 50%를 화염 피해로 전환)
USTRUCT(BlueprintType)
struct FMEODamageConversionRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conversion")
	EMEODamageType SourceType = EMEODamageType::Physical;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conversion")
	EMEODamageType TargetType = EMEODamageType::Fire;

	//	전환 비율 (0.0 ~ 1.0, 동일 소스 합산 1.0 초과시 자동 정규화)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conversion")
	float ConversionRation = 0.0f;

	//	전환 에 쓰이는 구조체, 구현된 함수 X
};

//	공격자/방어자 스텟 스냅샷 (데미지 파이프라인 입력용)
USTRUCT(BlueprintType)
struct FMEOCombatStatSnapshot
{
	GENERATED_BODY()

	//	--- 공격자 스텟 ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Offense")
	float AccuracyRating = 1000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Offense")
	float CriticalStrikeChance = 0.05f;		//	기본 5% (0.05)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Offense")
	float CriticalDamageMultiplier = 1.5f;	//	기본 150% (1.5)

	//	합연산 증가(%) 총합 (예: 120% 증가 = 1.2f)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Offense")
	FMEODamagePool IncreasedDamagePercent;

	//	곱연산 증폭(%) 누적 배율 (보조 젬 및 키스톤 노드, 기본값 1.0f)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Offense")
	FMEODamagePool MoreDamageMultiplier;

	//	원소 저항 관통력 (예: 0.15f = 15% 관통)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Offense")
	FMEODamagePool ElementalPentration;

	//	--- 방어자 스텟 ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense")
	float Armor = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense")
	float EvasionRating = 0.0f;

	//	속성별 저항력 (-1.0 ~ 0.75 , 최대 저항 상환 75%)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense")
	FMEODamagePool Resitances;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense")
	float CurrentEnergyShield = 0.0f;

	FMEOCombatStatSnapshot()
	{
		//	곱연산 초기 배율 1.0 으로 세팅
		MoreDamageMultiplier.Physical = 1.0f;
		MoreDamageMultiplier.Fire = 1.0f;
		MoreDamageMultiplier.Cold = 1.0f;
		MoreDamageMultiplier.Lightning = 1.0f;
		MoreDamageMultiplier.Chaos = 1.0f;
	}
};

//	6단계 데미지 연산 파이프라인 입출력 패킷
USTRUCT(BlueprintType)
struct FMEODamagePacket
{
	GENERATED_BODY()

	//	공격 주체 및 피격 대상 참조
	UPROPERTY(BlueprintReadWrite, Category = "Context")
	TObjectPtr<AActor> InstigatorActor = nullptr;

	UPROPERTY(BlueprintReadWrite, Category = "Context")
	TObjectPtr<AActor> TargerActor = nullptr;

	//	스킬 및 피해 성격 태그 (예: Attack, Spell, Projectile,  Area, DoT)
	UPROPERTY(EditAnywhere,BlueprintReadWrite, Category = "Context")
	FGameplayTagContainer DamageTags;

	//	주문/지속 피해 등 회피 불가능 판정 여부
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Context")
	bool bCanBeEvaded = true;

	//	[Stage 1 입력] 무기/스킬 기본 피해 + 플랫(Flat) 추가 피해
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage1")
	FMEODamagePool BaseDamage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage1")
	FMEODamagePool AddedFlatDamage;

	//	[Stage 2 입력] 속성 전환 규칙 목록
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage2")
	TArray<FMEODamageConversionRule> ConverasionRules;

	//	[Stage 3~5 입력] 공격자,방어자 전투 스텟 스냅샷
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	FMEOCombatStatSnapshot StatSnapShot;

	//	--- 파이프라인 연산 최종 출력 결과 ---
	UPROPERTY(BlueprintReadOnly, Category = "Result")
	bool bIsEvaded = false;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	bool bIsCriticalHit = false;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	FMEODamagePool MitigatedDamage;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	float FinalDamageToEnergyShield = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	float FinalDamageToLife = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	float TotalFinalDamage = 0.0f;
};

//	스킬 1회 시전 시 소모 자원 명세 구조체
USTRUCT(BlueprintType)
struct FMEOResourceCost
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resource")
	EMEOResource ResourceType = EMEOResource::Mana;

	//	스킬 젬 기본 소모량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resource")
	float BaseCost = 0.0f;

	//	연결된 보조 젬들의 소모 배율 누적곱 (예 : 1.3 * 1.2 = 1.56)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resource")
	float SupportCostMultiplier = 1.0f;

	//	패시브/장비 자원 소모 감소율 (0.0~1.0)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resource")
	float CostReductionPercent = 0.0f;
};

//	오라/버프/소환수의 정신력(Spirit) 영구 점유 항목
USTRUCT(BlueprintType)
struct FMEOSpiritReservationEntry
{
	GENERATED_BODY()

	//	점유 스킬 또는 버프의 고유 식별 키
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spirit")
	FName ReservationId = NAME_None;

	//	점유 중인 정신력 수치
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spirit")
	float ReservedAmount = 0.0f;
};

//  6대 원소,물리 상태이상 및 군중제어(CC) 구분
UENUM(BlueprintType)
enum class EMEOAilmentType : uint8
{
    None,
    Ignite,         //  점화: 화염 지속 피해 (비중첩, 최고 위력 우선)
    Poison,        //  중독: 카오스/물리 기반 중첩 지속 피해 (무한 중첩)
    Bleed,          //  출혈: 물리 기반 지속 피해(대상 이동시 추가증폭)
    Shock,          //  감전: 대상이 받는 모든 전기 피해 증폭 디버프 (비중첩)
    Freeze,         //  동결: 행동 속도 0% 고정 하드CC (동결 수치가 중첩될수록 행동 속도가 느려지고 100%가 되면 고정 하드 CC)
    Stun,           //  기절: 순간 경직 및 시전 캔슬 CC
};

//  상태이상 유발 판정 시 대상의 저항 및 시전자 의 확률 보정 입력 구조체
USTRUCT(BlueprintType)
struct FMEOAilmentEvaluationParams
{
    GENERATED_BODY()

    //  대상의 상태이상 한계치 (일반적으로 대상의 최대 생명력 기반,추가 스텟으로 늘릴수있을 예정)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ailment")
    float TargetAilmentThreshold = 1000.0f;
    
    //  패시브/장비의 상태이상 유발 확률 보너스 (0.0 ~ 1.0)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ailment")
    float AilmentChanceBonus = 0.0f;

    //  상태이상 지속시간 배율 (기본 1.0)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ailment")
    float DurationMultiplier = 1.0f;

    //  상태이상 효과(DoT 피해량 / 감전 증폭률)배율 (기본 1.0)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ailment")
    float MagnitudeMultiplier = 1.0f;

};

//  월드 내 액터에게 현재 부여되는 틱(Tick)을 들고 있는 활성 상태이상 인스턴스
USTRUCT(BlueprintType)
struct FMEOActiveAilment
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Ailment")
    EMEOAilmentType AilmentType = EMEOAilmentType::None;

    //  상태이상을 유발한 공격자 참조 (처치 귀속 및 트리거 이벤트용)
    UPROPERTY(BlueprintReadOnly, Category = "Ailment")
    TWeakObjectPtr<AActor> InstigatorActor = nullptr;

    //  상태이상 위력 (점화/중독/출혈 = 초당 피해량, 감전 = 받는 피해 증가율 예:0.20f)
    UPROPERTY(BlueprintReadOnly, Category = "Ailment")
    float Magnitude = 0.0f;

    //  남은 지속 시간 (초)
    UPROPERTY(BlueprintReadOnly, Category = "Ailment")
    float RemainingDuration = 0.0f;

    //  DoT 틱 간격 누적 타이머 (예: 0.25초마다 데미지 갱신)
    float TickAccumulator = 0.0f;
};

//  액터별 스킬 쿨타임 및 충전(Charge) 상태 엔트리
USTRUCT(BlueprintType)
struct FMEOCooldownEntry
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Cooldown")
    FName SkillId = NAME_None;

    //  남은 쿨타임 (초)
    UPROPERTY(BlueprintReadOnly, Category = "Cooldown")
    float RemainingTime = 0.0f;

    //  전체 쿨타임 기준치 (UI 쿨타임 게이지 비율 계산용)
    UPROPERTY(BlueprintReadOnly, Category = "Cooldown")
    float TotalDuration = 0.0f;
};

//  메타 젬(발동형 보조 젬) 트리거 조건 구분
UENUM(BlueprintType)
enum class EMEOTriggerCondition : uint8
{
    None,
    OnCriticalHit,          //  치명타 적중 시 발동      (Cast on Critical Strike)  
    OnKill,                 //  적 처치 시 발동          (Cast on Kill)
    OnDamageTaken,          //  누적 피해량 도달 시 발동 (Cast when Damage Taken)
    OnAilmentInflicted      //  상태이상 유발 시 발동    (Cast on Freeze/Shock/Ignite)
};

//  전투 이벤트 발생 시 트리거 서브시스템으로 전달되는 컨텍스트 패킷
USTRUCT(BlueprintType)
struct FMEOTriggerEventContext
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category = "Trigger")
    EMEOTriggerCondition Condition = EMEOTriggerCondition::None;

    //  이벤트를 발생시킨 주체 (예: 치명타를 때린 공격자, 또는 피해를 입은 피격자)
    UPROPERTY(BlueprintReadWrite, Category = "Trigger")
    TObjectPtr<AActor> SourceActor = nullptr;

    //  이벤트 대상 액터 (스킬 발동 타겟 지정용)
    UPROPERTY(BlueprintReadWrite, Category = "Trigger")
    TObjectPtr<AActor> TargetActor = nullptr;

    //  이벤트 발생 좌표 (지면 타겟팅 스킬 발동요)
    UPROPERTY(BlueprintReadWrite, Category = "Trigger")
    FVector EventLocation = FVector::ZeroVector;

    //  발생 피해량 또는 누적 에너지 수치 (OnDamageTaken 임계치 계산용)
    UPROPERTY(BlueprintReadWrite, Category = "Trigger")
    float EventValue = 0.0f;
};

//  액터에 장착된 개별 메타 젬(자동 발동 링크) 등록 정보
USTRUCT(BlueprintType)
struct FMEOMetaTriggerBinding
{
    GENERATED_BODY()

    //  고유 바인딩 식별자 (예: "Slot1_CoC_FireBall")
    UPROPERTY(EditAnywhere,BlueprintReadWrite, Category = "Trigger")
    FName BindingId = NAME_None;

    //  발동 조건
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger")
    EMEOTriggerCondition TriggerCondition = EMEOTriggerCondition::None;

    //  조건 충족 시 자동 시전할 액티브 스킬 데이터 테이블 행 이름
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger")
    FName TriggeredSkillRowName = NAME_None;

    //  발동 확률 (0.0~1.0)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger")
    float TriggerChance = 1.0f;

    //  무한 연쇄 방지용 내부 쿨타임 (Internal Cooldown, 초 단위)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger")
    float InternalCooldown = 0.15f;

    //  피해 누적형 트리거(CWDT)의 발동 요구 임계치 (0이면 즉시 발동)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger")
    float RequiredAccumulatedValue = 0.0f;

    //  현재까지 누적된 피해/에너지 수치
    float CurrentAccumulatedValue = 0.0f;

};

//  액터의 현재 생명력, 마나, 에너지 보호막(ES), 정신력(Spirit) 런타임 풀
USTRUCT(BlueprintType)
struct FMEOResourcePool
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resource")
    float CurrentHealth = 100.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resource")
    float MaxHealth = 100.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resource")
    float CurrentMana = 50.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resource")
    float MaxMana = 50.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resource")
    float CurrentEnergyShield = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resource")
    float MaxEnergyShield = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resource")
    float MaxSpirit = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resource")
    float ReservedSpirit = 0.0f;
};

//  데이터 테이블용 액티브 스킬 젬 정의 행 구조체 (DT_ActiveSkills)
USTRUCT(BlueprintType)
struct FMEOActiveSkillTableRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActiveSkill")
    FText DisplayName;

    //  스킬 분류 태그 (예: Skill.Attack, Skill.Spell, Skill.Projectile, Skil.Area, Skill.Fire, Skill.Aura)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActiveSkill")
    FGameplayTagContainer SkillTags;

    //  소모 자원 타입 (예: 스킬: Mana/Life, 오라,버프,소환수: Spirit)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActiveSkill")
    EMEOResource CostResourceType = EMEOResource::Mana;

    //  기본 자원 소모량 (Spirit 타입일 경우 영구 점유 정신력 수치)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActiveSkill")
    float BaseResourceCost = 10.0f;

    //  기본 재사용 대기시간 (초,0이면 쿨타임 없음)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActiveSkill")
    float BaseCooldown = 0.0f;

    //  기본 시전/공격 속도 배율 (예: 1.0 = 기본 속도, 0.8 = 20% 느림)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActiveSkill")
    float BaseCastSpeedMultiplier = 1.0f;

    //  회피 가능 여부 (Attack = true, Spell/DoT = false)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActiveSkill")
    bool bCanBeEvaded = true;

    //  주문(Spell) 계열 기본 속성별 피해량 (레벨 1 기준)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActiveSkill|Damage")
    FMEODamagePool BaseSpellDamage;

    //  공격 (Attack) 계열 무기 피해 계수 (예: 1.25f =  무기 피해의 125%)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActiveSkill|Damage")
    float WeaponDamageMultiplier = 1.0f;

    //  스킬 자체 속성 전환 규칠 (예: 물리 피해 50%를 화염으로 전환)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActiveSkill|Damage")
    TArray<FMEODamageConversionRule> SkillConversionRules;

    //  --- 투사체(Projectile) 및 범위 (AoE) 스폰 설정 ---
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActiveSkill|Projectile")
    TSubclassOf<AActor> ProjectileClass = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActiveSkill|Projectile")
    float ProjectileSpeed = 1800.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActiveSkill|Projectile")
    int32 BasePierceCount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActiveSkill|Projectile")
    float ExplosionRadius = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActiveSkill|Projectile")
    float ProjectileLifeSpan = 3.0f;
};

//  데이터 테이블용 보조 젬(Support Gem) 정의 행 구조체 (DT_SupportGems)
USTRUCT(BlueprintType)
struct FMEOSupportGemTableRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SupportGem")
    FText DisplayName;

    //  연결 대상 액티브 스킬이 반드시 보유해야 하는 태그 (비어있으면 모든 스킬 호환)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SupportGem|Compatibility")
    FGameplayTagContainer RequiredSkillTags;

    //  연결 대상 액티브 스킬이 보유하면 장착 불가한 제외 태그 (예: Skill.Aura 제외)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SupportGem|Compatibility")
    FGameplayTagContainer ExcludedSkillTags;

    //  자원 소모 배율 (예: 1.3f = 마나 소모 130%)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SupportGem|Cost")
    float CostMultiplier = 1.0f;

    //  연결 시 액티브 스킬에 추가 부여되는 태그 (예: 투사체화, 광역화)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SupportGem|Modifiers")
    FGameplayTagContainer GrantedSkillTags;

    //  속성별 곱연산 피해 증폭(More) 배율 (기본값 1.0f, 예: 화염 피해 25% 증폭 = 1.25f)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SupportGem|Modifiers")
    FMEODamagePool MoreDamageMultiplier;

    //  추가 플랫(Flat) 피해 보너스
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SupportGem|Modifiers")
    FMEODamagePool AddedFlatDamage;

    //  보조 젬에 의한 추가 속성 전환 규칙
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SupportGem|Modifiers")
    TArray<FMEODamageConversionRule> AddedConversionRules;

    //  --- 메타 젬(발동형 보조 젬) 전용 필드 ---
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SupportGem|MetaTrigger")
    bool bIsMetaTrigger = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SupportGem|MetaTrigger")
    EMEOTriggerCondition TriggerCondition = EMEOTriggerCondition::None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SupportGem|MetaTrigger")
    float TriggerChance = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SupportGem|MetaTrigger")
    float TriggerInternalCooldown = 0.15f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SupportGem|MetaTrigger")
    float RequiredAccumulatedDamage = 0.0f;

    FMEOSupportGemTableRow()    //  <- 구조체에도 생성자란게 있엇어???
    {
        MoreDamageMultiplier.Physical = 1.0f;
        MoreDamageMultiplier.Fire = 1.0f;
        MoreDamageMultiplier.Cold = 1.0f;
        MoreDamageMultiplier.Lightning = 1.0f;
        MoreDamageMultiplier.Chaos = 1.0f;
    }
};

//  무기 1개의 베이스 스탯 + 로컬 접사(물리 피해 %, 플랫 원소 피해 등)가 반영된 최종 스팩
USTRUCT(BlueprintType)
struct FMEOComputedWeaponStats
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    bool bHasWeapon = false;

    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    FMEODamagePool MinDamage;

    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    FMEODamagePool MaxDamage;

    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    float CriticalStrikeChance = 0.05f;

    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    float AttacksPerSecond = 1.0f;
};

//  방어구 1개의 베이스 스탯 + 로컬 접사(방어도 %,플랫 방어도 등)가 반영된 최종 방어 스팩
USTRUCT(BlueprintType)
struct FMEOComputedArmorStats
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Armor")
    float Armor = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Armor")
    float Evasion = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Armor")
    float EnergyShield = 0.0f;
};

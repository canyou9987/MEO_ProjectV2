// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MEO_ProjectV2/DataStruct/MEOItemTypes.h"
#include "MEODataTypes.generated.h"

//	UI 토글 가능
//	단축키 입력으로 열고 닫을 수 있는 모델(Model) UI 창에 대한 열거형
//	MEOPlayerController와 MEOHUD 간 순환 참조 방지를 위해 공용 해더에서 정의
UENUM(BlueprintType)
enum class EMEOUIWindowType : uint8
{
	Inventory,		//	인벤토리 및 장비창																			(단축키 : I )
	PassiveTree,	//	패시브 스킬 트리																			(단축키 : P )
	SkillMenu,		//	스킬 젬 및 보조 젬 소켓창																	(단축키 : G )
	CharacterStats, //	캐릭터 상세 스텟 창																			(단축키 : T )
	WorldMap,		//	월드맵 및 인스턴스 정보																		(단축키 : M  ) 
	//	상세정보 를 출력하는 텍스트 (창 X) (인스턴스 정보,체력,보호막,경험치 등 숫자표기 안되있는것들 숫자료 표기)  (단축키 : Alt )
	//	인스턴스 맵(월드 맵 X )을 반투명하게 화면 중앙에 뛰우고 인스턴스 정보 오른쪽 상단 미니맵 옆에 표기			(단축키 : Tab ) 
	//	기타 UI창은 추후....
    Stash           //  창고
};

//	캐릭터 장비 착용 부위 식별자 (Dual Spec 1/2 번 무기세트 포함)
UENUM(BlueprintType)
enum class EMEOEquipmentSlot : uint8
{
	None,
	MainHand1,	//	주무기 세트1
	OffHand1,	//	보조무기/방패 세트1
	MainHand2,	//	주무기 세트2 (Weapon Swap 대상)
	OffHand2,	//	보조무기/방패 세트2
	Helmet,		//	핼맷
	BodyArmor,	//	갑옷
	Gloves,		//	장갑
	Boots,		//	신발
	Amulet,		//	목걸이
	RingLeft,	//	왼쪽 반지
	RingRight,	//	오른쪽 반지
	Belt,		//	허리띠

	HealthFlask, // 생명력 플라스크
	ManaFlask,   // 마나 플라스크
	Charm1,      // 호신부 슬롯 1
	Charm2,      // 호신부 슬롯 2
	Charm3       // 호신부 슬롯 3

	// 양손무기 일겨우 MainHand1랑 OffHand1 둘다 쓴다고 표기해야하나?
	// MainHand1과 OffHand1 양쪽에 똑같은 FMEOInventoryItemInstance를 넣어두면
	// 장비 해제(Unequip)나 세이브/로드 시 아이템이 2개로 복사될 가능성이 있으므로
	// 양손무기 데이터는 오직 MainHand에 저장하고 
	// MainHand1에 장착된 아이템의 ItemBaseRow가 TwoHanded 태그를 가지고 있으면 OffHand1 장착을 차단(또는 자동 해제)하도록 처리예정
};

//	플레이어 레벨, 경험치 및 투자 가능한 패시브 포인트 데이터
USTRUCT(BlueprintType)
struct FMEOPlayerLevelData
{
	GENERATED_BODY()

	//	현재 캐릭터 레벨 (1~100)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	int32 Level = 1;

	//	현재 레벨에서 누적된 경험치
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	int64 CurrentExp = 0;

	//	공용 패시브 트리에 투자할 수 있는 미사용 포인트
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	int32 UnspentPassivePoints = 0;

	//	무기 세트(Dual Spec) 전용 분기 노드에 배분 가능한 포인트
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	int32 WeaponSetPassivePoints = 0;
};

//	런타임에 생성되어 인벤토리,장비창,바닥에 존재하는 개별 아이템 인스턴스
USTRUCT(BlueprintType)
struct FMEOInventoryItemInstance
{
	GENERATED_BODY()
	
	//	서버 권한으로 발급되는 전역 고유 식별자 (복사 버그 방지 및 트랜직션 추적용)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FGuid InstanceId;

	//	마스터 아이템 데이터 테이블(FItemBaseRow)의 행(Row) 이름
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FName ItemBaseRowName = NAME_None;

	//	아이템 레벨 (부여될 수 있는 접두/접미사 티어 상한선 결정)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	int32 ItemLevel = 1;

	//	화폐 오브(Currency) 등 중첩 가능 아이템 현재 수량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	int32 StackCount = 1;

	// 2D 격자 인벤토리 내 좌상단 기준 좌표 ((-1,-1이면 미배치 또는 장착 상태)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FIntPoint GridPosition = FIntPoint(-1, -1);

	// 바알 오브(Vaal Orb) 등에 의한 타락 여부 (true 시 추가 크래프팅 잠금)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	bool bIsCorrupted = false;

    //  현재 아이템 희귀도 등급 (일반 / 마법 / 희귀 / 고유)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
    EMEOItemRarity Rarity = EMEOItemRarity::Normal;

    //  현재 아이템에 부여된 접사(Prefix / Suffix / Implicit) 인스턴스 목록
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
    TArray<FMEOItemModifierInstance> Modifiers;

	// 유효한 아이템 인스턴스인지 검증하는 헬퍼
	bool IsValid() const { return InstanceId.IsValid() && !ItemBaseRowName.IsNone(); }
};

//	네트워크 복제용 장비 슬룻 매핑 엔트리
//	UE5 리플리케이션은 TMap 직접 복제를 지원하지 않으므로 배열로 복제한 뒤 클라이언트에서 TMap으로 재구축 예정
USTRUCT(BlueprintType)
struct FMEOEquippedItemEntry
{
	GENERATED_BODY()

	//	장비 종류 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment")
	EMEOEquipmentSlot Slot = EMEOEquipmentSlot::None;

	//	아이템 정보
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment")
	FMEOInventoryItemInstance ItemInstance;

};

//	퀵슬룻에 장착된 액티브 스킬 젬 및 연결(Link)된 보조젬 구성 데이터
USTRUCT(BlueprintType)
struct FMEOSocketedSkillInstance
{
	GENERATED_BODY()

	//	스킬 퀵슬룻 인덱스 (0 ~ 8)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skill")
	int32 SkillSlotIndex = -1;

	//	액티브 스킬 데이터 테이블의 행 이름
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skill")
	FName ActiveSkillRowName = NAME_None;

	//	스킬 젬 레벨 (기본 데미지 계수 및 마나 소모량 결정 , 스텟 요구치)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skill")
	int32 SkillLevel = 1;

	//	해당 액티브 스킬에 직렬 연결된 보조젬 (Support Gem) 목록 (뮤테이터 체인 구성용)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skill")
	TArray<FName> LinkedSupportGemRowNames;

};

//	던전/필드 인스턴스에 부여되는 전역 맵 모디파이어(Affix) 데이터
USTRUCT(BlueprintType)
struct FMEOZoneModifierData
{
	GENERATED_BODY()

	//	맵 모디파이어 식별 태그/ID (예: 몬스터 치명타 확률 증가, 플레이어 원소 저항 감소 등)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zone")
	FName ModifierId = NAME_None;

	//	모디파이어 적용 수치
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zone")
	float Magnitude = 0.0f;

};

//	USaveGame 바이너리 직렬화 및 세션 간 영속 저장을 위한 통합 세이브 구조체
USTRUCT(BlueprintType)
struct FMEOSaveGameData
{
	GENERATED_BODY()
	
	//	캐릭터 식별 이름
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SaveData")
	FString CharacterName = TEXT("WaystoneExile");

	//	레벨, 경험치 잔여 패시브 포인트
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SaveData")
	FMEOPlayerLevelData SavedLevelData;

	//	2D 격자 인벤토리 보유 아이템 전체 목록
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SaveData")
	TArray<FMEOInventoryItemInstance> SavedInventory;

	//	부위별 장착 중인 장비 슬롯맵
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SaveData")
	TMap<EMEOEquipmentSlot, FMEOInventoryItemInstance> SavedEquipment;

	//	소켓에 장착된 액티브/보조 스킬 구성 목록
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SaveData")
	TArray<FMEOSocketedSkillInstance> SavedSkills;

	//	무기 세트와 무관하게 항상 활성화되는 공용 패시브 노드 ID 목록
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SaveData")
	TArray<FName> CommonPassiveNodes;

	//	1번 무기 세트 활성화 시 적용되는 전용 패시브 노드 ID 목록 (Dual Spec)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SaveData")
	TArray<FName> WeaponSet1PassiveNodes;

	//	2번 무기 세트 활성화 시 적용되는 전용 패시브 노드 ID 목록 (Dual Spec)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SaveData")
	TArray<FName> WeaponSet2PassiveNodes;

    //  구조체 내부에 창고 저장 배열 추가
    UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "SaveSystem")
    TArray<FMEOInventoryItemInstance> SavedStashItems;

};

USTRUCT(BlueprintType)
struct FMEOItemBaseRow : public FTableRowBase
{
    GENERATED_BODY()

    //  UI 및 툴팁에 표시할 아이템 이름 (예: "철검","공성 석궁")
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase")
    FText DisplayName;

    //  아이템 분류 및 무기군 태그
    //  예: Item.Weapon.Sword, Item.Weapon.Crossbow, Item.Weapon.Mace, Item.Weapon.Quarterstaff, Item.Weapon.Wand, Item.Weapon.Staff
    //  Item.Armor.BodyArmor, Item.Accessory.Ring, Item.Currency

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase")
    FGameplayTagContainer ItemTags;

    //  착용 요구 레벨
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase")
    int32 RequiredLevel = 1;

    //  인벤토리 2D 격자 차지 크기 (예: 반지 1x1,갑옷 2x3,양손 석궁 2x4)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase")
    FIntPoint GridSize = FIntPoint(1, 1);

    //  최대 중첩 수량 (장비 = 1, 화폐 오브 = 20 등)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase")
    int32 MaxStackSize = 1;

    //  장착 가능 슬룻 (화폐/소모품은 None)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase")
    EMEOEquipmentSlot AllowedEquipSlot = EMEOEquipmentSlot::None;

    //  양손 무기 여부 (true일 경우 장착 시 해당 세트의 OffHand 자동 해제)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase")
    bool bIsTwoHanded = false;

    //  화폐 오브 아이템 여부
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase")
    bool bIsCurrency = false;

    //  화폐 오브인 경우 적용할 크래프팅 타입
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase", meta = (EditCondition = "bIsCurrency"))
    EMEOCurrencyType CurrencyType = EMEOCurrencyType::Transmutation;

    //  --- 스킬 젬 / 보조 젬 연결 정보 ---
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase|Gem")
    bool bIsSkillGem = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase|Gem")
    bool bIsSupportGem = false;

    //  DT_ActiveSkills 또는 DT_SupportGems의 행 이름 (예: "Skill_Fireball","Support_AddedFire")
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase|Gem", meta = (EditCondition = "bIsSkillGem || bIsSupportGem"))
    FName LinkedGemRowName = NAME_None;

    //  --- 무기 베이스 스탯 (장비가 무기일 때 설정) --- (생각해보니깐 이상태면 방어구에 무기 스텟 넣을수있는데...?)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase|Weapon", meta = (EditCondition = "!bIsCurrency"))
    float BasePhysicalDamageMin = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase|Weapon", meta = (EditCondition = "!bIsCurrency"))
    float BasePhysicalDamageMax = 0.0f;
    //  생각 해보니깐,이건 물리피해네? 지팡이나 셉터는 물리피해 말고도 화염피해,냉기피해 가 기본 데미지 일수 있는데?(화염 피해가 기본으로 들어가는 화염 석궁도 나쁘진 않겟네?)

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase|Weapon", meta = (EditCondition = "!bIsCurrency"))
    float BaseCritChance = 0.05f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase|Weapon", meta = (EditCondition = "!bIsCurrency"))
    float BaseAttacksPerSecond = 1.2f;

    //  --- 방어구 베이스 스탯 (장비가 방어구/방패일 때 설정) --- (생각해보니깐 이상태면 무기에 방어구 스텟 넣을수있는데...?)   //  딱히 안막아도 될지도?
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase|Armor", meta = (EditCondition = "!bIsCurrency"))
    float BaseArmor = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase|Armor", meta = (EditCondition = "!bIsCurrency"))
    float BaseEvasion = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase|Armor", meta = (EditCondition = "!bIsCurrency"))
    float BaseEnergyShield = 0.0f;
    //  아 생각해보니깐 화폐 바를때,크레프팅 할때 문제가 생기겟구나?
    //  무기에서 방어구 접사가 붙으면 안되고 방어구에 무기 접사가 붙으면 안되니깐. (안될거 없지 않나......?)

    //  아이템 베이스 자체에 고정으로 부여되는 암시적 속성 (Implicit)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase|Implicit", meta = (EditCondition = "!bIsCurrency"))
    TArray<FMEOItemModifierInstance> ImplicitModifiers;

    //  --- 경로석(Waystone) 정보    ---
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase|Waystone")
    bool bIsWaystone = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase|Waystone", meta = (EditCondition = "bIsWaystone",ClampMin = "1", ClampMax = "16"))
    int32 WaystoneTier = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemBase|Waystone", meta = (EditCondition = "bIsWaystone"))
    FName TargetMapLevelName = FName("L_CombatMap");

    bool HasItemTagPrefix(const FString& Prefix) const
    {
        for (const FGameplayTag& Tag : ItemTags)
        {
            if (Tag.ToString().StartsWith(Prefix))
            {
                return true;
            }
        }
        return false;
    }

    bool IsWeaponBase() const { return HasItemTagPrefix(TEXT("Item.Weapon")) || BasePhysicalDamageMax > 0.0f; }
    bool IsArmorBase() const { return HasItemTagPrefix(TEXT("Item.Armor")) || BaseArmor > 0.0f || BaseEvasion > 0.0f || BaseEnergyShield > 0.0f; }
    bool IsAccessoryBase() const { return HasItemTagPrefix(TEXT("Item.Accessory")); }
    bool IsCasterWeapon() const {
        return ItemTags.HasTag(FGameplayTag::RequestGameplayTag(FName("Item.Weapon.Wand"), false))
            || ItemTags.HasTag(FGameplayTag::RequestGameplayTag(FName("Item.Weapon.Staff"), false))
            || ItemTags.HasTag(FGameplayTag::RequestGameplayTag(FName("Item.Weapon.Sceptre"), false));
    }
    //  아 여기서 검사를 때려버리는구나..... 크레프팅할때 무기/방어구 접사를 가져오려고?

    //  음 근데,반지는?허리띠는?목걸이는?호신부는?포션은?지팡이나 셉터는?
    //  ㅎㅎ;;
    //  생각해보니간 캐릭터 기본 데이터 구조체도 딱히 만든 기억이 없는데?
    //  뭐 힘,민첩,지능 도 딱히 어디다가 적은 기억이....?
    //  아 그 요구치도 필요한데?,그 장착 레벨 제한과 힘이나 민첩 같은?
    //  아직 뭐가 많이 안되있긴 하네;;

    bool IsWayStoneBase() const { return bIsWaystone || HasItemTagPrefix(TEXT("Item.Waystone")); }
};

//  패시브 스킬 노드 등급 분류
UENUM(BlueprintType)
enum class EMEOPassiveNodeType : uint8
{
    ClassStart,     //  직업 시작 루트 노드 (기본 활성화,환불 불가)
    Normal,         //  일반 소형 능력치 노드
    Notable,        //  주요(Notable) 중형 노드
    Keystone,       //  키스톤(Keystone) 대형 노드 (공용 포인트로만 투자 가능)
};

//  데이터 테이블용 패시브 스킬 트리 노드 정의 행 구조체 (DT_PassiveTree)
USTRUCT(BlueprintType)
struct FMEOPassiveNodeTableRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PassiveNode")
    FText DisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PassiveNode")
    EMEOPassiveNodeType NodeType = EMEOPassiveNodeType::Normal;

    //  양방향 그래프로 연결된 인접 노드 RowName 목록
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PassiveNode")
    TArray<FName> ConnectedNodeIds;

    //  해당 노드 활성화 시 부여되는 스텟 태그 및 수치 맵 (예: "Stat.Life.Flat" : 20.0f)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PassiveNode")
    TMap<FName, float> StatModifiers;

    //  UI 캔버스 상의 노드 배치 좌표 (위젯 랜더링용)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PassiveNode")
    FVector2D GraphPosition = FVector2D::ZeroVector;

};


UENUM(BlueprintType)
enum class EMEOItemContainerType : uint8
{
    Inventory,
    Stash,
    Equipment
};

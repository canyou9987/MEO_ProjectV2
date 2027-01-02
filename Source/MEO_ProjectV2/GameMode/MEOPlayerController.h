// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOPlayerController.generated.h"

class AMEOCameraPawn;
class AMEOHUD;
class UInputMappingContext;
class UInputAction;
class AMEOMapDeviceActor;
class AMEOPlayerCharacter;

UCLASS()
class MEO_PROJECTV2_API AMEOPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:
	AMEOPlayerController();

	virtual void BeginPlay() override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	// -------------------------------------------------------------------------
	// [1. 클라이언트 액션 요청 및 입력 버퍼링 API]
	// -------------------------------------------------------------------------
	
	//	스킬 시전 요청 (RPC 스로틀링 검증 및 불가시 인풋 버퍼 저장)
	UFUNCTION(BlueprintCallable, Category = "MEO|Input")
	void RequestSkillCast(int32 SkillSlotIndex, const FVector& TargetLocation , AActor* TargetActor );

	//	구르기(회피) 요청 (커서 방향 또는 이동 방향으로 회포)
	UFUNCTION(BlueprintCallable, Category = "MEO|Input")
	void RequestDodgeRoll();

	//	바닥 아이템 루팅, 포탈 진입, 상자 열기 등 상호작용 요청
	UFUNCTION(BlueprintCallable, Category = "MEO|Input")
	void RequestInteract();

	//	주무기(1번 세트) <-> 보조무기 (2번 세트) Dual Spec 스왑 요청
	UFUNCTION(BlueprintCallable, Category = "MEO|Input")
	void RequestWeaponSwap();

	//	애니메이션 선/후딜레이 중 입력된 스킬 커맨드를 일정 시간(0.2초) 동안 버퍼를 보관
	void QueueInputBuffer(int SkillSlotIndex, const FVector& TargetLoc, AActor* TargetActor);

	// -------------------------------------------------------------------------
	// [1. 클라이언트 액션 요청 및 입력 버퍼링 API]
	// -------------------------------------------------------------------------

	//	스폰 또는 리스폰된 플레이어 캐릭터를 독립 카메라 폰에 추종 대상으로 등록
	UFUNCTION(BlueprintCallable, Category = "MEO|Camera")
	void BindCameraToCharacter(AActor* CharacterActor);

	//	현재 컨트롤러에 연결된 MEOHUD 액터를 캐스팅하여 반환합니다.
	UFUNCTION(BlueprintPure, Category = "MEO|UI")
	AMEOHUD* GetMEOHUD() const;

    //  인벤토리 아이템을 해당 아이템의 허용 장비 슬룻(또는 지정 슬룻)에 착용 요청
    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    void RequestEquipItem(FGuid ItemInstanceId, EMEOEquipmentSlot TargetSlot = EMEOEquipmentSlot::None);

    //  착용 중인 장비 슬룻 헤제 요청
    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    void RequestUnequipItem(EMEOEquipmentSlot Slot,FIntPoint TargetGridPos,FGuid TargetItemId );

    //  화폐 크래프팅 요청 함수
    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    void RequestApplyCurrency(FGuid CurrencyInstanceId, FGuid TargetItemInstanceId);

    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    void RequestSwapWeaponSet();

    //  패시브 트리 노드 투자/환불 요청 (WeaponSlotIndex: 0 = 공용,1 = 무기 세트 1,2 = 무기세트 2)
    UFUNCTION(BlueprintCallable, Category = "MEO|PassiveTree")
    void RequestAllocatePassiveNode(FName NodeId, int32 WeaponSetIndex = 0);

    UFUNCTION(BlueprintCallable, Category = "MEO|PassiveTree")
    void RequestRefundPassiveNode(FName NodeId, int32 WeaponSetIndex = 0);

    UFUNCTION(BlueprintCallable, Category = "MEO|Skill")
    void RequestSocketActiveSkill(int32 SkillSlotIndex, FName ActiveSkillRowName, int32 SkillLevel = 1);

    UFUNCTION(BlueprintCallable, Category = "MEO|Skill")
    void RequestUnsocketActiveSkill(int32 SkillSlotIndex);

    UFUNCTION(BlueprintCallable, Category = "MEO|Skill")
    void RequestSocketSupportGem(int32 SkillSlotIndex, FName SupportGemRowName);

    UFUNCTION(BlueprintCallable, Category = "MEO|Skill")
    void RequestUnsocketSupportGem(int32 SkillSlotIndex, int32 SupportSocketIndex);

    UFUNCTION(BlueprintCallable, Category = "MEO|Skill")
    void RequestSocketGemFromInventory(FGuid GemInstanceId, int32 SkillSlotIndex);

    //  SupportSocketIndex == -1 이면 액티브 젬 해제, >= 0이면 해당 보조 젬 해제
    UFUNCTION(BlueprintCallable, Category = "MEO|Skill")
    void RequestUnsocketGemToInventory(int32 SkillSlotIndex, int32 SupportSocketIndex = -1);

    //  맵 디바이스 사용 요청
    UFUNCTION(BlueprintCallable, Category = "MEO|MapDevice")
    void RequestActivateMapDevice(AMEOMapDeviceActor* MapDevice, FGuid WaystoneInstanceId);

    //  WBP_DeathScreen의 [은신처 복귀] 버튼 에서 호출
    UFUNCTION(BlueprintCallable, Category = "MEO|Death")
    void RequestReturnToHideOutAfterDeath();

    //  서버(GameMode::HandlePlayerDeath)가 클라이언트에 사망 UI 표시 지시
    UFUNCTION(Client,Reliable)
    void Client_ShowDeathScreen(int32 RemainingPortals, bool bMapFailed,bool bHasActiveCheckpoint);

    //  서버 -> 클라이언트 사망 UI 숨김
    UFUNCTION(Client, Reliable)
    void Client_HideDeathScreen();
    //  추후 UI 숨김을 담아하는 핼퍼로 만들어도 될것 같다는 생각이 든다.
    //  지금은 UI를 직접 닫고 있지만,창위치가 겹치는 애들은 자동으로 닫히도록,화면 전체를 덮는 UI가 뛰어지면 인벤토리나 스킬메뉴는 닫아주는(물론 그런 UI위에서 다시 뛰울수 있는)

    //  창고 상호작용 시 클라이언트에 창고 UI(+인벤토리) 열기 지시
    UFUNCTION(Client,Reliable)
    void Client_OpenStashUI();

    //  컨테이너 간 공용 아이템 이동 요청 (1단계 클릭 / 2단계 드래그 앤 드롭 공용)
    //  TargetGirdPos가 (-1,-1)이면 빈칸 자동 탐색
    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    void RequestMoveItemBetweenContainers(
        EMEOItemContainerType SourceContainer,
        FGuid ItemInstanceId,
        EMEOItemContainerType TargetContainer,
        FIntPoint TargetGridPos
    );
    UFUNCTION(BlueprintCallable, Category = "MEO|Inventory")
    void RequestDropItemToGround(EMEOItemContainerType SourceContainer, FGuid ItemInstanceId);

    //  WBP_DeathScreen의 [체크포인트 부활] 버튼에서 호출
    UFUNCTION(BlueprintCallable, Category = "MEO|Death")
    void RequestRespawnAtCheckpoint();

protected:
    // -------------------------------------------------------------------------
    //  [3. Enhanced Input 에셋 슬룻 (BP_MEOPlayerController에서 할당)]
    // -------------------------------------------------------------------------

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|EnhancedInput")
    TObjectPtr<UInputMappingContext> DefaultMappingContext = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|EnhancedInput")
    TObjectPtr<UInputAction> IA_Move = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|EnhancedInput")
    TObjectPtr<UInputAction> IA_Zoom = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|EnhancedInput")
    TObjectPtr<UInputAction> IA_DodgeRoll = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|EnhancedInput")
    TObjectPtr<UInputAction> IA_Interact = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|EnhancedInput")
    TObjectPtr<UInputAction> IA_WeaponSwap = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|EnhancedInput")
    TObjectPtr<UInputAction> IA_ToggleInventory = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|EnhancedInput")
    TObjectPtr<UInputAction> IA_TogglePassiveTree = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|EnhancedInput")
    TObjectPtr<UInputAction> IA_ToggleSkillMenu = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|EnhancedInput")
    TObjectPtr<UInputAction> IA_ToggleCharacterUI = nullptr;

    //  0~8번 스킬 퀵슬룻 입력 액션 배열 (인덱스 = 스킬 슬룻 번호)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|EnhancedInput|Skills")
    TArray<TObjectPtr<UInputAction>> SkillSlotInputActions;

    //  몬스터 타겟 인포 관려 함수
protected:
    //  자동 접근 후 루팅 시도 핼퍼
    void UpdatePendingInteractMove(float DeltaTime);
    void CancelPendingInteractMove();
    
    //  자동 접근 대상 액터 및 루팅 사거리 (서버 거리 검증값 이하로 설정)
    UPROPERTY()
    TWeakObjectPtr<AActor> PendingInteractTarget;

    UPROPERTY()
    float InteractApproachRange = 200.0f;

    //  상단 몬스터 타겟 프레임 우선순위 결정 (호버 -> 최근 타격 4초 -> 보스 고정)
    AActor* ResolveTargetMonsterForHUD(AActor* HoveredActor, float DeltaTime);

    //  최근 타격한 몬스터 & 남은 유지 시간
    UPROPERTY()
    TWeakObjectPtr<AActor> LastHitMonster;

    float LastHitDisplayTimer = 0.0f;

    UPROPERTY(EditDefaultsOnly,Category = "MEO|HUD")
    float LastHitDisplayDuration = 4.0f;

    //  현재 교전 중인 보스 고정 표시용
    UPROPERTY()
    TWeakObjectPtr<AActor> ActiveBossMonster;

public:
    //  플레이어가 몬스터를 타격했을 때 호출할 API (추후 데미지/피격 이벤트와 연동)
    UFUNCTION(BlueprintCallable, Category = "MEO|HUD")
    void NotifyMonsterHit(AActor* HitMonster);

protected:
	// -------------------------------------------------------------------------
	// [4. 서버 권한 검증 RPC (Client -> Server)]
	// -------------------------------------------------------------------------

	//	[RPC] 서버에 스킬 시전을 요청 (WithValidation을 통해 핵/치트 검증 수행(?))
	//	FVector_NetQuantize100을 사용하여 소수점 2까지만 네트워크로 전송해 좌표 패킷 대역폭을 절약 (?)
	UFUNCTION(Server,Reliable,WithValidation)
	void Server_RequestSkillCast(int SkillSlotIndex, FVector_NetQuantize100 TargetLocation, AActor* TargetActor);
	
	//	구르기 실행 서버 요청 (i-Frame 무적 판정 및 스태미나 차감은 서버 권한으로 처리)
	UFUNCTION(Server,Reliable,WithValidation)
	void Server_RequestDodgeRoll(FVector_NetQuantize RollDirection);

	//	월드 오브젝트 상호작용 서버 요청 (루팅 거리 및 아이템 소유권 검증)
	UFUNCTION(Server, Reliable, WithValidation)
	void Server_RequestInteract(AActor* TargetInteractable);

	//	무기 세트 스왑 서버 요청 (패시브 트리 Dual Spec 재계산 트리거)
	UFUNCTION(Server, Reliable, WithValidation)
	void Server_RequestWeaponSwap();

	//	실제 플레이어가 조종하는 전투 캐릭터 액터 참조 (CameraPawn과 분리 관리)
	UPROPERTY(Replicated,BlueprintReadOnly, Category = "MEO|Character")
	TObjectPtr<APawn> ControlledCombatCharacter = nullptr;

	//	컨트롤러가 소유(Possess)하여 시점 제어하는 쿼터뷰 전용 카메라 폰
	UPROPERTY(BlueprintReadOnly, Category = "MEO|Camera")
	TObjectPtr<AMEOCameraPawn> ControlledCameraPawn = nullptr;

    //  인벤토리 아이템을 해당 아이템의 허용 장비 슬룻(또는 지정 슬룻)에 착용 요청
    UFUNCTION(Server, Reliable, WithValidation)
    void Server_RequestEquipItem(FGuid ItemInstanceId, EMEOEquipmentSlot TargetSlot = EMEOEquipmentSlot::None);

    //  착용 중인 장비 슬룻 헤제 요청
    UFUNCTION(Server, Reliable, WithValidation)
    void Server_RequestUnequipItem(EMEOEquipmentSlot Slot, FIntPoint TargetGridPos, FGuid TargetItemId);

    UFUNCTION(Server, Reliable)
    void Server_ApplyCurrency(FGuid CurrencyInstanceId, FGuid TargetItemInstanceId);

    UFUNCTION(Server, Reliable)
    void Server_SwapWeaponSet();

    UFUNCTION(Server, Reliable,WithValidation)
    void Server_RequestAllocatePassiveNode(FName NodeId, int32 WeaponSetIndex = 0);

    UFUNCTION(Server, Reliable, WithValidation)
    void Server_RequestRefundPassiveNode(FName NodeId, int32 WeaponSetIndex = 0);

    UFUNCTION(Server,Reliable,WithValidation)
    void Server_RequestSocketActiveSkill(int32 SkillSlotIndex, FName ActiveSkillRowName, int32 SkillLevel = 1);

    UFUNCTION(Server,Reliable,WithValidation)
    void Server_RequestUnsocketActiveSkill(int32 SkillSlotIndex);

    UFUNCTION(Server,Reliable,WithValidation)
    void Server_RequestSocketSupportGem(int32 SkillSlotIndex, FName SupportGemRowName);

    UFUNCTION(Server,Reliable,WithValidation)
    void Server_RequestUnsocketSupportGem(int32 SkillSlotIndex, int32 SupportSocketIndex);

    UFUNCTION(Server,Reliable,WithValidation)
    void Server_RequestSocketGemFromInventory(FGuid GemInstanceId, int32 SkillSlotIndex);

    UFUNCTION(Server, Reliable, WithValidation)
    void Server_RequestUnsocketGemToInventory(int32 SkillSlotIndex, int32 SupportSocketIndex);

    UFUNCTION(Server, Reliable, WithValidation)
    void Server_ActivateMapDevice(AMEOMapDeviceActor* MapDevice, FGuid WaystoneInstanceId);

    UFUNCTION(Server,Reliable)
    void Server_RequestReturnToHideoutAfterDeath();

    UFUNCTION(Server, Reliable, WithValidation)
    void Server_RequestMoveItemBetweenContainers(
        EMEOItemContainerType SourceContainer,
        FGuid ItemInstanceId,
        EMEOItemContainerType TargetContainer,
        FIntPoint TargetGridPos
    );
    UFUNCTION(Server, Reliable, WithValidation)
    void Server_RequestDropItemToGround(EMEOItemContainerType SourceContainer, FGuid ItemInstanceId);

    UFUNCTION(Server, Reliable)
    void Server_RequestRespawnAtCheckpoint();

private:
	// -------------------------------------------------------------------------
	// [5. Enhanced Input 콜백,내부 입력 핸들러 및 유틸리티 함수]
	// -------------------------------------------------------------------------

    void Input_Move(const FInputActionValue& Value);
    void Input_Zoom(const FInputActionValue& Value);
    void HandleSkillSlotInput(int32 SlotIndex);
    
	// 매 프레임 인풋 버퍼 타이머를 갱신하고, 캔슬 가능 구간(Recovery) 진입 시 즉시 스킬을 발동
	void ProcessInputBuffer(float DeltaTime);

	//	마우스 휠 입력을 받아 카메라 줌(Zoom In/Out )을 조절
	void OnInputZoom(float AxisValue);

	//	마우스 커서 아래에 위치한 몬스터 또는 상호작용 액터를 레이 트레이스(Picking)함
	AActor* GetActorUnderCursor() const;

	//	마우스 커서가 가리키는 지면(World)의 3D 좌표를 반환합니다.
	bool GetMouseCursorWorldLocation(FVector& OutWorldLocation) const;

	//	UI 단축키 바인딩용 래퍼 함수들
	void RequestToggleUI(EMEOUIWindowType WindowType);
	void Input_ToggleInventory() { RequestToggleUI(EMEOUIWindowType::Inventory); }
	void Input_PassiveTree() { RequestToggleUI(EMEOUIWindowType::PassiveTree); }
	void Input_SkillMenu() { RequestToggleUI(EMEOUIWindowType::SkillMenu); }
	void Input_CharacterUI() { RequestToggleUI(EMEOUIWindowType::CharacterStats); }

	//	--- 입력 버퍼링 (Input Buffering) 관련 변수 ---
	int32 BufferedSkillSlot = -1;		// 예약된 스킬 슬롯 인덱스 (-1이면 비어있음)
	FVector BufferedTargetLocation;		//	예약된 사전 목표 좌표
	UPROPERTY()
	TObjectPtr<AActor> BufferedTargetActor = nullptr;	//	예약된 타겟 액터
	float BufferTimer = 0.0f;			//	남은 버퍼 유효시간
	const float MAX_BUFFER_TIME = 0.2;	//	최대 0.2초 전의 선입력 허용

	//	--- 네트워크 최적화 (RPC Throttling) 관련 변수 ----
	//	RPC 과도 호출(광클) 차단을 위한 타임스탬프 , 마지막으로 스킬 RPC를 서버에 전송한 월드 시간
	float LastSkillRPCExecutionTime = 0.0f;
	//	서버 보호를 위한 최소 RPC 호출 간격 (20Hz 제한 = 0.05초)
	const float MIN_RPC_INTERVAL = 0.05;

    //  Input_Move에서 실시간으로 갱신되는 현재 WASD 입력 축 값
    FVector2D CurrentMoveAxis = FVector2D::ZeroVector;

public:
	// -------------------------------------------------------------------------
	//	외부에서 엑세스 하기위한 Getter 함수
	// -------------------------------------------------------------------------
	UFUNCTION(BlueprintPure, Category = "MEO|Camera")
	AMEOCameraPawn* GetControlledCameraPawn() const { return ControlledCameraPawn;  }

    UFUNCTION(BlueprintPure, Category = "MEO|Character")
    APawn* GetControlledCombatCharacter() const { return ControlledCombatCharacter; } 
};

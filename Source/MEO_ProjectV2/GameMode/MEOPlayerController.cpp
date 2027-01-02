// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/GameMode/MEOPlayerController.h"
#include "MEO_ProjectV2/GameMode/MEOCameraPawn.h"
#include "MEO_ProjectV2/GameMode/MEOHUD.h"
#include "MEO_ProjectV2/Character/MEOPlayerCharacter.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "Components/InputComponent.h"
#include "GameFramework/Pawn.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "MEO_ProjectV2/Character/MEOCharacterBase.h"
#include "MEO_ProjectV2/Component/MEOInventoryComponent.h"
#include "MEO_ProjectV2/Component/MEOPassiveTreeComponent.h"
#include "MEO_ProjectV2/Component/MEOSkillComponent.h"
#include "MEO_ProjectV2/Character/MEOMonsterBase.h"
#include "MEO_ProjectV2/World/MEOMapDeviceActor.h"
#include "MEO_ProjectV2/SubSystem/MEOMapManagerSubsystem.h"
#include "MEO_ProjectV2/SaveGame/MEOGameInstance.h"
#include "MEO_ProjectV2/GameMode/MEOGameMode.h"
#include "MEO_ProjectV2/Interface/MEOInteractableInterface.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerState.h"
#include "Kismet/GameplayStatics.h"

AMEOPlayerController::AMEOPlayerController()
{
	//	쿼터뷰 핵앤슬레시 조작 환경을 위해 마우스 커서는 항상 화면에 표시
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
	DefaultMouseCursor = EMouseCursor::Crosshairs;

	//	입력 버퍼 타이머 및 커서 호버 감지를위해 tick은 활성화
	PrimaryActorTick.bCanEverTick = true;
}

void AMEOPlayerController::BeginPlay()
{
	Super::BeginPlay();

	//	쿼터뷰 게임플레이에 맞게 게임 입력과 UI 클릭을 동시에 허용하는 입력모드로 설정.
	if (IsLocalController())
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);	//	마우스 클릭 드래그 시에도 커서가 사라지지 않도록 고정
		SetInputMode(InputMode);

        //  2. Enhanced Input Local Player Subsystem에 기본 IMC 등록
        if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
        {
            if (DefaultMappingContext)
            {
                Subsystem->ClearAllMappings();
                Subsystem->AddMappingContext(DefaultMappingContext, 0);
            }
        }
	}
}

void AMEOPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	//	1.	선입력(Input Buffer) 타이머 갱신 및 실행 조건 검증
	ProcessInputBuffer(DeltaTime);

	//	2.	로컬 플레이어 환경에서 마우스 커서 아래의 몬스터/아이템 호버(Hover) 정보 갱신
	if (IsLocalController())
	{
        UpdatePendingInteractMove(DeltaTime);

		AActor* HoverActored = GetActorUnderCursor();
        if (AMEOHUD* MEOHUD = GetMEOHUD())
        {
            AActor* ResolvedTarget = ResolveTargetMonsterForHUD(HoverActored, DeltaTime);
            MEOHUD->SetTargetMonsterInfo(ResolvedTarget);
        }

		// TODO: [몬스터 타깃 프레임 및 바닥 아이템 하이라이트 연동 후 구현]
		// 1. HoveredActor가 AMEOMonsterBase라면 GetMEOHUD()->SetTargetMonsterInfo()를 호출해 화면 상단 HP바를 갱신합니다.
		// 2. HoveredActor가 IMEOInteractableInterface를 구현했다면 외곽선(Custom Depth Stencil) 하이라이트를 활성화합니다.	
		(void)HoverActored;

        if (IsValid(ControlledCombatCharacter))
        {
            if (const AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter))
            {
                //  사망하거나 구르기 중일 때는 구르기 방향을 유지하기 위해 커서 회전 일시 정지
                if (!PlayerChar->IsCharacterDead() && !PlayerChar->IsDodgeRolling())
                {
                    FVector CursorWorldLoc;
                    if (GetMouseCursorWorldLocation(CursorWorldLoc))
                    {
                        const FVector LookDir = (CursorWorldLoc - ControlledCombatCharacter->GetActorLocation()).GetSafeNormal2D();
                        if (!LookDir.IsNearlyZero())
                        {
                            const FRotator TargetRot = LookDir.Rotation();
                            const FRotator SmoothRot = FMath::RInterpTo(ControlledCombatCharacter->GetActorRotation(), TargetRot, DeltaTime, 20.0f);
                            ControlledCombatCharacter->SetActorRotation(SmoothRot);
                        }
                    }
                }
            }
        }

	}
}

void AMEOPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

    UEnhancedInputComponent* EnhancedInputComp = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInputComp) return;
    /*
	//	1. 카메라 줌 인/아웃 축 바인딩
	InputComponent->BindAxis("MouseWheelAxis", this, &AMEOPlayerController::OnInputZoom);

	//	2.액션 및 전투 입력 바인딩
	InputComponent->BindAction("DodgeRoll", IE_Pressed, this, &AMEOPlayerController::RequestDodgeRoll);
	InputComponent->BindAction("Interact", IE_Pressed, this, &AMEOPlayerController::RequestInteract);
	InputComponent->BindAction("WeaponSwap", IE_Pressed, this, &AMEOPlayerController::RequestWeaponSwap);

	//	3. UI 패널 토글 단축키 바인딩 (I, P, G, T, )
	InputComponent->BindAction("ToggleInventory", IE_Pressed, this, &AMEOPlayerController::Input_ToggleInventory);
	InputComponent->BindAction("TogglePassiveTree", IE_Pressed, this, &AMEOPlayerController::Input_PassiveTree);
	InputComponent->BindAction("ToggleSkillMenu", IE_Pressed, this, &AMEOPlayerController::Input_SkillMenu);
	InputComponent->BindAction("ToggleCharacterUI", IE_Pressed, this, &AMEOPlayerController::Input_CharacterUI);
    */

    //  IA와 IMC가 들어올것이므로 주석처리

	// TODO: [Enhanced Input System 전환 및 스킬 퀵슬롯 바인딩]
	// 프로젝트 확장 시 UE5 Enhanced Input(UEnhancedInputComponent)으로 마이그레이션하여 (IA와 IMC)
	// 마우스 좌/중/우클릭 및 Q, E, R, F ,C, 슬롯 입력을 RequestSkillCast(SlotIndex, ...)와 연결합니다.
	
	// (단 IA_Q,IA_W 하나씩 바인드를 걸기 보다는 TArray 반복문 + BindActionValueLambda 바인딩으로 코드상으로는 한번에 바인딩 건다)
	// (예를 좌클릭의 경우 스킬시전,상호작용,UI클릭 처럼 복합기능이 붙어있어서 우선순위를 선정해야하는 경우 예외로 따로 바인딩 걸수있다.)
	// 참고로 이동은 WASD 이다.마우스 클릭으로 이동하지 않는다.스킬시전시 버튼 누르면 마우스 커서 방향으로 대상으로 바로나간다.
	// 마우스 커서를 창 끝으로 밀어서 카메라가 이동하는 경우는 없을 예정이다.(카메라 고정) 롤,스타 X , POE2 키보드 마우스 조작 O

    //  IA 키 셋팅

    //  1. WASD 이동 & 카메라 줌
    if (IA_Move)
    {
        EnhancedInputComp->BindAction(IA_Move, ETriggerEvent::Triggered, this, &AMEOPlayerController::Input_Move);
        EnhancedInputComp->BindAction(IA_Move, ETriggerEvent::Completed, this, &AMEOPlayerController::Input_Move);
        EnhancedInputComp->BindAction(IA_Move, ETriggerEvent::Canceled, this, &AMEOPlayerController::Input_Move);
    }
    if (IA_Zoom)
    {
        EnhancedInputComp->BindAction(IA_Zoom, ETriggerEvent::Triggered, this, &AMEOPlayerController::Input_Zoom);
    }

    //  2.  전투 및 상호작용 액션
    if (IA_DodgeRoll)
    {
        EnhancedInputComp->BindAction(IA_DodgeRoll, ETriggerEvent::Started, this, &AMEOPlayerController::RequestDodgeRoll);
    }
    /*
    if (IA_Interact)
    {
        EnhancedInputComp->BindAction(IA_Interact, ETriggerEvent::Started, this, &AMEOPlayerController::RequestInteract);
    }
    */
    //  흠 상호작용 키라....흠 좌클릭으로 상호작용을 하는데,문제는 스킬 발사하는 키 마우스 클릭이 들어가서 좌클릭으로 스킬사용도 포함이거든?
    //  그리고 상호작용도 이제,NPC한테 말걸기,상호작용 오브젝트에 좌클릭하기,UI 패널조작,등등이 있을텐데,상호작용 키를 셋팅하는게 맞는지는 검토가 필요
    //  그래서 좌클릭 = RequestInteract이 아니라 LeftClickEvent안에 RequestInteract,HandleSkillSlotInput 등등으로 복합적으로 들어가야 맞지않을까? 생각.
    /*
    *   대답:
    *   POE2처럼 좌클릭 하나로
        ① 바닥 아이템/NPC/포탈 상호작용 우선 판정 -> ② 대상이 없으면 0번 슬롯 스킬 시전을 처리하려면,
        추후 IA_PrimaryClick 하나로 묶어서 GetActorUnderCursor()가 상호작용 대상일 때는 RequestInteract(), 그 외에는 HandleSkillSlotInput(0)을 호출하는 우선순위 분기 함수로 합치면 깔끔하게 해결됩니다.
        지금 테스트 단계에서는 F키(IA_Interact)와 좌클릭(SkillSlot 0)을 분리해 두는 것이 디버깅하기 훨씬 편합니다.
    */
    if (IA_WeaponSwap)
    {
        EnhancedInputComp->BindAction(IA_WeaponSwap, ETriggerEvent::Started,this, &AMEOPlayerController::RequestWeaponSwap);
    }

    //  3. UI 패널 토글 단축키
    if (IA_ToggleInventory)
    {
        EnhancedInputComp->BindAction(IA_ToggleInventory, ETriggerEvent::Started, this, &AMEOPlayerController::Input_ToggleInventory);
    }
    if (IA_TogglePassiveTree)
    {
        EnhancedInputComp->BindAction(IA_TogglePassiveTree, ETriggerEvent::Started, this, &AMEOPlayerController::Input_PassiveTree);
    }
    if (IA_ToggleSkillMenu)
    {
        EnhancedInputComp->BindAction(IA_ToggleSkillMenu, ETriggerEvent::Started, this, &AMEOPlayerController::Input_SkillMenu);
    }
    if (IA_ToggleCharacterUI)
    {
        EnhancedInputComp->BindAction(IA_ToggleCharacterUI, ETriggerEvent::Started, this, &AMEOPlayerController::Input_CharacterUI);
    }

    //  4.스킬 퀵슬룻(0~8번) 일괄 바인딩
    for (int32 SlotIdx = 0; SlotIdx < SkillSlotInputActions.Num(); ++SlotIdx)
    {
        if (UInputAction* SkillA = SkillSlotInputActions[SlotIdx])
        {
            EnhancedInputComp->BindActionValueLambda(
                SkillA,
                ETriggerEvent::Started,
                [this, SlotIdx](const FInputActionValue& /*Value*/)
                {
                    HandleSkillSlotInput(SlotIdx);
                }
            );
        }
    }

}

void AMEOPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	//	독립 카메라 아키텍쳐에 따라 컨트롤러가 AMEOCameraPawn을 소유(Possess)한 경우 참조를 캐싱한다.
	if (AMEOCameraPawn* CameraPawn = Cast<AMEOCameraPawn>(InPawn))
	{
		ControlledCameraPawn = CameraPawn;
	}
	// TODO: [GameMode 스폰 파이프라인 연동 후 구현]
	// 1. AMEOGameMode에서 스폰한 실제 전투 캐릭터(AMEOPlayerCharacter) 참조를 ControlledCombatCharacter에 등록합니다.
	// 2. BindCameraToCharacter(ControlledCombatCharacter)를 호출해 카메라가 캐릭터를 추종하도록 연결합니다.
	// 3. GetMEOHUD()->BindHUDToCharacter(...)를 호출해 체력/마나 구체 및 인벤토리 델리게이트를 UI에 바인딩합니다.
	// 어떤 정보를 UI에 넘길지는 전투 캐릭터(AMEOPlayerCharacter)에서 구현
}

void AMEOPlayerController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AMEOPlayerController, ControlledCombatCharacter);
}

void AMEOPlayerController::RequestSkillCast(int32 SkillSlotIndex, const FVector& TargetLocation,AActor* TargetActor)
{
	const float CurrentTime = GetWorld()->GetTimeSeconds();

	//	[RPC Rate Limiting / 스로틀링]
	//	단축키 광클이나 매크로로 인한 네트워크 패킷 폭증을 막기 위해 0.05초(20Hz) 이내의 연속 호출을 차단
	if (CurrentTime - LastSkillRPCExecutionTime < MIN_RPC_INTERVAL)
	{
		//	패킷 전송은 막되, 조작감이 씹히지 않도록 입력 버퍼에 커맨드를 임시 저장
		QueueInputBuffer(SkillSlotIndex,TargetLocation, TargetActor);
		return;
	}

	// TODO: [애니메이션 캔슬 윈도우(ActionWindow) 검증 연동 후 구현]
	// 1. ControlledCombatCharacter에서 UMEOAnimControlComponent를 조회합니다.
	// 2. 현재 애니메이션이 WindUp(선딜레이) 또는 Active(타격 중) 상태라 캔슬이 불가능하다면:
	//    서버에 불필요한 실패 RPC를 보내지 않고 즉시 QueueInputBuffer()에 저장한 뒤 return 합니다.
	// 3. 로컬 예측(Client-Side Prediction)을 위해 클라이언트에서 먼저 시전 몽타주를 재생할 수 있습니다.

	LastSkillRPCExecutionTime = CurrentTime;

	//	검증을 통과 했으므로 버퍼를 비우고 서버로 스킬 시전 RPC를 전송
	BufferedSkillSlot = -1;
	BufferTimer = 0.0f;

	Server_RequestSkillCast(SkillSlotIndex, TargetLocation, TargetActor);

	//	-------* 주의 *------- 
	//	RequestSkillCast는 플레이어가 캐릭터나 서버,또는 서브시스템 한테 스킬사용을 요청하는 곳이지,
	//	해당 스킬이 캐릭터 정보에 따라 사용 가능한지 검증하는 곳이 아니고,
	//	스킬 시전이 어떻게 작동하는지 구현하는 구현부가 될수도 있지만 아니며
	//	당연히 스킬 데미지 계산같은걸 하는곳이 아니라
	//	"A플레이어, 스킬[SkillSlotIndex]를 TargetLocation위치에 TargetActor를 대상으로 사용 요청 합니다!"
	//	(근데 TargetActor가 왜있지? 대부분의 스킬은 특정 대상을 노리는게 없는데....?)
}

void AMEOPlayerController::RequestDodgeRoll()
{
    /*
	FVector CurSorWorldLoc;
	FVector RollDirection = FVector::ForwardVector; //	(컨트롤러인데 앞백터의 기준이....?)

	//	마우스 커서 위치를 기준으로 캐릭터가 구를 방향 백터를 계산
	if (GetMouseCursorWorldLocation(CurSorWorldLoc) && IsValid(ControlledCombatCharacter))
	{
		RollDirection = (CurSorWorldLoc - ControlledCombatCharacter->GetActorLocation()).GetSafeNormal2D();
	}
	else if (IsValid(ControlledCombatCharacter))
	{
		//	마우스 커서를 가져오지 못했을 경우 캐릭터의 앞백터를 가져옴
		RollDirection = ControlledCombatCharacter->GetActorForwardVector().GetSafeNormal2D();
	}

	// TODO: [선딜레이(WindUp) 캔슬 불가 검증 연동]
	// 클라이언트에서 UMEOAnimControlComponent::CanCancelCurrentAction()을 먼저 체크해 
	// WindUp 구간일 경우 불필요한 RPC 호출을 사전에 방지합니다.

	Server_RequestDodgeRoll(RollDirection);
    */

    CancelPendingInteractMove();

    if (!IsValid(ControlledCombatCharacter))
    {
        return;
    }

    FVector RollDirection = ControlledCombatCharacter->GetActorForwardVector().GetSafeNormal2D();
    
    ////  1순위: WASD 이동 입력이 들어오고 있다면 해당 8방향으로 구르기
    if (!CurrentMoveAxis.IsNearlyZero())
    {
        const FRotator CameraYawRot = IsValid(ControlledCameraPawn)
            ? FRotator(0.0f, ControlledCameraPawn->GetActorRotation().Yaw, 0.0f)
            : FRotator::ZeroRotator;
    
        const FVector ForwardDir = FRotationMatrix(CameraYawRot).GetUnitAxis(EAxis::X);
        const FVector RightDir = FRotationMatrix(CameraYawRot).GetUnitAxis(EAxis::Y);
    
        RollDirection = (ForwardDir * CurrentMoveAxis.Y + RightDir * CurrentMoveAxis.X).GetSafeNormal2D();
    }
    
    //  2순위: 제자리 정지 상태라면 현재 캐릭터가 바라보는 정면 방향으로 구르기
    //  (정지 상태에서도 마우스 커서 방향 구르기를 원한다면 여기서 GetMouseCursorWorldLocation 분기를 쓰면 됩니다)
    
    Server_RequestDodgeRoll(RollDirection);

}

void AMEOPlayerController::RequestInteract()
{
	AActor* TargetActor = GetActorUnderCursor();
	if (!IsValid(TargetActor))
	{
		return;
	}

	// TODO: [상호작용 인터페이스(IMEOInteractableInterface) 검증 연동]
	 if (TargetActor->Implements<UMEOInteractableInterface>())
	 {
         if (IMEOInteractableInterface::Execute_CanInteract(TargetActor, this))
         {
             Server_RequestInteract(TargetActor);
         }
	 }
}

void AMEOPlayerController::RequestWeaponSwap()
{
	//	공격 또는 시전자 동작 중에는 무기 스왑을 제한할 수 있도록 추후 ActionWindow 체크를 추가
	Server_RequestWeaponSwap();

	// 스킬에서 직접 무기세트를 지정할경우,
	// 예를 들어 스킬 A는 I세트와 II세트에서 사용 체크,B 는 II세트에서 사용가능,C 는 I세트에서 사용가능,D는 사용가능 세트 체크 안함
	// 이렇게 세팅을하고 플레이를 할수가 있는데,과연 이걸 사용해서 구현 가능한지 의심이 든다.
	// RequestWeaponSwap()은 그냥 무기 세트 A<->B , B<->A 로 바꾸고 패시브트리 다시 계산하는건지 지켜봐야할듯 
}

void AMEOPlayerController::QueueInputBuffer(int SkillSlotIndex, const FVector& TargetLoc, AActor* TargetActor)
{
	BufferedSkillSlot = SkillSlotIndex;
	BufferedTargetLocation = TargetLoc;
	BufferedTargetActor = TargetActor;
	BufferTimer = MAX_BUFFER_TIME;	//	0.2초 동안 선입력 유지
}

void AMEOPlayerController::Server_SwapWeaponSet_Implementation()
{
    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter);
    if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead())
    {
        return;
    }

    if (UMEOInventoryComponent* InvComp = PlayerChar->FindComponentByClass<UMEOInventoryComponent>())
    {
        InvComp->SwapWeaponSet();
    }
}

void AMEOPlayerController::Server_RequestAllocatePassiveNode_Implementation(FName NodeId, int32 WeaponSetIndex)
{
    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter);
    if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead())
    {
        return;
    }

    if (UMEOPassiveTreeComponent* PassiveComp = PlayerChar->FindComponentByClass<UMEOPassiveTreeComponent>())
    {
        PassiveComp->AllocateNode(NodeId, WeaponSetIndex);
    }
}

bool AMEOPlayerController::Server_RequestAllocatePassiveNode_Validate(FName NodeId, int32 WeaponSetIndex)
{
    return !NodeId.IsNone() && WeaponSetIndex >= 0&& WeaponSetIndex<=2;
}

void AMEOPlayerController::Server_RequestRefundPassiveNode_Implementation(FName NodeId, int32 WeaponSetIndex)
{
    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter);
    if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead())
    {
        return;
    }

    if (UMEOPassiveTreeComponent* PassiveComp = PlayerChar->FindComponentByClass<UMEOPassiveTreeComponent>())
    {
        PassiveComp->RefundNode(NodeId, WeaponSetIndex);
    }
}

bool AMEOPlayerController::Server_RequestRefundPassiveNode_Validate(FName NodeId, int32 WeaponSetIndex)
{
    return !NodeId.IsNone()&&WeaponSetIndex>=0&&WeaponSetIndex<=2;
}
bool AMEOPlayerController::Server_RequestSocketActiveSkill_Validate(int32 SkillSlotIndex, FName ActiveSkillRowName, int32 SkillLevel)
{
    return SkillSlotIndex>=0&&SkillSlotIndex<=8&& !ActiveSkillRowName.IsNone()&&SkillLevel >=1;
}

void AMEOPlayerController::Server_RequestSocketActiveSkill_Implementation(int32 SkillSlotIndex, FName ActiveSkillRowName, int32 SkillLevel)
{
    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter);
    if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead()) return;

    if (UMEOSkillComponent* SkillComp = PlayerChar->FindComponentByClass<UMEOSkillComponent>())
    {
        SkillComp->SocketActiveSkill(SkillSlotIndex, ActiveSkillRowName, SkillLevel);
    }
}

bool AMEOPlayerController::Server_RequestUnsocketActiveSkill_Validate(int32 SkillSlotIndex)
{
    return SkillSlotIndex>=0&&SkillSlotIndex<=8;
}
void AMEOPlayerController::Server_RequestUnsocketActiveSkill_Implementation(int32 SkillSlotIndex)
{
    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter);
    if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead()) return;

    if (UMEOSkillComponent* SkillComp = PlayerChar->FindComponentByClass<UMEOSkillComponent>())
    {
        SkillComp->UnsocketActiveSkill(SkillSlotIndex);
    }
}

bool AMEOPlayerController::Server_RequestSocketSupportGem_Validate(int32 SkillSlotIndex, FName SupportGemRowName)
{
    return SkillSlotIndex >= 0 && SkillSlotIndex <= 8 && !SupportGemRowName.IsNone();
}

void AMEOPlayerController::Server_RequestSocketSupportGem_Implementation(int32 SkillSlotIndex, FName SupportGemRowName)
{
    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter);
    if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead()) return;

    if (UMEOSkillComponent* SkillComp = PlayerChar->FindComponentByClass<UMEOSkillComponent>())
    {
        SkillComp->SocketSupportGem(SkillSlotIndex,SupportGemRowName);
    }
}

bool AMEOPlayerController::Server_RequestUnsocketSupportGem_Validate(int32 SkillSlotIndex, int32 SupportSocketIndex)
{
    return SkillSlotIndex >= 0 && SkillSlotIndex <= 8 && SupportSocketIndex >= 0;
}

void AMEOPlayerController::Server_RequestUnsocketSupportGem_Implementation(int32 SkillSlotIndex, int32 SupportSocketIndex)
{
    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter);
    if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead()) return;

    if (UMEOSkillComponent* SkillComp = PlayerChar->FindComponentByClass<UMEOSkillComponent>())
    {
        SkillComp->UnsocketSupportGem(SkillSlotIndex, SupportSocketIndex);
    }
}
bool AMEOPlayerController::Server_RequestSocketGemFromInventory_Validate(FGuid GemInstanceId, int32 SkillSlotIndex)
{
    return GemInstanceId.IsValid() && SkillSlotIndex >= 0 && SkillSlotIndex <= 8;
}
void AMEOPlayerController::Server_RequestSocketGemFromInventory_Implementation(FGuid GemInstanceId, int32 SkillSlotIndex)
{
    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter);
    if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead()) return;

    UMEOInventoryComponent* InvComp = PlayerChar->FindComponentByClass<UMEOInventoryComponent>();
    UMEOSkillComponent* SkillComp = PlayerChar->FindComponentByClass<UMEOSkillComponent>();
    if (!InvComp || !SkillComp || !InvComp->GetItemBaseDataTable()) return;

    //  인벤토리로 부터 내가 찾는 스킬젬 아이템키 값을 찾음
    const FMEOInventoryItemInstance* FoundItem = InvComp->GetInventoryItems().FindByPredicate(
        [&GemInstanceId](const FMEOInventoryItemInstance& Entry)
        {
            return Entry.IsValid() && Entry.InstanceId == GemInstanceId;
        }
    );
    if (!FoundItem) return;

    //  해당 키값을 통해 데이터 테이블에서 내용을 찾음
    const FMEOItemBaseRow* BaseRow = InvComp->GetItemBaseDataTable()->FindRow<FMEOItemBaseRow>(
        FoundItem->ItemBaseRowName, TEXT("SocketGemFromInventory")
    );
    if (!BaseRow || BaseRow->LinkedGemRowName.IsNone())return;

    //  해당 스킬젬이 이미 스킬 슬룻에 있는지 확인(최대 장착 갯수 1개)
    bool bSocketed = false;
    if (BaseRow->bIsSkillGem)
    {
        bSocketed = SkillComp->SocketActiveSkill(SkillSlotIndex, BaseRow->LinkedGemRowName, FMath::Max(1, FoundItem->ItemLevel));
        UE_LOG(LogTemp, Warning, TEXT("[GemTest] SocketActiveSkill(%d, %s) = %s"),
            SkillSlotIndex, *BaseRow->LinkedGemRowName.ToString(), bSocketed ? TEXT("TRUE") : TEXT("FALSE"));
    }
    else if (BaseRow->bIsSupportGem) // 보조 젬(bIsSupportGem) 장착 분기
    {
        bSocketed = SkillComp->SocketSupportGem(SkillSlotIndex, BaseRow->LinkedGemRowName);
        UE_LOG(LogTemp, Warning, TEXT("[GemTest] SocketSupportGem(%d, %s) = %s"),
            SkillSlotIndex, *BaseRow->LinkedGemRowName.ToString(), bSocketed ? TEXT("TRUE") : TEXT("FALSE"));
    }

    if (bSocketed)
    {
        //  스킬젬 액티브에 없고 활성화가 준비가 되었다면,키값과 옴길때 쓸 변수를 제공?
        FMEOInventoryItemInstance Consumed;
        InvComp->ConsumeItemByInstanceId(GemInstanceId, Consumed);
    }
}

bool AMEOPlayerController::Server_RequestUnsocketGemToInventory_Validate(int32 SkillSlotIndex, int32 SupportSocketIndex)
{
    return SkillSlotIndex >= 0 && SkillSlotIndex <= 8 &&SupportSocketIndex >= -1;
}
void AMEOPlayerController::Server_RequestUnsocketGemToInventory_Implementation(int32 SkillSlotIndex, int32 SupportSocketIndex)
{
    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter);
    if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead()) return;      //  진짜 너무 많이 반복되서 사용되는데,함수로 만들어 놓을걸 그랬나?

    UMEOInventoryComponent* InvComp = PlayerChar->FindComponentByClass<UMEOInventoryComponent>();
    UMEOSkillComponent* SkillComp = PlayerChar->FindComponentByClass<UMEOSkillComponent>();
    if (!InvComp || !SkillComp || !InvComp->GetItemBaseDataTable()) return;

    FMEOSocketedSkillInstance Entry;
    if (!SkillComp->GetSocketedSkillAtSlot(SkillSlotIndex, Entry))return;

    //  빼낼 젬을 담을 그릇 준비
    FName TargetGemRowName = NAME_None;
    bool bIsActiveGem = (SupportSocketIndex == -1);
    if (bIsActiveGem)
    {
        TargetGemRowName = Entry.ActiveSkillRowName;
    }
    else if (Entry.LinkedSupportGemRowNames.IsValidIndex(SupportSocketIndex))
    {
        TargetGemRowName = Entry.LinkedSupportGemRowNames[SupportSocketIndex];
    }
    if (TargetGemRowName.IsNone())return;

    /*
    //  DT_ItemBase에서 해당 LinkedGemRowName을 가진 아이템 행 탐색
    FName ItemBaseRowName = NAME_None;
    for (const TPair<FName, uint8*>& Pair : InvComp->GetItemBaseDataTable()->GetRowMap())
    {
        if (const FMEOItemBaseRow* Row = reinterpret_cast<const FMEOItemBaseRow*>(Pair.Value))
        {
            if (Row->LinkedGemRowName == TargetGemRowName &&
                ((bIsActiveGem && Row->bIsSkillGem) || (!bIsActiveGem && Row->bIsSupportGem)))
            {
                ItemBaseRowName = Pair.Key;
                break;
            }
        }
    }
    */

    //  DT_ItemBase에서 LinkedGemRowName -> ItemBaseRowName 탐색 헬퍼
    auto FindItemBaseRowForGem = [&](FName GemRowName, bool bSearchActive) -> FName
        {
            //  인벤토리 컴포넌트가 가지고 있는 DT를 받아서 키값을 통해 반복문을 돌림
            for (const TPair<FName, uint8*>& Pair : InvComp->GetItemBaseDataTable()->GetRowMap())
            {
                //  페어의 값이 있다면?
                if (const FMEOItemBaseRow* Row = reinterpret_cast<const FMEOItemBaseRow*>(Pair.Value))
                {
                    //  찾은 보조젬이 연결된 스킬젬이 뺄려는 스킬젬과 같은지?
                    if (Row->LinkedGemRowName == GemRowName &&
                        //  활성화 중인 젬이고 해당 젬이 스킬젬인지,또는 활성화 중이지 않지만, 해당젬이 보조젬인지? 를 물어보는건가?
                        ((bSearchActive && Row->bIsSkillGem) || (!bSearchActive && Row->bIsSupportGem)))
                    {
                        return Pair.Key;
                    }
                }
            }
            //  없으면 없어.
            return NAME_None;
        };

    const FName ItemBaseRowName = FindItemBaseRowForGem(TargetGemRowName, bIsActiveGem);
    if (ItemBaseRowName.IsNone()) return;

    FMEOInventoryItemInstance ReturningGem;
    ReturningGem.InstanceId = FGuid::NewGuid();
    ReturningGem.ItemBaseRowName = ItemBaseRowName;
    ReturningGem.ItemLevel = bIsActiveGem ? Entry.SkillLevel : 1;
    ReturningGem.StackCount = 1;

    //  인벤토리에 들어갈 공간이 있을 때만 소켓 해제
    if (!InvComp->TryAddItem(ReturningGem)) return;

    if (bIsActiveGem)
    {
        //  연결된 보조 젬도 순회하며 인벤토리 반환
        for (const FName& SupportRowName : Entry.LinkedSupportGemRowNames)
        {
            const FName SupportItemBase = FindItemBaseRowForGem(SupportRowName, false);
            if (!SupportItemBase.IsNone())
            {
                FMEOInventoryItemInstance ReturningSupport;
                ReturningSupport.InstanceId = FGuid::NewGuid();
                ReturningSupport.ItemBaseRowName = SupportItemBase;
                ReturningSupport.ItemLevel = 1;
                ReturningSupport.StackCount = 1;
                InvComp->TryAddItem(ReturningSupport);
            }
        }

        //  모든 연결된 보조젬이 해제 되면 그제서야 스킬을 해제
        SkillComp->UnsocketActiveSkill(SkillSlotIndex);
    }
    else
    {
        SkillComp->UnsocketSupportGem(SkillSlotIndex,SupportSocketIndex);
    }
}


void AMEOPlayerController::Server_ActivateMapDevice_Implementation(AMEOMapDeviceActor* MapDevice, FGuid WaystoneInstanceId)
{
    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter);
    if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead())
    {
        return;
    }

    //  거리 검증
    if (FVector::Dist2D(PlayerChar->GetActorLocation(), MapDevice->GetActorLocation()) > 350.0f)
    {
        return;
    }

    //UMEOInventoryComponent* InvComp = PlayerChar->FindComponentByClass<UMEOInventoryComponent>();   //  PlayerChar->GetInventoryComponent()랑 같은거 아닌가?
    //  AMEOPlayerCharacter에 GetInventoryComponent()가 이미 있다면 그걸 호출하는 게 조금 더 깔끔하고 빠르다.
    UMEOInventoryComponent* InvComp = PlayerChar->GetInventoryComponent();
    UMEOGameInstance* GI = GetGameInstance<UMEOGameInstance>();
    if (!InvComp || !GI || !InvComp->GetItemBaseDataTable())
    {
        return;
    }

    UMEOMapManagerSubsystem* MapSub = GI->GetSubsystem<UMEOMapManagerSubsystem>();
    if (!MapSub)
    {
        return;
    }

    //  1.  인벤토리에서 경로석 인스턴스 탐색
    const FMEOInventoryItemInstance* FoundItem = InvComp->GetInventoryItems().FindByPredicate(
        [&WaystoneInstanceId](const FMEOInventoryItemInstance& Entry)
        {
            return Entry.IsValid() && Entry.InstanceId == WaystoneInstanceId;   //  인벤토리에서 찾은 아이템 아이디가 경로석 아이템 아이디인가?
        }
    );
    if (!FoundItem)
    {
        return;
    }

    const FMEOItemBaseRow* BaseRow = InvComp->GetItemBaseDataTable()->FindRow<FMEOItemBaseRow>(
        FoundItem->ItemBaseRowName, TEXT("ActivateMapDevice")
    );
    if (!BaseRow || !BaseRow->IsWayStoneBase())
    {
        return;
    }

    //  2. 모디파이어(접사) 수에 따라 포탈 수 조정 가능 (기본 6개,최소 1개)
    const int32 InitalPortals = FMath::Max(1, 6 - FMath::Max(0, FoundItem->Modifiers.Num() - 2));
    //  ?   2를 왜빼는거지?모디파이어 최대 갯수가 6개 아닌가? 그럼 최대 로 박았을때 Max(1,2)가 될려고 하는건가?
    //  ->(포탈 수 공식 6 - max(0, Modifiers.Num() - 2)는 테스트용 예시입니다. 접사가 0~2개면 6포탈, 6개면 2포탈, 7개 이상이면 1포탈로 줄어들게 해두었습니다.)
    //  라고 하네요.
    const FName TargetMap = BaseRow->TargetMapLevelName.IsNone() ? FName("L_CombatMap") : BaseRow->TargetMapLevelName;

    //  3. 이전 세션 정리 후 신규 경로석 세션 초기화
    MapSub->ResetSession();
    if (!MapSub->InitializeWaystoneSession(*FoundItem, TargetMap, BaseRow->WaystoneTier, InitalPortals))
    {
        return;
    }

    //  4. 인벤토리에서 경로석 소모
    FMEOInventoryItemInstance ConsumedWaystone;
    if (!InvComp->ConsumeItemByInstanceId(WaystoneInstanceId, ConsumedWaystone))
    {
        MapSub->ResetSession();
        return;
    }

    //  5. 장치 주변 원형 포탈 스폰
    MapDevice->SpawnCircularPortals(TargetMap, InitalPortals);

}

bool AMEOPlayerController::Server_ActivateMapDevice_Validate(AMEOMapDeviceActor* MapDevice, FGuid WaystoneInstanceId)
{
    return IsValid(MapDevice) && WaystoneInstanceId.IsValid();
}

void AMEOPlayerController::Server_RequestReturnToHideoutAfterDeath_Implementation()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    if (AMEOGameMode* MEOGM = World->GetAuthGameMode<AMEOGameMode>())
    {
        //  전투맵 스냅샷(몬스터,바닥 전리품) 및 캐릭터 데이터 저장
        MEOGM->SavePlayerProgressBeforeTravel(this);
    }

    UGameplayStatics::OpenLevel(this, FName("L_Hideout"));
}

void AMEOPlayerController::Server_RequestMoveItemBetweenContainers_Implementation(EMEOItemContainerType SourceContainer, FGuid ItemInstanceId, EMEOItemContainerType TargetContainer, FIntPoint TargetGridPos)
{
    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter);
    if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead())
    {
        return;
    }

    UMEOInventoryComponent* InvComp = PlayerChar->GetInventoryComponent();
    AMEOPlayerState* PS = GetPlayerState<AMEOPlayerState>();
    if (!InvComp || !IsValid(PS))
    {
        return;
    }

    //  1.  인벤토리 내부 이동 (드래그 앤 드롭 위치 변경용)
    if (SourceContainer == EMEOItemContainerType::Inventory &&
        TargetContainer == EMEOItemContainerType::Inventory)
    {
        if (TargetGridPos.X >= 0 && TargetGridPos.Y >= 0)
        {
            InvComp->MoveInventoryItem(ItemInstanceId, TargetGridPos);
        }
        return;
    }

    //  2. 인벤토리 -> 창고 (창고 12x12 범위 & 겹침 체크)

    constexpr int32 StashW = 12;
    constexpr int32 StashH = 12;
    //  constexpr <-이거 뭐지
    //  constexpr는 컴파일 시점에 값이 완전히 고정되는 상수라는 뜻입니다.
    //  일반 const는 실행 중에 결정되는 값도 담을 수 있지만,
    //  constexpr는 빌드할 때 아예 숫자 12로 박아버리기 때문에 런타임 비용이 없고 실수로 값이 바뀔 일도 없습니다.

    auto CanPlaceRectInStash = [&](const FIntPoint& Pos, const FIntPoint& Size, const FGuid& IgnoreId) -> bool
        {
            if (Pos.X<0 || Pos.Y<0 || Pos.X + Size.X>StashW || Pos.Y + Size.Y>StashH)
            {
                return false;
            }

            const FIntRect MoveRect(Pos, Pos + Size);
            for (const FMEOInventoryItemInstance& Other : PS->StashItemsData)
            {
                if (!Other.IsValid() || Other.InstanceId == IgnoreId)
                {
                    continue;
                }
                const FIntPoint OtherSize = InvComp->GetItemGridSize(Other.ItemBaseRowName);
                const FIntRect OtherRect(Other.GridPosition, Other.GridPosition + OtherSize);
                if (MoveRect.Intersect(OtherRect))
                {
                    return false;
                }
            }
            return true;
        };

    auto FindFirstStashPos = [&](const FIntPoint& Size, const FGuid& IgnoreId)->FIntPoint
        {
            for (int32 X = 0; X <= StashW - Size.X; ++X)
            {
                for (int32 Y = 0; Y <= StashH - Size.Y; ++Y)
                {
                    const FIntPoint Candiate(X, Y);
                    if (CanPlaceRectInStash(Candiate, Size, IgnoreId))
                    {
                        return Candiate;
                    }
                }
            }
            return FIntPoint(-1, -1);
        };

    if (SourceContainer == EMEOItemContainerType::Inventory &&
        TargetContainer == EMEOItemContainerType::Stash)
    {
        const FMEOInventoryItemInstance* FoundInv = InvComp->GetInventoryItems().FindByPredicate(
            [&ItemInstanceId](const FMEOInventoryItemInstance& Entry)
            {
                return Entry.IsValid() && Entry.InstanceId == ItemInstanceId;
            }
        );

        if (!FoundInv)
        {
            return;
        }
        const FIntPoint MoveSize = InvComp->GetItemGridSize(FoundInv->ItemBaseRowName);

        const FIntPoint FinalPos = (TargetGridPos.X < 0 || TargetGridPos.Y < 0)
            ? FindFirstStashPos(MoveSize, ItemInstanceId)
            : TargetGridPos;

        if (!CanPlaceRectInStash(FinalPos, MoveSize, ItemInstanceId))
        {
            return;
        }

        FMEOInventoryItemInstance MovingItem;
        if (!InvComp->ConsumeItemByInstanceId(ItemInstanceId, MovingItem))
        {
            return;
        }

        MovingItem.GridPosition = FinalPos;
        PS->StashItemsData.Add(MovingItem);
        PS->OnStashUpdated.Broadcast();
        PlayerChar->BackupStateToPlayerState();
        return;
    }
    //  3. 창고 -> 창고 내부 이동
    if (SourceContainer == EMEOItemContainerType::Stash &&
        TargetContainer == EMEOItemContainerType::Stash)
    {
        const int32 StashIdx = PS->StashItemsData.IndexOfByPredicate(
            [&ItemInstanceId](const FMEOInventoryItemInstance& Entry)
            {
                return Entry.IsValid() && Entry.InstanceId == ItemInstanceId;
            }
        );

        if (StashIdx == INDEX_NONE)
        {
            return;
        }
        const FIntPoint MoveSize = InvComp->GetItemGridSize(PS->StashItemsData[StashIdx].ItemBaseRowName);

        if (TargetGridPos.X < 0 || TargetGridPos.Y <0 ||
            TargetGridPos.X + MoveSize.X> StashW || TargetGridPos.Y + MoveSize.Y>StashH)
        {
            return;
        }

        const FIntRect MoveRect(TargetGridPos, TargetGridPos + MoveSize);
        for (const FMEOInventoryItemInstance& Other : PS->StashItemsData)
        {
            if (!Other.IsValid() || Other.InstanceId == ItemInstanceId)
            {
                continue;
            }
            const FIntPoint Othersize = InvComp->GetItemGridSize(Other.ItemBaseRowName);
            const FIntRect OtherRect(Other.GridPosition, Other.GridPosition + Othersize);
            if (MoveRect.Intersect(OtherRect))
            {
                return;
            }
        }

        PS->StashItemsData[StashIdx].GridPosition = TargetGridPos;
        PS->OnStashUpdated.Broadcast();
        PlayerChar->BackupStateToPlayerState();
        return;
    }

    //  4. 창고 -> 인벤토리
    if (SourceContainer == EMEOItemContainerType::Stash &&
        TargetContainer == EMEOItemContainerType::Inventory)
    {
        const int32 StashIdx = PS->StashItemsData.IndexOfByPredicate(
            [&ItemInstanceId](const FMEOInventoryItemInstance& Entry)
            {
                return Entry.IsValid() && Entry.InstanceId == ItemInstanceId;
            }
        );

        if (StashIdx == INDEX_NONE)
        {
            return;
        }

        FMEOInventoryItemInstance MovingItem = PS->StashItemsData[StashIdx];
        if (!InvComp->TryAddItem(MovingItem))
        {
            //  인벤토리 공간 부족 시 창고에 그대로 유지
            return;
        }

        //  드롭한 칸이 유효한면 해당 좌표로 즉시 이동 (못 들어가면 TryAddItem이 잡은 빈 칸 유지)
        if (TargetGridPos.X >= 0 && TargetGridPos.Y >= 0)
        {
            InvComp->MoveInventoryItem(MovingItem.InstanceId, TargetGridPos);
        }

        PS->StashItemsData.RemoveAt(StashIdx);
        PS->OnStashUpdated.Broadcast();
        PlayerChar->BackupStateToPlayerState();
        return;
    }

    //  5. 장비 슬룻 -> 창고 (인벤토리를 경유하지 않고 창고 12x12로 바로 이동)
    if (SourceContainer == EMEOItemContainerType::Equipment &&
        TargetContainer == EMEOItemContainerType::Stash)
    {
        //  장착 중인 아이템 중 ItemInstanceId에 해당하는 슬룻 탐색
        EMEOEquipmentSlot FoundSlot = EMEOEquipmentSlot::None;
        FMEOInventoryItemInstance EquippedCopy;
        for (const TPair<EMEOEquipmentSlot, FMEOInventoryItemInstance>& Pair : InvComp->GetEquippedItemsMap())
        {
            if (Pair.Value.IsValid() && Pair.Value.InstanceId == ItemInstanceId)
            {
                FoundSlot = Pair.Key;
                EquippedCopy = Pair.Value;
                break;
            }
        }

        if (FoundSlot == EMEOEquipmentSlot::None)
        {
            return;
        }
        const FIntPoint MoveSize = InvComp->GetItemGridSize(EquippedCopy.ItemBaseRowName);
        /*
        if (TargetGridPos.X < 0 || TargetGridPos.Y <0 ||
            TargetGridPos.X + MoveSize.X > StashW || TargetGridPos.Y + MoveSize.Y > StashH)
        {
            return;
        }

        const FIntRect MoveRect(TargetGridPos, TargetGridPos + MoveSize);
        for (const FMEOInventoryItemInstance& Other : PS->StashItemsData)
        {
            if (!Other.IsValid())
            {
                continue;
            }
            const FIntPoint OtherSize = InvComp->GetItemGridSize(Other.ItemBaseRowName);
            const FIntRect OtherRect(Other.GridPosition, Other.GridPosition + OtherSize);
            if (MoveRect.Intersect(OtherRect))
            {
                return;
            }
        }
        //  인벤토리 임시 해제 -> 소비 -> 창고 저장 
        if (!InvComp->UnequipItemToInventory(FoundSlot))
        {
            return;
        }

        FMEOInventoryItemInstance MovingItem;
        //  인벤토리에서 해당 아이템(MovingItem)을 제거하기위해 ConsumeItemByInstanceId를 사용
        if (!InvComp->ConsumeItemByInstanceId(ItemInstanceId, MovingItem))
        {
            return;
        }
        //  근데 이걸 소비처리로 해도 괜찮은건가? 제데로 된 Destroy함수를 만들어야하지 않을까?
        //  근데 어차피 이렇게 처리해야하는 경우가 장비품이기 때문에 괜찮은건가?어차피 장비품은 소모품이 아니기 때문에 파괴처리 당할거고?
       */

        const FIntPoint FinalPos = (TargetGridPos.X < 0 || TargetGridPos.Y < 0)
            ? FindFirstStashPos(MoveSize, ItemInstanceId)
            : TargetGridPos;

        if (!CanPlaceRectInStash(FinalPos, MoveSize, ItemInstanceId))
        {
            return;
        }

        if (!InvComp->UnequipItemToInventory(FoundSlot))
        {
            return;
        }

        FMEOInventoryItemInstance MovingItem;
        //  인벤토리에서 해당 아이템(MovingItem)을 제거하기위해 ConsumeItemByInstanceId를 사용
        if (!InvComp->ConsumeItemByInstanceId(ItemInstanceId, MovingItem))
        {
            return;
        }

        MovingItem.GridPosition = FinalPos;
        PS->StashItemsData.Add(MovingItem);
        PS->OnStashUpdated.Broadcast();
        PlayerChar->BackupStateToPlayerState();
        return;
    }

    //  6. 창고 -> 장비 슬룻 (인벤토리를 경유해 장착)
    if (SourceContainer == EMEOItemContainerType::Stash &&
        TargetContainer == EMEOItemContainerType::Equipment)
    {
        const int32 StashIdx = PS->StashItemsData.IndexOfByPredicate(
            [&ItemInstanceId](const FMEOInventoryItemInstance& Entry)
            {
                return Entry.IsValid() && Entry.InstanceId == ItemInstanceId;
            }
        );

        if (StashIdx == INDEX_NONE)
        {
            return;
        }

        const EMEOEquipmentSlot TargetSlot = static_cast<EMEOEquipmentSlot>(TargetGridPos.X);   //  이게 형변환으로 전환이 될까?
        if (TargetSlot == EMEOEquipmentSlot::None)
        {
            return;
        }

        FMEOInventoryItemInstance MovingItem = PS->StashItemsData[StashIdx];
        if (!InvComp->TryAddItem(MovingItem))
        {
            //  인벤토리에 임시 공간이 없을 경우 창고에 유지
            return;
        }

        if (!InvComp->EquipItemFromInventory(MovingItem.InstanceId, TargetSlot))
        {
            //  장착 실패(부위 불일치 등) 시 인벤토리에 넣은 아이템을 다시 회수
            FMEOInventoryItemInstance RollBackItem;
            InvComp->ConsumeItemByInstanceId(MovingItem.InstanceId, RollBackItem);
            return;
        }

        PS->StashItemsData.RemoveAt(StashIdx);
        PS->OnStashUpdated.Broadcast();
        PlayerChar->BackupStateToPlayerState();
        return;
    }
}

bool AMEOPlayerController::Server_RequestMoveItemBetweenContainers_Validate(EMEOItemContainerType SourceContainer, FGuid ItemInstanceId, EMEOItemContainerType TargetContainer, FIntPoint TargetGridPos)
{
    return ItemInstanceId.IsValid();
}

void AMEOPlayerController::Server_RequestDropItemToGround_Implementation(EMEOItemContainerType SourceContainer, FGuid ItemInstanceId)
{
    UE_LOG(LogTemp, Warning, TEXT("[DropTest] Server Drop called! Container=%d"),
        static_cast<int32>(SourceContainer));

    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter);
    if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead())
    {
        return;
    }

    UMEOInventoryComponent* InvComp = PlayerChar->GetInventoryComponent();
    AMEOPlayerState* PS = GetPlayerState<AMEOPlayerState>();
    if (!InvComp || !IsValid(PS))
    {
        return;
    }

    FMEOInventoryItemInstance DroppedItem;

    //  1. 인벤토리에서 제거
    if (SourceContainer == EMEOItemContainerType::Inventory)
    {
        if (!InvComp->ConsumeItemByInstanceId(ItemInstanceId, DroppedItem))
        {
            return;
        }
    }
    //  2. 창고에서 제거
    else if (SourceContainer == EMEOItemContainerType::Stash)
    {
        const int32 StashIdx = PS->StashItemsData.IndexOfByPredicate(
            [&ItemInstanceId](const FMEOInventoryItemInstance& Entry)
            {
                return Entry.IsValid() && Entry.InstanceId == ItemInstanceId;
            }
        );

        if (StashIdx == INDEX_NONE)
        {
            return;
        }

        DroppedItem = PS->StashItemsData[StashIdx];
        PS->StashItemsData.RemoveAt(StashIdx);
        PS->OnStashUpdated.Broadcast();
    }
    //  2-1. 장비 슬룻에서 제거
    else if (SourceContainer == EMEOItemContainerType::Equipment)
    {
        EMEOEquipmentSlot FoundSlot = EMEOEquipmentSlot::None;
        for (const TPair<EMEOEquipmentSlot, FMEOInventoryItemInstance>& Pair : InvComp->GetEquippedItemsMap())
        {
            if (Pair.Value.IsValid() && Pair.Value.InstanceId == ItemInstanceId)
            {
                FoundSlot = Pair.Key;
                break;
            }
        }
        if (FoundSlot == EMEOEquipmentSlot::None)
        {
            return;
        }

        //  기존 5번(장비 -> 창고)과 동일한 안전 경로 사용 (인벤토리 경유 해제 -> 소비)
        if (!InvComp->UnequipItemToInventory(FoundSlot))
        {
            return;
        }

        if (!InvComp->ConsumeItemByInstanceId(ItemInstanceId, DroppedItem))
        {
            return;
        }
    }
    else
    {
        return;
    }

    // 3. 비전투맵(은신처)에서는 바닥 스폰 대신 파괴, 전투맵에서만 전리품 스폰
    const FString CurrentMapName = UGameplayStatics::GetCurrentLevelName(this, true);
    const bool bIsHideOut = CurrentMapName.Equals(TEXT("L_Hideout"), ESearchCase::IgnoreCase);

    if (!bIsHideOut)
    {
        if (AMEOGameMode* MEOGM = GetWorld()->GetAuthGameMode<AMEOGameMode>())
        {
            const FVector DropLoc = PlayerChar->GetActorLocation() + (PlayerChar->GetActorForwardVector() * 120.0f);
            MEOGM->SpawnLootItemsAtLocation(DropLoc, { DroppedItem });
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("[DropTest] Non-combat map (%s): Item %s destroyed."),
            *CurrentMapName, *DroppedItem.ItemBaseRowName.ToString());
    }
    PlayerChar->BackupStateToPlayerState();
}

bool AMEOPlayerController::Server_RequestDropItemToGround_Validate(EMEOItemContainerType SourceContainer, FGuid ItemInstanceId)
{
    return ItemInstanceId.IsValid() &&
        (SourceContainer == EMEOItemContainerType::Inventory ||
            SourceContainer == EMEOItemContainerType::Stash ||
            SourceContainer == EMEOItemContainerType::Equipment);
}

void AMEOPlayerController::Server_RequestRespawnAtCheckpoint_Implementation()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    if (AMEOGameMode* MEOGM = World->GetAuthGameMode<AMEOGameMode>())
    {
        MEOGM->RespawnPlayer(this);
        Client_HideDeathScreen();
    }
}

void AMEOPlayerController::Input_Move(const FInputActionValue& Value)
{
    // Input_Move() 안에서 CurrentMoveAxis가 입력되면 즉시 취소
    CurrentMoveAxis = Value.Get<FVector2D>();
    if (!CurrentMoveAxis.IsNearlyZero() && PendingInteractTarget.IsValid())
    {
        CancelPendingInteractMove();
        //  현재 잡으러 가는중인지를 체크하는 플래그를 박아서
        //  인터렉션 중이 아니면 그냥 통과하게 만들어도 될거같은데? <- PendingInteractTarget.IsValid() 추가로 해당 역활을 함.
    }

    // 지역 변수(const FVector2D MoveAxis) 대신 멤버 변수 CurrentMoveAxis에 저장해야 RequestDodgeRoll()에서 읽을 수 있음!
    if (CurrentMoveAxis.IsNearlyZero() || !IsValid(ControlledCombatCharacter))
    {
        return;
    }

    //  구르기 중에는 방향 입력 덮어쓰기 방지
    if (const AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter))
    {
        if (PlayerChar->IsCharacterDead() || PlayerChar->IsDodgeRolling())
        {
            return;
        }
    }

    // 카메라의 수평(Yaw) 방향을 기준으로 WASD 이동 벡터 산출
    const FRotator CameraYawRot = IsValid(ControlledCameraPawn)
        ? FRotator(0.0f, ControlledCameraPawn->GetActorRotation().Yaw, 0.0f)
        : FRotator::ZeroRotator;

    const FVector ForwardDir = FRotationMatrix(CameraYawRot).GetUnitAxis(EAxis::X);
    const FVector RightDir = FRotationMatrix(CameraYawRot).GetUnitAxis(EAxis::Y);

    ControlledCombatCharacter->AddMovementInput(ForwardDir, CurrentMoveAxis.Y);
    ControlledCombatCharacter->AddMovementInput(RightDir, CurrentMoveAxis.X);
}

void AMEOPlayerController::Input_Zoom(const FInputActionValue& Value)
{
    OnInputZoom(Value.Get<float>());
}

void AMEOPlayerController::HandleSkillSlotInput(int32 SlotIndex)
{
    AActor* HoveredActor = GetActorUnderCursor();

    const bool bIsInteractable = IsValid(HoveredActor)
        && HoveredActor->Implements<UMEOInteractableInterface>()
        && IMEOInteractableInterface::Execute_CanInteract(HoveredActor, this);

    //  LMB(0번 슬롯)는 상호작용 대상 우선 판정 (인터페이스로 조건 확인)
    if (SlotIndex == 0 && bIsInteractable)
    {
        //UE_LOG(LogTemp, Warning, TEXT("[Click] Hovered=%s | IsInteractable=%d"),
        //    HoveredActor ? *HoveredActor->GetName() : TEXT("NULL"),
        //    bIsInteractable ? 1 : 0);

        if (IsValid(ControlledCombatCharacter))
        {
            const float ApproachRange = FMath::Min(InteractApproachRange, IMEOInteractableInterface::Execute_GetInteractRange(HoveredActor));

            const float Dist2D = FVector::Dist2D(
                ControlledCombatCharacter->GetActorLocation(),
                HoveredActor->GetActorLocation()
            );

            if (Dist2D <= ApproachRange)
            {
                CancelPendingInteractMove();
                RequestInteract();
            }
            else
            {
                PendingInteractTarget = HoveredActor;
            }
        }
        return;
    }

    //  다른 스킬을 누르면 진행 중이던 자동 접근 취소
    CancelPendingInteractMove();

    FVector CursorWorldLoc = FVector::ZeroVector;
    if (!GetMouseCursorWorldLocation(CursorWorldLoc) && IsValid(ControlledCombatCharacter))
    {
        CursorWorldLoc = ControlledCombatCharacter->GetActorLocation() + (ControlledCombatCharacter->GetActorForwardVector() * 500.0f);
    }

    //  바닥(Floor)이나 배경 메시는 타겟 액터에서 제외하고 전투 캐릭터만 타겟으로 전달
    AActor* CombatTarget = Cast<AMEOCharacterBase>(HoveredActor);

    // HoveredActor -> CombatTarget 으로 변경!
    RequestSkillCast(SlotIndex, CursorWorldLoc, CombatTarget);
}

void AMEOPlayerController::ProcessInputBuffer(float DeltaTime)
{
	if (BufferTimer <= 0.0f || BufferedSkillSlot < 0)
	{
		return;
	}

	BufferTimer -= DeltaTime;

	//	버퍼 유효 시간(0.2초)이 만료되면 예약된 입력을 폐기
	if (BufferTimer <= 0.0f)
	{
		BufferedSkillSlot = -1;
		BufferedTargetActor = nullptr;
		return;
	}

	// TODO: [애니메이션 Recovery 구간 진입 감지 후 자동 발동 구현]
	// 1. ControlledCombatCharacter의 UMEOAnimControlComponent::GetCurrentActionWindow()를 확인합니다.
	// 2. 상태가 Idle 또는 Recovery(후딜레이 캔슬 허용 구간)로 전환되는 즉시:
	//    int32 SlotToCast = BufferedSkillSlot;
	//    BufferedSkillSlot = -1; // 무한 재귀 호출 방지를 위해 먼저 초기화
	//    RequestSkillCast(SlotToCast, BufferedTargetLocation, BufferedTargetActor);

}

// =============================================================================
// [Server RPC Implementations & Validations]
// =============================================================================

bool AMEOPlayerController::Server_RequestWeaponSwap_Validate()
{
	return true;
}

void AMEOPlayerController::Server_RequestWeaponSwap_Implementation()
{
    if (AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter))
    {
        PlayerChar->ExecuteWeaponSwap();
    }

	// TODO: [Dual Spec 무기 스왑 연동]
	// ControlledCombatCharacter의 Server_SwapWeaponSet()을 호출하여 1번/2번 무기 세트를 교체하고,
	// UMEOPassiveTreeComponent::OnWeaponSetSwapped()를 트리거해 패시브 스탯을 원자적으로 재계산합니다.

	// 고려 해봐야 할것이 패시브 스텟을 정말로 재계산을 할것인가?
	// 아니면 계산은 패시브 스텟이 바뀔때만 계산하고 저장해놓은 다음에 계산값만 바꿔서 쓸것인가.
	// 여기서 재계산의 범위가 너무 넓은 느낌이 든다.
	// 패시브 스텟이 스킬DPS,원소저항치,회피 와 방어력 등등의 여러가지 스텟을 복합적으로 가지고 있는 건데
	// 그럼 무기세트가 바뀔때마다 스킬DPS,회피,원소 저항치를 각각 재계산 때린다는건가?
	// 아니면 해당 연산식에는 패시브 스텟 변수가 존재하여 그 변수값만 교체하는건가?
	// 그래서 '원자적으로 재계산'이라는 말을 쓴건가? 패시브 스텟값을 받아오는 변수(float PassiveStat)가 존재해서 교체만 하는게 맞는건가?
}

bool AMEOPlayerController::Server_RequestInteract_Validate(AActor* TargetInteractable)
{
	//	대상 액터가 유효하지 않으면 요청을 기각
	return IsValid(TargetInteractable);
}

void AMEOPlayerController::Server_RequestInteract_Implementation(AActor* TargetInteractable)
{
	// TODO: [거리 검증 및 상호작용 실행]
	// 1. 서버 기준으로 ControlledCombatCharacter와 TargetInteractable 간의 거리가 허용 범위(예: 250.0f) 이내인지 검증합니다.
	// 2. IMEOInteractableInterface::Execute_ExecuteInteraction(TargetInteractable, ControlledCombatCharacter)를 실행해
	//    바닥 아이템을 인벤토리(UMEOInventoryComponent)에 추가하거나 던전 포탈을 작동시킵니다.

	//	상호작용이 실행하더라도 다른키가 눌리면 취소 되어야한다.
	//	상호작용은 하나만 실행된다.
	//	뭐 인벤토리 추가해야하는데 꽉찼을때,던전 포탈은 열려잇는데 횟수가 없을때,상자가 잠겨있을때(POE2에는 잠긴상자는 없다),일회용 성소를 사용했을때 등등
	//	상호작용을 하더라도 각각의 조건이 맞지 않는다면 행동이 취소되어야만 한다.
	//	상호작용은 좌클릭으로 진행하며 우선권이 제일높다.


    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter);
    if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead() || !IsValid(TargetInteractable))
    {
        return;
    }

    //UE_LOG(LogTemp, Warning, TEXT("[InteractRPC] Target=%s | Dist2D=%.1f"),
    //    TargetInteractable ? *TargetInteractable->GetName() : TEXT("NULL"),
    //    PlayerChar && TargetInteractable ? FVector::Dist2D(PlayerChar->GetActorLocation(), TargetInteractable->GetActorLocation()) : -1.0f);

    /*
    //  1.월드 바닥에 전리품 액터 루팅 처리 (내부에서 서버 거리 검증 + 인벤토리 빈 슬룻  삽입 수행)
    if (AMEOLootItemActor* LootActor = Cast<AMEOLootItemActor>(TargetInteractable))
    {
        LootActor->TryPickupByPlayer(PlayerChar);
        return;
        //  아이템이 "플레이어야 날 가져가" 하는꼴인가?
    }

    //  2. 포탈 상호작용 (거리 검증 후 이동)
    if (AMEOPortalActor* PortalActor = Cast<AMEOPortalActor>(TargetInteractable))
    {
        const float Dist2D = FVector::Dist2D(PlayerChar->GetActorLocation(), PortalActor->GetActorLocation());
        if (Dist2D <= 300.0f)
        {
            PortalActor->Interact(this);
        }
        return;
    }

    //  3. 경로석 맵 장치 상호작용 (거리 검증 후 UI 오픈)
    if (AMEOMapDeviceActor* MapDevice = Cast<AMEOMapDeviceActor>(TargetInteractable))
    {
        const float Dist2D = FVector::Dist2D(PlayerChar->GetActorLocation(), MapDevice->GetActorLocation());
        if (Dist2D <= 300.0f)
        {
            MapDevice->Interact(this);
        }
        return;
    }
    */

         //  1. 인터페이스 기반 공통 상호 작용 (전리품, 포탈, 향후 우물/NPC/상자)
    if (!TargetInteractable->Implements<UMEOInteractableInterface>())
    {
        return;
    }

    if (!IMEOInteractableInterface::Execute_CanInteract(TargetInteractable, this))
    {
        return;
    }

    const float MaxRange = IMEOInteractableInterface::Execute_GetInteractRange(TargetInteractable);
    const float Dist2D = FVector::Dist2D(PlayerChar->GetActorLocation(), TargetInteractable->GetActorLocation());
    if (Dist2D <= MaxRange)
    {
        IMEOInteractableInterface::Execute_Interact(TargetInteractable, this);
    }
}

bool AMEOPlayerController::Server_RequestDodgeRoll_Validate(FVector_NetQuantize RollDirection)
{
	//	방향 백터가 유효하지 않거나 NaN인 경우 차단
	return !RollDirection.ContainsNaN();
}

void AMEOPlayerController::Server_RequestDodgeRoll_Implementation(FVector_NetQuantize RollDirection)
{
    if (AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter))
    {
        PlayerChar->ExecuteDodgeRoll(RollDirection);
    }
	// TODO: [구르기 컴포넌트 연동 후 구현]
	// ControlledCombatCharacter의 UMEODodgeRollComponent::TryDodgeRoll(RollDirection)을 호출하여
	// 스태미나 차감, 충돌 채널(ECC_Pawn) 무시 처리, 및 초기 60% 구간 i-Frame 무적 타이머를 가동합니다.

	// 구르기를 하는데,몬스터한테 막히면 구르기는 되는데 이동이 똑바로 되지 않거나 막히는
	// 몬스터에게 둘러싸여있을때 무한 구르기를 해서 계속피하는것도 이상한데,이것에 대한 해결은 어떻게 해야하는거지?
	// 그리고 구르기로 회피하는 피해유형은 어떻게 되는거지?직사 사격은 당연히 회피를 해야하나?범위 사격은? 저주는? 
	// 함정은?그리고 이속 디버프 같은거라도 받은 상태에서의 구르기는 어떻게 작동해야하지?구르기 입력 속도나 구르는 속도,구르는 거리도 줄어드나?
	// 구르기 중에 방향키를 입력하면 구르는방향에 영향이 가게 어떻게하지?그냥 되나?
	// 구르는중에 행동을 못하게 막을려면?스킬이나 상호작용을 눌렀을때 굴러버리면?
	// '물리데미지를 100을 받습니다'를 선택하고 이벤트가 일어나기전에 구르기 해버리면 데미지 안입을까?
}

bool AMEOPlayerController::Server_RequestSkillCast_Validate(int SkillSlotIndex, FVector_NetQuantize100 TargetLocation, AActor* TargetActor)
{
	//	유효하지 않은 스킬 슬룻 인덱스(0~8 범위 이탈)
	if (SkillSlotIndex < 0 || SkillSlotIndex>8)
	{
		return false;
	}

	//	NaN(Not a Number) 등 비정상적인 좌표 패킷 공격은 차단
	if (TargetLocation.ContainsNaN())
	{
		return false;
	}

	return true;
}

void AMEOPlayerController::Server_RequestSkillCast_Implementation(int SkillSlotIndex, FVector_NetQuantize100 TargetLocation, AActor* TargetActor)
{
    if (AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter))
    {
        PlayerChar->ExecuteSkillCastFromController(SkillSlotIndex, TargetLocation, TargetActor);
    }

	// 오직 서버 권한(Authority)에서만 실행됩니다.
	// TODO: [전투 컴포넌트 및 서브시스템 연동 후 구현]
	// 1. ControlledCombatCharacter에서 UMEOSkillComponent를 가져옵니다.
	// 2. UMEOResourceSubsystem을 통해 마나/정신력 잔여량을 검증하고 차감합니다.
	// 3. 스킬 쿨타임(ICD)을 검증한 뒤 실제 투사체 스폰(UMEOPoolingSubsystem) 및 데미지 연산을 집행합니다.
	// 4. 검증 실패 시 Client RPC(Client_CancelSkillCast)를 호출하여 클라이언트의 예측 연출을 롤백시킵니다.

	// 스킬사용 검증을 컨트롤러의 이곳인데,가능한지 확인하기위한 데이터를 받을려면 인터페이스나 델리게이트로 연결해야할듯.
	// 캐릭터한테 받을 데이터는 AControlledCombatCharacter->GetStat() 같은 형식으로 처리하더라도
	// 어차피 플레이어가 조작가능한 캐릭터는 AControlledCombatCharacter 밖에 없으므로,AMonster나 ANPC를 조종할게 아니라면 괜찮을지도?
	// 설령 몬스터를 조작하더라도 그건 껍대기(매쉬나 스킬UI)만 AMonster이고 AControlledCombatCharacter 일듯?
}

// =============================================================================
// [Camera, Cursor Raycasting & UI Helpers]
// =============================================================================

void AMEOPlayerController::BindCameraToCharacter(AActor* CharacterActor)
{
    //  독립 카메라와 분리된 실제 조종 전투 캐릭터 참조 등록
    if (APawn* CombatPawn = Cast<APawn>(CharacterActor))
    {
        ControlledCombatCharacter = CombatPawn;
    }

	if (IsValid(ControlledCameraPawn))
	{
		ControlledCameraPawn->SetTargetCharacter(CharacterActor);
	}
}

void AMEOPlayerController::OnInputZoom(float AxisValue)
{
	if (IsValid(ControlledCameraPawn) && FMath::Abs(AxisValue)>0.0f)
	{
		ControlledCameraPawn->AdjustZoom(AxisValue);
	}
}

AActor* AMEOPlayerController::GetActorUnderCursor() const
{
	FHitResult HitResult;
	//	Visibility 채널을 기준으로 마우스 커서 아래에 몬스터,상자,드랍 아이템을 트레이싱을 함
	if (GetHitResultUnderCursor(ECC_Visibility, false, HitResult))
	{
		return HitResult.GetActor();
	}

	return nullptr;
}

bool AMEOPlayerController::GetMouseCursorWorldLocation(FVector& OutWorldLocation) const
{
	FHitResult HitResult;
	//	지형 및 바닥 판정을 위해 ECC_Visibility 채널로 레이케스트를 수행.
	if (GetHitResultUnderCursor(ECC_Visibility, false, HitResult))
	{
		OutWorldLocation = HitResult.ImpactPoint;
		return true;
	}

	return false;

	// 이동 방식을 WASD로 할것이기 때문에 지형및 바닥 판정을 마우스커서로 알아야 하는 이유가 일단 딱히 없을것으로 보임
	// 혹시모르니 코드는 넣어두고 주석처리 할듯
}

AMEOHUD* AMEOPlayerController::GetMEOHUD() const
{
	// TODO: [AMEOHUD 클래스 구현 후 Cast 반환]
	 return Cast<AMEOHUD>(GetHUD());

	//return nullptr;
}
void AMEOPlayerController::RequestEquipItem(FGuid ItemInstanceId, EMEOEquipmentSlot TargetSlot)
{
    if (!ItemInstanceId.IsValid())
    {
        return;
    }
    Server_RequestEquipItem(ItemInstanceId, TargetSlot);
}
void AMEOPlayerController::RequestUnequipItem(EMEOEquipmentSlot Slot,FIntPoint TargetGridPos,FGuid TargetItemId)
{
    if (Slot == EMEOEquipmentSlot::None)
    {
        return;
    }
    Server_RequestUnequipItem(Slot,TargetGridPos,TargetItemId);
}
void AMEOPlayerController::RequestApplyCurrency(FGuid CurrencyInstanceId, FGuid TargetItemInstanceId)
{
    if (!CurrencyInstanceId.IsValid() || !TargetItemInstanceId.IsValid())
    {
        return;
    }

    if (HasAuthority())
    {
        Server_ApplyCurrency_Implementation(CurrencyInstanceId, TargetItemInstanceId);
    }
    else    //  흠...이 둘의 차이가 뭐지?
    {
        Server_ApplyCurrency(CurrencyInstanceId, TargetItemInstanceId);
    }
}
void AMEOPlayerController::RequestSwapWeaponSet()
{
    if (HasAuthority())
    {
        Server_SwapWeaponSet_Implementation();
    }
    else
    {
        Server_SwapWeaponSet();
    }
}
void AMEOPlayerController::RequestAllocatePassiveNode(FName NodeId, int32 WeaponSetIndex)
{
    if (NodeId.IsNone() || WeaponSetIndex < 0 || WeaponSetIndex>2)
    {
        return;
    }

    Server_RequestAllocatePassiveNode(NodeId, WeaponSetIndex);
}
void AMEOPlayerController::RequestRefundPassiveNode(FName NodeId, int32 WeaponSetIndex)
{
    if (NodeId.IsNone() || WeaponSetIndex < 0 || WeaponSetIndex>2)
    {
        return;
    }

    Server_RequestRefundPassiveNode(NodeId, WeaponSetIndex);
}
void AMEOPlayerController::RequestSocketActiveSkill(int32 SkillSlotIndex, FName ActiveSkillRowName, int32 SkillLevel)
{
    if (SkillSlotIndex < 0 || SkillSlotIndex>8 || ActiveSkillRowName.IsNone()) return;
    Server_RequestSocketActiveSkill(SkillSlotIndex, ActiveSkillRowName, SkillLevel);
}
void AMEOPlayerController::RequestUnsocketActiveSkill(int32 SkillSlotIndex)
{
    if (SkillSlotIndex < 0 || SkillSlotIndex>8) return;
    Server_RequestUnsocketActiveSkill(SkillSlotIndex);
}
void AMEOPlayerController::RequestSocketSupportGem(int32 SkillSlotIndex, FName SupportGemRowName)
{
    if (SkillSlotIndex < 0 || SkillSlotIndex>8 || SupportGemRowName.IsNone()) return;
    Server_RequestSocketSupportGem(SkillSlotIndex, SupportGemRowName);
}
void AMEOPlayerController::RequestUnsocketSupportGem(int32 SkillSlotIndex, int32 SupportSocketIndex)
{
    if (SkillSlotIndex < 0 || SkillSlotIndex>8||SupportSocketIndex<0) return;
    Server_RequestUnsocketSupportGem(SkillSlotIndex, SupportSocketIndex);
}
void AMEOPlayerController::RequestSocketGemFromInventory(FGuid GemInstanceId, int32 SkillSlotIndex)
{
    if (!GemInstanceId.IsValid() || SkillSlotIndex < 0 || SkillSlotIndex>8)return;
    Server_RequestSocketGemFromInventory(GemInstanceId, SkillSlotIndex);
}
void AMEOPlayerController::RequestUnsocketGemToInventory(int32 SkillSlotIndex, int32 SupportSocketIndex)
{
    if (SkillSlotIndex < 0 || SkillSlotIndex>8)return;
    Server_RequestUnsocketGemToInventory(SkillSlotIndex,SupportSocketIndex);
}
void AMEOPlayerController::RequestActivateMapDevice(AMEOMapDeviceActor* MapDevice, FGuid WaystoneInstanceId)
{
    if (!IsValid(MapDevice) || !WaystoneInstanceId.IsValid())
    {
        return;
    }

    Server_ActivateMapDevice(MapDevice, WaystoneInstanceId);
}
void AMEOPlayerController::RequestReturnToHideOutAfterDeath()
{
    if (HasAuthority())
    {
        Server_RequestReturnToHideoutAfterDeath_Implementation();
    }
    else
    {
        Server_RequestReturnToHideoutAfterDeath();
    }
}
void AMEOPlayerController::Client_HideDeathScreen_Implementation()
{
    if (AMEOHUD* MEOHUD = GetMEOHUD())
    {
        MEOHUD->HideDeathScreen();
    }
}
void AMEOPlayerController::RequestMoveItemBetweenContainers(EMEOItemContainerType SourceContainer, FGuid ItemInstanceId, EMEOItemContainerType TargetContainer, FIntPoint TargetGridPos)
{
    if (!ItemInstanceId.IsValid())
    {
        return;
    }

    if (HasAuthority())
    {
        Server_RequestMoveItemBetweenContainers_Implementation(
            SourceContainer, ItemInstanceId, TargetContainer, TargetGridPos
        );
    }
    else
    {
        Server_RequestMoveItemBetweenContainers(
            SourceContainer, ItemInstanceId, TargetContainer, TargetGridPos
        );
    }
}
void AMEOPlayerController::RequestDropItemToGround(EMEOItemContainerType SourceContainer, FGuid ItemInstanceId)
{
    if (!ItemInstanceId.IsValid())
    {
        return;
    }

    if (HasAuthority())
    {
        Server_RequestDropItemToGround_Implementation(SourceContainer, ItemInstanceId);
    }
    else
    {
        Server_RequestDropItemToGround(SourceContainer, ItemInstanceId);
    }
}
void AMEOPlayerController::RequestRespawnAtCheckpoint()
{
    if (HasAuthority())
    {
        Server_RequestRespawnAtCheckpoint_Implementation();
    }
    else
    {
        Server_RequestRespawnAtCheckpoint();
    }
}
void AMEOPlayerController::Client_OpenStashUI_Implementation()
{
    CancelPendingInteractMove();

    if (AMEOHUD* MEOHUD = GetMEOHUD())
    {
        MEOHUD->SetUIWindowVisibility(EMEOUIWindowType::Stash, true);
        MEOHUD->SetUIWindowVisibility(EMEOUIWindowType::Inventory, true);
    }
}
void AMEOPlayerController::Client_ShowDeathScreen_Implementation(int32 RemainingPortals, bool bMapFailed, bool bHasActiveCheckpoint)
{
    CancelPendingInteractMove();

    if (AMEOHUD* MEOHUD = GetMEOHUD())
    {
        MEOHUD->ShowDeathScreen(RemainingPortals, bMapFailed, bHasActiveCheckpoint) ;
    }
}
bool AMEOPlayerController::Server_RequestEquipItem_Validate(FGuid ItemInstanceId, EMEOEquipmentSlot TargetSlot)
{
    return ItemInstanceId.IsValid();
}
void AMEOPlayerController::Server_RequestEquipItem_Implementation(FGuid ItemInstanceId, EMEOEquipmentSlot TargetSlot)
{
    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter);
    if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead())
    {
        return;
    }

    if (UMEOInventoryComponent* InvComp = PlayerChar->FindComponentByClass<UMEOInventoryComponent>())
    {
        //  TargetSlot 이 None이면 아이템 데이터 테이블의 허용 슬룻으로 자동 매핑
        EMEOEquipmentSlot ResolvedSlot = TargetSlot;
        if (ResolvedSlot == EMEOEquipmentSlot::None)
        {
            for (const FMEOInventoryItemInstance& Item : InvComp->GetInventoryItems())
            {
                if (Item.InstanceId == ItemInstanceId)
                {
                    ResolvedSlot = InvComp->GetDefaultEquipSlotForItem(Item.ItemBaseRowName);
                    break;
                }
            }
        }
        if (ResolvedSlot != EMEOEquipmentSlot::None)
        {
            InvComp->EquipItemFromInventory(ItemInstanceId, ResolvedSlot);
        }
    }
}

bool AMEOPlayerController::Server_RequestUnequipItem_Validate(EMEOEquipmentSlot Slot, FIntPoint TargetGridPos, FGuid TargetItemId)
{
    return Slot != EMEOEquipmentSlot::None;
}

void AMEOPlayerController::Server_RequestUnequipItem_Implementation(EMEOEquipmentSlot Slot,FIntPoint TargetGridPos,FGuid TargetItemId)
{
    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter);
    if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead())
    {
        return;
    }

    if (UMEOInventoryComponent* InvComp = PlayerChar->FindComponentByClass<UMEOInventoryComponent>())
    {
        if (InvComp->UnequipItemToInventory(Slot))
        {
            //  드롭 좌표가 지정되어 있으면 해당 칸으로 즉시 이동
            if (TargetItemId.IsValid() && TargetGridPos.X >= 0 && TargetGridPos.Y >= 0)
            {
                InvComp->MoveInventoryItem(TargetItemId, TargetGridPos);
            }
        }
    }
}

void AMEOPlayerController::Server_ApplyCurrency_Implementation(FGuid CurrencyInstanceId, FGuid TargetItemInstanceId)
{
    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter);
    if (!IsValid(PlayerChar) || PlayerChar->IsCharacterDead())
    {
        return;
    }

    if (UMEOInventoryComponent* InvComp = PlayerChar->FindComponentByClass<UMEOInventoryComponent>())
    {
        InvComp->ApplyCurrencyToItem(CurrencyInstanceId, TargetItemInstanceId);
    }
}

void AMEOPlayerController::RequestToggleUI(EMEOUIWindowType WindowType)
{
	// 플레이어 컨트롤러가 직접 위젯을 생성/제어하지 않고, HUD 액터로 토글 명령을 위임하여 결합도를 낮춥니다.
	// TODO: [AMEOHUD 클래스 구현 후 연동]
	// if (AMEOHUD* MEOHUD = GetMEOHUD())
	// {
	//     MEOHUD->ToggleUIWindow(WindowType);
	// } (void)WindowType;

	// UI출력을 구현을 하는게 아니라 구현된 UI를 출력하도록 요청을 보내는 곳이다.

    if (AMEOHUD* MEOHUD = GetMEOHUD())
    {
        MEOHUD->ToggleUIWindow(WindowType);
    }
}

void AMEOPlayerController::UpdatePendingInteractMove(float DeltaTime)
{
    if (!PendingInteractTarget.IsValid() || !IsValid(ControlledCombatCharacter))
    {
        CancelPendingInteractMove();
        return;
    }

    if (const AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(ControlledCombatCharacter))
    {
        if (PlayerChar->IsCharacterDead() || PlayerChar->IsDodgeRolling())
        {
            return;
        }
    }

    const FVector CharLoc = ControlledCombatCharacter->GetActorLocation();
    const FVector TargetLoc = PendingInteractTarget->GetActorLocation();
    const float Dist2D = FVector::Dist2D(CharLoc, TargetLoc);

    //  사거리 진입 시 서버에 루팅 요청 후 상태 해제
    if (Dist2D <= InteractApproachRange)
    {
        AActor* TargetToInteract = PendingInteractTarget.Get();
        CancelPendingInteractMove();
        Server_RequestInteract(TargetToInteract);
        return;
    }

    //  목표 방향으로 이동 입력
    const FVector MoveDir = (TargetLoc - CharLoc).GetSafeNormal2D();
    if (!MoveDir.IsNearlyZero())
    {
        ControlledCombatCharacter->AddMovementInput(MoveDir, 1.0f);
    }
}

void AMEOPlayerController::CancelPendingInteractMove()
{
    PendingInteractTarget.Reset();
}

AActor* AMEOPlayerController::ResolveTargetMonsterForHUD(AActor* HoveredActor, float DeltaTime)
{
    //  1. 최근 타격 유지 타이머 갱신 및 사망 시 즉시 해제
    if (LastHitDisplayTimer > 0.0f)
    {
        LastHitDisplayTimer -= DeltaTime;
    }

    if (AMEOMonsterBase* LastMonsterBase = Cast<AMEOMonsterBase>(LastHitMonster.Get()))
    {
        if (LastMonsterBase->IsCharacterDead() || LastHitDisplayTimer <= 0.0f)
        {
            LastHitMonster.Reset();
            LastHitDisplayTimer = 0.0f;
        }
    }
    else
    {
        LastHitMonster.Reset();
        LastHitDisplayTimer = 0.0f;
    }

    //  보스 사망 시 고정 해제
    if (AMEOMonsterBase* BossMonster = Cast<AMEOMonsterBase>(ActiveBossMonster.Get()))
    {
        if (BossMonster->IsCharacterDead())
        {
            ActiveBossMonster.Reset();
        }
    }
    else
    {
        ActiveBossMonster.Reset();
    }

    //  2. [1순위] 마우스 커서 아래 살아 있는 몬스터가 있으면 즉시 표시
    if (AMEOMonsterBase* HoveredMonster = Cast<AMEOMonsterBase>(HoveredActor))
    {
        if (!HoveredMonster->IsCharacterDead())
        {
            if (HoveredMonster->GetMonsterRarity() == EMEOMonsterRarity::UniqueBoss)
            {
                ActiveBossMonster = HoveredMonster;
            }
            return HoveredMonster;
        }
    }

    //  3. [2순위] 최근에 타격 대상이 유지 시간 내라면 표시
    if (LastHitMonster.IsValid())
    {
        return LastHitMonster.Get();
    }

    //  4. [3순위] 교전 중인 보스가 있으면 고정 표시
    if (ActiveBossMonster.IsValid())
    {
        return ActiveBossMonster.Get();
    }

    return nullptr;
}

void AMEOPlayerController::NotifyMonsterHit(AActor* HitMonster)
{
    AMEOMonsterBase* Monster = Cast<AMEOMonsterBase>(HitMonster);
    if (!IsValid(Monster) || Monster->IsCharacterDead())
    {
        return;
    }

    //  몬스터가 피격됬다면 저장하고 타이머를 돌림
    LastHitMonster = Monster;
    LastHitDisplayTimer = LastHitDisplayDuration;

    if (Monster->GetMonsterRarity() == EMEOMonsterRarity::UniqueBoss)
    {
        ActiveBossMonster = Monster;
    }
}

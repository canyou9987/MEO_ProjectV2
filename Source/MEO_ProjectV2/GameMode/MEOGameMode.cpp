// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/GameMode/MEOGameMode.h"
#include "MEO_ProjectV2/SaveGame/MEOGameInstance.h"
#include "MEO_ProjectV2/GameMode/MEOGameState.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerState.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerController.h"
#include "MEO_ProjectV2/GameMode/MEOCameraPawn.h"
#include "MEO_ProjectV2/GameMode/MEOHUD.h"
#include "MEO_ProjectV2/Character/MEOPlayerCharacter.h"
#include "MEO_ProjectV2/Character/MEOMonsterBase.h"
#include "MEO_ProjectV2/Component/MEOInventoryComponent.h"
#include "MEO_ProjectV2/World/MEOLootItemActor.h"
#include "MEO_ProjectV2/Component/MEOPassiveTreeComponent.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "MEO_ProjectV2/Component/MEOSkillComponent.h"
#include "MEO_ProjectV2/SubSystem/MEOMapManagerSubsystem.h"
#include "MEO_ProjectV2/SubSystem/MEOTimeSubsystem.h"
#include "MEO_ProjectV2/World/MEOChestActor.h"
#include "MEO_ProjectV2/Character/MEOTrainingDummy.h"
#include "MEO_ProjectV2/World/MEOCheckpointActor.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AMEOGameMode::AMEOGameMode()
{
	//	독립 카메라 아키텍처에 따라 DefaultPawn은 CameraPawn으로 설정
	DefaultPawnClass = AMEOCameraPawn::StaticClass();
	PlayerControllerClass = AMEOPlayerController::StaticClass();
	HUDClass = AMEOHUD::StaticClass();
	GameStateClass = AMEOGameState::StaticClass();
	PlayerStateClass = AMEOPlayerState::StaticClass();
    LootItemActorClass = AMEOLootItemActor::StaticClass();
	// 지금 C++ 클래스 들로 하드코딩이 되어 있는 상태이지만,
	// 추후 다른 클래스를 박아야하는 일이 생기거나(그럴일은 없다)
	// BP화된 클래스를 박아야한다면,소켓형태로 만들어서 BP_MEOGameMode에서 꼳는 형식으로
	// 변수화 시키는것도 좋은 방안일것 같다.
}

void AMEOGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	//	새 맵 인스턴스 시작시 포탈 잔여횟수 초기화
	//RemainingPortalUses = MaxPortal;  // SSOT를 UMEOMapManagerSubsystem으로 이관

	//	그럼 중고 맵 인스턴스는 포탈 잔여 횟수를 어떻게 체크하지?
	//	은신처 맵과 던전 맵을 왔다갔다 거릴텐데,던전 맵의 인스턴스 정보와 포탈횟수는 어따 저장해 놓는거지?
	//	던전 맵을 돌다가 잠시 은신처를 들어가도,인스턴스 정보를 최소 6~10분정도는 가지고 있어야하는데?

    /*
    * 답변:
    * 
    언리얼에서 레벨 이동(ServerTravel)이 일어나면 GameMode와 GameState는 파괴되고 새로 생성됩니다.

    따라서 던전과 은신처를 오갈 때 인스턴스 정보(맵 시드, 잔여 포탈 수, 만료 타이머)를 유지하려면 레벨 전환에도
    파괴되지 않는 UMEOGameInstance (또는 UGameInstanceSubsystem인 UMEOMapManagerSubsystem)에 FGuid InstanceId 키로
    인스턴스 상태를 캐싱해 두어야 합니다.
    */

}

void AMEOGameMode::BeginPlay()
{
    Super::BeginPlay();

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    UMEOGameInstance* MEOGI = GetGameInstance<UMEOGameInstance>();
    UMEOMapManagerSubsystem* MapSub = MEOGI ? MEOGI->GetSubsystem<UMEOMapManagerSubsystem>() : nullptr;

    const bool bHasSnapshot = MapSub && MapSub->GetInstanceSnapshot().bHasSnapshot;
    const FMEOMapInstanceSnapshot EmptySnapshot;
    const FMEOMapInstanceSnapshot& Snapshot = MapSub ? MapSub->GetInstanceSnapshot() : EmptySnapshot;

    const FString CurrentLevelName = UGameplayStatics::GetCurrentLevelName(World, true);
    const bool bIsTargetCombatLevel =
        MapSub &&
        !Snapshot.TargetLevelName.IsNone() &&
        CurrentLevelName.Equals(Snapshot.TargetLevelName.ToString(), ESearchCase::IgnoreCase);

    int32 RareCount = 0;
    bool bHasBoss = false;

    for (TActorIterator<AMEOMonsterBase> It(World); It; ++It)
    {
        AMEOMonsterBase* Monster = *It;
        if (!IsValid(Monster))
        {
            continue;
        }

        //  몬스터가 훈련용 봇이라면 넘긴다.
        if (Monster->IsA<AMEOTrainingDummy>())
        {
            continue;
        }

        // 재진입 시 스냅샷 복원
        if (bHasSnapshot && bIsTargetCombatLevel)
        {
            if (const FMEOSavedMonsterState* SavedState = Snapshot.MonsterStates.Find(Monster->GetFName()))
            {
                if (SavedState->bIsDead)
                {
                    Monster->Destroy();
                    continue;
                }
                /*
                Monster->SetActorLocationAndRotation(SavedState->Location, SavedState->Rotation);

                if (UMEOStatComponent* StatComp = Monster->GetStatComponent())
                {
                    const FMEOResourcePool& Pool = StatComp->GetResourcePool();
                    const float HealthDelta = SavedState->CurrentHealth - Pool.CurrentHealth;
                    const float ESDelta = SavedState->CurrentEnergyShield - Pool.CurrentEnergyShield;
                    StatComp->RestoreResources(HealthDelta, 0.0f, ESDelta);
                }
                */
                Monster->SetActorLocationAndRotation(SavedState->Location, SavedState->Rotation);
                Monster->SetPendingRestoreResources(SavedState->CurrentHealth, SavedState->CurrentEnergyShield);
            }
        }

        RegisterMonster(Monster);

        if (!Monster->IsCharacterDead())
        {
            const EMEOMonsterRarity Rarity = Monster->GetMonsterRarity();
            if (Rarity == EMEOMonsterRarity::Rare)
            {
                RareCount++;
            }
            else if (Rarity == EMEOMonsterRarity::UniqueBoss)
            {
                bHasBoss = true;
            }
        }
    }
    //  레벨에 배치된 상자의 드랍 이벤트 등록
    for (TActorIterator<AMEOChestActor> ChestIt(World); ChestIt; ++ChestIt)
    {
        if (AMEOChestActor* Chest = *ChestIt)
        {
            RegisterChest(Chest);
        }
    }

    //  MapSub에서 보관중인 마지막 체크포인트ID를 가져온다.없을경우 NAME_None
    const FName SavedLastCheckpointId = (bHasSnapshot && bIsTargetCombatLevel && MapSub)
        ? MapSub->GetLastActiveCheckpointId()
        : NAME_None;
    for (TActorIterator<AMEOCheckpointActor> CptIt(World); CptIt; ++CptIt)
    {
        if (AMEOCheckpointActor* Checkpoint = *CptIt)
        {
            //  맵에 있는 체크포인트 들을 게임 모드에 등록
            RegisterCheckpoint(Checkpoint);

            //  저장된 마지막 체크포인트가 있을경우
            if (!SavedLastCheckpointId.IsNone())
            {
                //  지금 체크포인트가 저장된 체크 포인트와 ID가 같다면
                if (Checkpoint->GetCheckpointId() == Snapshot.LastActiveCheckpointId)
                {
                    //  마지막 체크포인트 위치 갱신
                    LastCheckpointTransform = Checkpoint->GetActorTransform();
                    bHasActiveCheckpoint = true;
                }
            }
            //  체크포인트 등록을 되있지만,마지막으로 방문한 체크포인트가 없고 부활 등록된 체크포인트 가 없는경우
            else if (Checkpoint->IsActivated() && !bHasActiveCheckpoint)
            {
                //  가장 마지막으로 활성화된 체크포인트의 위치값을 부활지점으로 설정
                LastCheckpointTransform = Checkpoint->GetActorTransform();
                bHasActiveCheckpoint = true;
            }

        }
    }

    //  재진입 시 남겨둔 바닥 전리품 복원 (무작위 산개 없이 원래 위치 그대로)
    if (bHasSnapshot && bIsTargetCombatLevel && !Snapshot.GroundLootItems.IsEmpty())
    {
        UClass* SpawnClass = LootItemActorClass ? LootItemActorClass.Get() : AMEOLootItemActor::StaticClass();
        FActorSpawnParameters SpawnParams;
        SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

        for (const FMEOSavedLootItem& SavedLoot : Snapshot.GroundLootItems)
        {
            if (!SavedLoot.ItemInstance.IsValid())
            {
                continue;
            }

            if (AMEOLootItemActor* LootActor = World->SpawnActor<AMEOLootItemActor>(SpawnClass, SavedLoot.Location, FRotator::ZeroRotator, SpawnParams))
            {
                LootActor->InitializeLootItem(SavedLoot.ItemInstance, SavedLoot.Location, false);
            }
        }
    }

    // 최초 진입(!bHasSnapshot)일 때만 목표 몬스터 등록 (재진입 시 보스 처치 여부 덮어쓰기 방지)
    if (MapSub && !bHasSnapshot)
    {
        const EMEOZoneState State = MapSub->GetCurrentZoneState();
        if (State == EMEOZoneState::Inprogress || State == EMEOZoneState::BossEncounter)
        {
            MapSub->RegisterMapObjectives(RareCount, bHasBoss);
            UE_LOG(LogTemp, Warning, TEXT("[MapObj] 등록 완료 - Rare = %d, HasBoss = %d"), RareCount, bHasBoss ? 1 : 0);
        }
    }
}

void AMEOGameMode::PostLogin(APlayerController* NewPlayer)
{
	//	Super::PostLogin 내부에서 DefaultPawnClass(AMEOCameraPawn) 스폰 및 OnPossess 실행
	Super::PostLogin(NewPlayer);

	AMEOPlayerState* MEOPS = NewPlayer ? NewPlayer->GetPlayerState<AMEOPlayerState>() : nullptr;
	UMEOGameInstance* MEOGI = GetGameInstance<UMEOGameInstance>();

	//	1.GameInstance의 저장 데이터를 로드하여 세션 영구 저장소(PlayerState SSOT)에 초기 데이터 주입
	if (MEOPS && MEOGI)
	{
		FMEOSaveGameData LoadedData;
		if (MEOGI->LoadCharacterDataFromSlot(MEOGI->DefaultSaveSlotName, LoadedData))
		{
			//	플레이어 스테이트 데이터 = 불러온 세이브 데이터
			MEOPS->LevelData = LoadedData.SavedLevelData;
			MEOPS->MainInventoryData = LoadedData.SavedInventory;
			MEOPS->SetEquippedItemsFromMaps(LoadedData.SavedEquipment);
			MEOPS->EquippedSkillsData = LoadedData.SavedSkills;
			MEOPS->CommonPassiveNodes = LoadedData.CommonPassiveNodes;
			MEOPS->WeaponSet1PassiveNodes = LoadedData.WeaponSet1PassiveNodes;
			MEOPS->WeaponSet2PassiveNodes = LoadedData.WeaponSet2PassiveNodes;
            MEOPS->StashItemsData = LoadedData.SavedStashItems;
		}
	}
    //  1-1. 세이브 데이터가 없어 시작 노드가 비어 있다면 신규 캐릭터 초기 패시브/포인트 세팅
    if (MEOPS && MEOPS->CommonPassiveNodes.IsEmpty() && !StartingPassiveNodeId.IsNone())
    {
        MEOPS->CommonPassiveNodes.Add(StartingPassiveNodeId);                                       //  스타팅 포인트(5점) 제공
        MEOPS->LevelData.UnspentPassivePoints = FMath::Max(0, StartingCommonPassivePoints);         //  사용되지 않는 포인트 제공 (스타팅 만큼) <- 신규 일시
        MEOPS->LevelData.WeaponSetPassivePoints = FMath::Max(0, StartingWeaponSetPassivePoints);    //  무기 세트 포인트(1점)도 제공   신규가 아닐 경우는 위에있음

        for (const FName& RowName : StartingItemRowNames)
        {
            if (RowName.IsNone())
            {
                continue;
            }

            FMEOInventoryItemInstance StarterItem;
            StarterItem.InstanceId = FGuid::NewGuid();
            StarterItem.ItemBaseRowName = RowName;
            StarterItem.ItemLevel = 1;
            StarterItem.StackCount = 1;
            StarterItem.GridPosition = FIntPoint(-1, -1);   //  복원 시 빈 칸 자동 배치

            MEOPS->MainInventoryData.Add(StarterItem);

            UE_LOG(LogTemp, Warning, TEXT("[StartingItems] Added=%d | TotalMainInv=%d"),
                StartingItemRowNames.Num(), MEOPS->MainInventoryData.Num());
        }
    }

	//	2. 실제 전투 캐릭터 액터 스폰 및 카메라,HUD 바인딩
	RespawnPlayer(NewPlayer);
}

void AMEOGameMode::HandlePlayerDeath(AController* VictimController, AActor* Killer)
{
	AMEOPlayerController* MEOPC = Cast<AMEOPlayerController>(VictimController);
	if (!MEOPC)
	{
		return;
	}

	//	1. 독립 카메라 폰에 사망 통지 (카메라는 파괴되지 않고 사망 좌표 유지 또는 관전 전환)
	if (AMEOCameraPawn* CameraPawn = MEOPC->GetControlledCameraPawn())	//	플레이어 컨트롤러가 가진 AMEOCameraPawn를 Getter 한다.
	{
		CameraPawn->OnTargetCharacterDied();
	}

    int32 RemaingPortals = 0;
    bool bMapFailed = false;

    //  2.활성 전투맵 세션이면 포탈 1회 차감 (0 도달 시 Failed 전환)
    if (UMEOGameInstance* MEOGI = GetGameInstance<UMEOGameInstance>())
    {
        if (UMEOMapManagerSubsystem* MapSub = MEOGI->GetSubsystem<UMEOMapManagerSubsystem>())
        {
            const EMEOZoneState State = MapSub->GetCurrentZoneState();
            if (State == EMEOZoneState::Inprogress || State == EMEOZoneState::BossEncounter)
            {
                MapSub->ConsumePortal();
                UE_LOG(LogTemp, Warning, TEXT("[MapDeath] 포탈 차감 - Remain=%d | State=%d"),
                    MapSub->GetRemainingPortals(),
                    static_cast<int32>(MapSub->GetCurrentZoneState()));
            }

            RemaingPortals = MapSub->GetRemainingPortals();
            bMapFailed = (MapSub->GetCurrentZoneState() == EMEOZoneState::Failed);
        }
    }

    //  3.  클라이언트에 사망 복귀 UI 표시 요청 + 마지막 체크포인트 부활 추가
    MEOPC->Client_ShowDeathScreen(RemaingPortals, bMapFailed, bHasActiveCheckpoint);

    // TODO: [경험치/사망 페널티 서브시스템 연동]
    // 현재 지역 레벨(CurrentAreaLevel) 기준 경험치 차감 연산 수행
    (void)Killer;
}

void AMEOGameMode::RespawnPlayer(APlayerController* TargetController)
{
	AMEOPlayerController* MEOPC = Cast<AMEOPlayerController>(TargetController);
	if (!MEOPC || !CombatCharacterClass)
	{
		return;
	}

    if (APawn* OldCharacter = MEOPC->GetControlledCombatCharacter())
    {
        OldCharacter->Destroy();
    }

	//	리스폰할 체크포인트 지점 탐색
    FVector SpawnLoc = FVector::ZeroVector;
	FRotator SpawnRot = FRotator::ZeroRotator;

    if (bHasActiveCheckpoint)
    {
        SpawnLoc = LastCheckpointTransform.GetLocation();
        SpawnRot = LastCheckpointTransform.Rotator();
    }
    else
    {
        //  만약 활성화된 체크포인트가 없을경우 PlayerStart 지점을 탐색
        AActor* StartSpot = FindPlayerStart(MEOPC);
        SpawnLoc = StartSpot ? StartSpot->GetActorLocation() : FVector::ZeroVector;
        SpawnRot = StartSpot ? StartSpot->GetActorRotation() : FRotator::ZeroRotator;
    }
	
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = MEOPC;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	//	1. 독립 카메라 폰과 분리된 실제 전투 캐릭터 액터 스폰
	APawn* NewCharacter = GetWorld()->SpawnActor<APawn>(CombatCharacterClass, SpawnLoc, SpawnRot, SpawnParams);
	if (NewCharacter)
	{
        //  1-1. 인벤토리 컴포넌트에 아이텀/접사 마스터 테이블 주입
        if (AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(NewCharacter))
        {
            if (UMEOInventoryComponent* InvComp = PlayerChar->GetInventoryComponent())
            {
                InvComp->SetItemDataTables(ItemBaseDataTable, AffixDataTable);
            }

            if (UMEOPassiveTreeComponent* PassiveComp = PlayerChar->GetPassiveTreeComponent())
            {
                if (PassiveTreeDataTable)
                {
                    PassiveComp->SetPassiveTreeDataTable(PassiveTreeDataTable);
                }
            }

            if (UMEOStatComponent* StatComp = PlayerChar->GetStatComponent())
            {
                StatComp->SetItemBaseDataTable(ItemBaseDataTable);
                if (PassiveTreeDataTable)
                {
                    StatComp->SetPassiveTreeDataTable(PassiveTreeDataTable);
                }
            }

			if (UMEOSkillComponent* SkillComp = PlayerChar->GetSkillComponent())
			{
				SkillComp->SetSkillDataTables(ActiveSkillDatTable, SupportGemDataTable);
			}
        }

		//	2. 카메라 폰의 추종 대상을 신규 캐릭터로 연결 (Controller의 ControlledCombatCharacter도 함께 등록됨)
		MEOPC->BindCameraToCharacter(NewCharacter);

		//	3. PlayerState의 영구 데이터(SSOT)를 신규 캐릭터 컴포넌트로 복원
		AMEOPlayerState* MEOPS = MEOPC->GetPlayerState<AMEOPlayerState>();
		if (MEOPS)
		{
			MEOPS->SyncDataToCharacter(NewCharacter);
		}

		//	4. 최상위 HUD 위젯의 델리게이트를 신규 캐릭터 컴포넌트에 재연결 (UI 재생성 튕김 방지)
		if (AMEOHUD* MEOHUD = MEOPC->GetMEOHUD())
		{
			MEOHUD->BindHUDToCharacter(NewCharacter, MEOPS);
			//	MEOHUD작성후 주석 해제 -> 작성완료,헤제
		}
	}
}

bool AMEOGameMode::RequestPortalUse(APlayerController* Player)
{
	//	유효하지 않은 요청이면 차단
	if (!IsValid(Player))
	{
		return false;
	}

    UMEOGameInstance* MEOGI = GetGameInstance<UMEOGameInstance>();
    if (!MEOGI)
    {
        return false;
    }

    UMEOMapManagerSubsystem* MapSub = MEOGI->GetSubsystem<UMEOMapManagerSubsystem>();
    if (!MapSub || !MapSub->ConsumePortal())
    {
        return false;
    }

    //  레벨 이동 직전 PlayerState(SSOT) -> GameInstance 캐시/디스크 백업
    if (AMEOPlayerState* MEOPS = Player->GetPlayerState<AMEOPlayerState>())
    {
        MEOGI->SaveCharacterDataToSlot(MEOGI->DefaultSaveSlotName, MEOPS);
    }

    return true;
}

void AMEOGameMode::RegisterMonster(AMEOMonsterBase* Monster)
{
    if (IsValid(Monster))
    {
        Monster->OnMonsterLootDropped.RemoveDynamic(this, &AMEOGameMode::HandleMonsterLootDropped);
        Monster->OnMonsterLootDropped.AddDynamic(this, &AMEOGameMode::HandleMonsterLootDropped);
    }

    //  ? 여기서 처음 레지스트리 등록하는거 아닌가? 근데 RemoveDynamic을한다?
    //  안전장치인가? 혹시 캐시나 데이터 찌꺼기가 남아서 안전하게 새로 등록하는건가?
    /*
    중복 바인딩 방지용 안전장치입니다. 같은 몬스터를 실수로 두 번 등록해도 이벤트가 2번 호출되지 않게 해줍니다.
    */
}

void AMEOGameMode::RegisterChest(AMEOChestActor* Chest)
{
    if (IsValid(Chest))
    {
        Chest->OnChestLootDropped.RemoveDynamic(this, &AMEOGameMode::HandleChestLootDropped);
        Chest->OnChestLootDropped.AddDynamic(this, &AMEOGameMode::HandleChestLootDropped);
    }
}

void AMEOGameMode::RegisterCheckpoint(AMEOCheckpointActor* Checkpoint)
{
    if (IsValid(Checkpoint))
    {
        Checkpoint->OnCheckpointActivated.RemoveDynamic(this, &AMEOGameMode::HandleCheckpointActivated);
        Checkpoint->OnCheckpointActivated.AddDynamic(this, &AMEOGameMode::HandleCheckpointActivated);
    }
}

void AMEOGameMode::SavePlayerProgressBeforeTravel(APlayerController* Player)
{
    if (!IsValid(Player))
    {
        return;
    }

    //  1.  캐릭터 컴포넌트 최신 상태를 PlayerState(SSOT)로 회수
    if (AMEOPlayerController* MEOPC = Cast<AMEOPlayerController>(Player))
    {
        if (AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(MEOPC->GetControlledCombatCharacter()))
        {
            PlayerChar->BackupStateToPlayerState();
        }
    }

    //  1-1. 맵 이동 직전 잔여 체력/마나/ES 및 스킬 쿨타임 GameInstance 임시 백업
    if (UMEOGameInstance* MEOGI_Travel = GetGameInstance<UMEOGameInstance>())
    {
        MEOGI_Travel->bHasPendingTravelVitals = false;
        MEOGI_Travel->PendingTravelCooldowns.Empty();

        if (AMEOPlayerController* MEOPC = Cast<AMEOPlayerController>(Player))
        {
            if (AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(MEOPC->GetControlledCombatCharacter()))
            {
                //  사망 하지 않고 포탈로 복귀시에는 (bHasPendingTravelVitals = true) 스텟을 백업해서 저장함
                if (!PlayerChar->IsCharacterDead())
                {
                    if (UMEOStatComponent* StatComp = PlayerChar->GetStatComponent())
                    {
                        const FMEOResourcePool& Pool = StatComp->GetResourcePool();
                        MEOGI_Travel->bHasPendingTravelVitals = true;
                        MEOGI_Travel->PendingTravelHealth = Pool.CurrentHealth;
                        MEOGI_Travel->PendingTravelMana = Pool.CurrentMana;
                        MEOGI_Travel->PendingTravelEnergyShield = Pool.CurrentEnergyShield;
                    }

                }
                //  사망 후 은신처 복귀 시에는 백업하지 않고 (bHasPendingTravelVitals = false) 풀피로 리스폰

                //  스킬별 남은 쿨타임 백업 (ActiveSkillRowName 기준)
                if (UMEOSkillComponent* SkillComp = PlayerChar->GetSkillComponent())
                {
                    if (UMEOTimeSubsystem* TimeSub = GetWorld() ? GetWorld()->GetSubsystem<UMEOTimeSubsystem>() : nullptr)
                    {
                        for (const FMEOSocketedSkillInstance& Entry : SkillComp->GetAllSocketedSkills())
                        {
                            if (Entry.ActiveSkillRowName.IsNone())
                            {
                                continue;
                            }

                            const float Remain = TimeSub->GetRemainingCooldown(PlayerChar, Entry.ActiveSkillRowName);
                            if (Remain > 0.0f)
                            {
                                MEOGI_Travel->PendingTravelCooldowns.Add(Entry.ActiveSkillRowName, Remain);
                            }
                        }
                    }
                }
            }
        }
    }


    //  2.  PlayerState -> GameInstance 캐시/디스크 저장
    if (UMEOGameInstance* MEOGI = GetGameInstance<UMEOGameInstance>())
    {
        if (AMEOPlayerState* MEOPS = Player->GetPlayerState<AMEOPlayerState>())
        {
            MEOGI->SaveCharacterDataToSlot(MEOGI->DefaultSaveSlotName, MEOPS);
            UE_LOG(LogTemp, Warning, TEXT("[Persistence] 레벨 이동 전 저장 완료 - Inv=%d | Equip=%d | Skills=%d"),
                MEOPS->MainInventoryData.Num(),
                MEOPS->EquippedItemsData.Num(),
                MEOPS->EquippedSkillsData.Num());
        }
        //  3.  현재 월드가 전투맵(CurrentZoneState != Hub)일 때 월드 내 몬스터들의 사망 여부 / 위치 / 회전 / 현재 체력·ES를 스냅샷
        if (UMEOMapManagerSubsystem* MapSub = MEOGI->GetSubsystem<UMEOMapManagerSubsystem>())
        {
            //  현재의 전투맵이 어떤 상태인가?
            const EMEOZoneState ZoneState = MapSub->GetCurrentZoneState();
            const FString CurrentLevelName = UGameplayStatics::GetCurrentLevelName(GetWorld(), true);
            const FName TargetLevelName = MapSub->GetActiveTargetLevelName();
            const bool bIsTargetCombatLevel =
                !TargetLevelName.IsNone() &&
                CurrentLevelName.Equals(TargetLevelName.ToString(), ESearchCase::IgnoreCase);
            if (bIsTargetCombatLevel && (
                ZoneState == EMEOZoneState::Inprogress ||
                ZoneState == EMEOZoneState::BossEncounter ||
                ZoneState == EMEOZoneState::Completed))
            {
                //  전투맵을 잠시 나갈 때는 새 TMap을 만들지 않고, 기존 MonsterStates를 복사한 뒤 현재 월드에 살아있는 몬스터의 위치·체력·사망 여부만 덮어쓰기
                TMap<FName, FMEOSavedMonsterState> SnapshotMap = MapSub->GetInstanceSnapshot().MonsterStates;
                //  현재 월드에 있는 AMEOMonsterBase 액터를 수집함
                for (TActorIterator<AMEOMonsterBase> It(GetWorld()); It; ++It)
                {
                    AMEOMonsterBase* Monster = *It;
                    //  만약 수집한게 존재하지 않으면 넘긴다.
                    if (!IsValid(Monster))
                    {
                        continue;
                    }

                    //  몬스터가 훈련용 봇이여도 넘긴다
                    if (Monster->IsA<AMEOTrainingDummy>())
                    {
                        continue;
                    }

                    FMEOSavedMonsterState MState;
                    MState.bIsDead = Monster->IsCharacterDead();    //  몬스터가 죽어있는가?(죽어있으면 Destroy 걸어야하는거 아닌가? 왜 수집이 되지? 몬스터 시체 연관 이벤트라도 만들어야하나? 시체 폭발 같은거?)
                    /*
                        OpenLevel로 L_CombatMap에 다시 들어가면 레벨 에셋에 배치된 모든 몬스터가 처음부터 살아있는 상태로 다시 스폰됩니다.
                        그래서 "얘는 이미 죽은 놈이다"라고 기록해 둬야, 재진입 시 BeginPlay()에서 찾아서 Destroy() 할 수 있습니다.
                    */
                    MState.Location = Monster->GetActorLocation();
                    MState.Rotation = Monster->GetActorRotation();

                    if (UMEOStatComponent* StatComp = Monster->GetStatComponent())
                    {
                        const FMEOResourcePool& Pool = StatComp->GetResourcePool();
                        MState.CurrentHealth = Pool.CurrentHealth;
                        MState.CurrentEnergyShield = Pool.CurrentEnergyShield;
                    }

                    SnapshotMap.Add(Monster->GetFName(), MState);
                }
                if (!SnapshotMap.IsEmpty())
                {
                    MapSub->SaveMonsterStatesSnapshot(SnapshotMap, MapSub->GetActiveTargetLevelName());

                    //  전투맵을 떠날 때만 남은 미획득 전리품으로 교체 저장
                    TArray<FMEOSavedLootItem> SavedLoot;
                    for (TActorIterator<AMEOLootItemActor> LootIt(GetWorld()); LootIt; ++LootIt)
                    {
                        AMEOLootItemActor* LootActor = *LootIt;
                        if (!IsValid(LootActor) || LootActor->IsPickedUp() || !LootActor->GetItemInstance().IsValid())
                        {
                            continue;
                        }

                        FMEOSavedLootItem Entry;
                        Entry.ItemInstance = LootActor->GetItemInstance();
                        Entry.Location = LootActor->GetActorLocation();
                        SavedLoot.Add(Entry);
                    }
                    MapSub->SaveGroundLootSnapshot(SavedLoot);
                }
            }
        }
    }
}

void AMEOGameMode::HandleMonsterLootDropped(AMEOMonsterBase* DeadMonster, FVector DropLocation, const TArray<FMEOInventoryItemInstance>& DroppedItems)
{
    SpawnLootItemsAtLocation(DropLocation, DroppedItems);
}

void AMEOGameMode::HandleChestLootDropped(AMEOChestActor* OpenedChest, FVector DropLocation, const TArray<FMEOInventoryItemInstance>& DroppedItems)
{
    SpawnLootItemsAtLocation(DropLocation, DroppedItems);
}

void AMEOGameMode::HandleCheckpointActivated(AMEOCheckpointActor* Checkpoint)
{
    if (!IsValid(Checkpoint))
    {
        return;
    }

    LastCheckpointTransform = Checkpoint->GetTeleportTransform();
    bHasActiveCheckpoint = true;

    if (UMEOGameInstance* MEOGI = GetGameInstance<UMEOGameInstance>())
    {
        if (UMEOMapManagerSubsystem* MapSub = MEOGI->GetSubsystem<UMEOMapManagerSubsystem>())
        {
            MapSub->SetLastActiveCheckpointId(Checkpoint->GetCheckpointId());
        }
    }
}

void AMEOGameMode::SpawnLootItemsAtLocation(const FVector& DropLocation, const TArray<FMEOInventoryItemInstance>& DroppedItems)
{
    UWorld* World = GetWorld();
    if (!World||DroppedItems.IsEmpty())
    {
        return;
    }
    UClass* SpawnClass = LootItemActorClass ? LootItemActorClass.Get() : AMEOLootItemActor::StaticClass();

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    for (const FMEOInventoryItemInstance& RawItem : DroppedItems)
    {
        FMEOInventoryItemInstance SpawnItem = RawItem;
        if (!SpawnItem.InstanceId.IsValid())
        {
            SpawnItem.InstanceId = FGuid::NewGuid();
        }

        if (AMEOLootItemActor* LootActor = World->SpawnActor<AMEOLootItemActor>(SpawnClass, DropLocation, FRotator::ZeroRotator, SpawnParams))
        {
            LootActor->InitializeLootItem(SpawnItem, DropLocation);
        }
    }
}

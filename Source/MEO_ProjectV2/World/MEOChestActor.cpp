// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/World/MEOChestActor.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerController.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "MEO_ProjectV2/SaveGame/MEOGameInstance.h"
#include "MEO_ProjectV2/SubSystem/MEOMapManagerSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "MEO_ProjectV2/SubSystem/MEODropSubsystem.h"
#include "Engine/DataTable.h"

// Sets default values
AMEOChestActor::AMEOChestActor()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    SetRootComponent(SceneRoot);

    ChestMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ChestMesh"));
    ChestMesh->SetupAttachment(SceneRoot);
    ChestMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    ChestMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

// Called when the game starts or when spawned
void AMEOChestActor::BeginPlay()
{
	Super::BeginPlay();

    //  서버에서 스냅샷 복원
    if (HasAuthority())
    {
        if (UMEOGameInstance* MEOGI = GetGameInstance<UMEOGameInstance>())
        {
            if (UMEOMapManagerSubsystem* MapSub = MEOGI->GetSubsystem<UMEOMapManagerSubsystem>())
            {
                FMEOInteractableSnapshot SavedState;
                if (MapSub->GetInteractableState(GetEffectiveSnapshotId(), SavedState))
                {
                    bIsOpened = SavedState.bOpened;
                }
            }
        }
    }
    if (HasAuthority() && bUseRarityDefaultLootBonus)
    {
        ApplyRarityDefaults();
    }

    ApplyChestState();
    ApplyRarityVisuals();
}

void AMEOChestActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AMEOChestActor, bIsOpened);
    DOREPLIFETIME(AMEOChestActor, ChestRarity);
}

bool AMEOChestActor::Interact_Implementation(APlayerController* Interactor)
{
    if (!HasAuthority() || bIsOpened)
    {
        return false;
    }

    const AMEOPlayerController* MEOPC = Cast<AMEOPlayerController>(Interactor);
    const APawn* CombatPawn = MEOPC ? MEOPC->GetControlledCombatCharacter() : nullptr;
    if (!IsValid(CombatPawn))
    {
        return false;
    }

    const UMEOStatComponent* StatComp = CombatPawn->FindComponentByClass<UMEOStatComponent>();
    if (!StatComp || StatComp->isDead())
    {
        return false;
    }

    bIsOpened = true;
    ApplyChestState();

    //  스냅샷 상태 저장
    if (UMEOGameInstance* GI = GetGameInstance<UMEOGameInstance>())
    {
        if (UMEOMapManagerSubsystem* MapSub = GI->GetSubsystem<UMEOMapManagerSubsystem>())
        {
            FMEOInteractableSnapshot State;
            State.bOpened = true;
            MapSub->SaveInteractableState(GetEffectiveSnapshotId(), State);
        }
    }

    SpawnChestLoot(CombatPawn);
    BP_OnChestOpened(Interactor);
    return true;
}

bool AMEOChestActor::CanInteract_Implementation(const APlayerController* Interactor) const
{
    if (bIsOpened)
    {
        return false;
    }

    const AMEOPlayerController* MEOPC = Cast<AMEOPlayerController>(Interactor);
    const APawn* CombatPawn = MEOPC ? MEOPC->GetControlledCombatCharacter() : nullptr;
    if (!IsValid(CombatPawn))
    {
        return false;
    }

    const UMEOStatComponent* StatComp = CombatPawn->FindComponentByClass<UMEOStatComponent>();
    return StatComp && !StatComp->isDead();
}

float AMEOChestActor::GetInteractRange_Implementation() const
{
    return InteractRange;
}

FText AMEOChestActor::GetInteractPromptText_Implementation() const
{
    return FText::FromString(TEXT("상자 열기"));
}

void AMEOChestActor::OnRep_IsOpened()
{
    ApplyChestState();
}

void AMEOChestActor::OnRep_ChestRarity()
{
    ApplyRarityVisuals();
}

void AMEOChestActor::ApplyChestState()
{
    //  이미 열린 상자는 클릭/호버 대상 제외
    ChestMesh->SetCollisionResponseToChannel(ECC_Visibility, bIsOpened ? ECR_Ignore : ECR_Block);
    BP_OnChestStateApplied(bIsOpened);
}

void AMEOChestActor::ApplyRarityDefaults()
{
    switch (ChestRarity)
    {
    case EMEOItemRarity::Magic:
        BonusIIQ = 0.25f;       // +25%
        BonusIIR = 0.35f;       // +35%
        break;
    case EMEOItemRarity::Rare:
        BonusIIQ = 0.50f;       // +50%
        BonusIIR = 0.75f;       // +75%
        break;
    default:
        BonusIIQ = 0.0f;
        BonusIIR = 0.0f;    
        break;
    }
}

void AMEOChestActor::ApplyRarityVisuals()
{
    BP_OnChestRarityApplied(ChestRarity);
}

void AMEOChestActor::SpawnChestLoot(const APawn* OpenerPawn)
{
    UWorld* World = GetWorld();
    if (!HasAuthority() || !World || !LootDropTable)
    {
        return;
    }

    UMEODropSubsystem* DropSub = World->GetSubsystem<UMEODropSubsystem>();
    if (!DropSub)
    {
        return;
    }

    //  플레이어 IIQ/IIR + 상자 자체 BounusIIQ/BonusIIR 합산
    float TotalIIQ = BonusIIQ;
    float TotalIIR = BonusIIR;
    if (IsValid(OpenerPawn))
    {
        if (const UMEOStatComponent* OpenerStat = OpenerPawn->FindComponentByClass<UMEOStatComponent>())
        {
            TotalIIQ += OpenerStat->GetStatValueByTag(FName("Stat.IIQ.Percent"), 0.0f);
            TotalIIR += OpenerStat->GetStatValueByTag(FName("Stat.IIR.Percent"), 0.0f);
            //  흠 월드 IIQ,IIR은 안받나?경로석 모디파이어할때 들어가긴 할텐데..?
            //  아닌가? 이미 BonusIIQ,BonusIIR 자체가 모디파이어 되있는 놈인가? 아니면 OpenerStat에 이미 계산되있나?
            //  검토 해봐야겠다.
        }
    }

    UMEOMapManagerSubsystem* MapSub = nullptr;
    if (UGameInstance* GI = World->GetGameInstance())
    {
        MapSub = GI->GetSubsystem<UMEOMapManagerSubsystem>();
    }

    const FMEOLootGenerationContext LootCtx = MapSub
        ? MapSub->BuildLootContextForCurrentZone(TotalIIQ, TotalIIR)
        : FMEOLootGenerationContext{ 1,TotalIIQ,TotalIIR };
    //  아 맵이 가진 IIQ와 IIR은 여기서 합쳐지는건가?
    //  아니면 에초에 맵에 IIQ나 IIR이 없다고 설계했엇나?경로석 모디파이어를 넣을거기 때문에 그건 아닐거고.
    //  -> BuildLootContextForCurrentZone(TotalIIQ, TotalIIR) 내부에서 CurrentMapData.BonusItemQuantity/Rarity와 합산되므로, 경로석 모디파이어는 거기서 자동으로 합쳐집니다

    TArray<FMEOLootTableEntry> TableEntries;
    for (const FName& RowName : LootDropTable->GetRowNames())
    {
        if (const FMEOLootTableEntry* Entry = LootDropTable->FindRow<FMEOLootTableEntry>(RowName, TEXT("ChestLoot")))
        {
            TableEntries.Add(*Entry);
        }
    }

    if (TableEntries.Num() == 0)
    {
        return;
    }

    const TArray<FMEOInventoryItemInstance> DroppedItems = DropSub->GenerateLootDrops(
        TableEntries,
        LootCtx,
        BaseDropRolls,
        ItemBaseDataTable,
        AffixDataTable
    );

    if (DroppedItems.Num() > 0)
    {
        const FVector BaseDropLoc = GetActorLocation() + (GetActorForwardVector() * LootDropForwardOffset);
        //  만약 상자의 정면 방향이 아니라 플레이어가 선 쪽으로 떨어지게 하고 싶으시면
        //  GetActorForwardVector() 대신 (OpenerPawn->GetActorLocation() - GetActorLocation()).GetSafeNormal2D()로 바꾸면됨
        const FVector2D RandOffset2D = FMath::RandPointInCircle(LootDropRandomRadius);
        const FVector FinalDropLoc = BaseDropLoc + FVector(RandOffset2D.X, RandOffset2D.Y, 0.0f);

        OnChestLootDropped.Broadcast(this, FinalDropLoc, DroppedItems);
    }
}

FName AMEOChestActor::GetEffectiveSnapshotId() const
{
    return SnapshotId.IsNone() ? GetFName() : SnapshotId;
}

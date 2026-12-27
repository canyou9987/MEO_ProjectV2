// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/World/MEOLootItemActor.h"
#include "MEO_ProjectV2/Character/MEOPlayerCharacter.h"
#include "MEO_ProjectV2/Component/MEOInventoryComponent.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerController.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "TimerManager.h"

// Sets default values
AMEOLootItemActor::AMEOLootItemActor()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicateMovement(true);

    //  1. 마우스 커서 클릭(Visibility 채널) 및 근접 감지용 충돌 구초
    InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
    InteractionSphere->InitSphereRadius(48.0f);
    InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    InteractionSphere->SetCollisionObjectType(ECC_WorldDynamic);
    InteractionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
    InteractionSphere->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    InteractionSphere->SetCollisionResponseToChannel(ECC_Pawn,ECR_Overlap);
    RootComponent = InteractionSphere;

    //  2. 바닥에 놓이는 기본 메시 컴포넌트
    ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMesh"));
    ItemMesh->SetupAttachment(RootComponent);
    ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

// Called when the game starts or when spawned
void AMEOLootItemActor::BeginPlay()
{
	Super::BeginPlay();

    if (HasAuthority())
    {
        if (UWorld* World = GetWorld())
        {
            World->GetTimerManager().SetTimer(
                TimerHandle_AutoDespawn,
                this,
                &AMEOLootItemActor::HandleAutoDespawn,
                FMath::Max(10.0f, AutoDespawnLifeSpan),
                false
            );
        }
    }
	
}

void AMEOLootItemActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(TimerHandle_AutoDespawn);
    }

    Super::EndPlay(EndPlayReason);
}

void AMEOLootItemActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AMEOLootItemActor, ItemInstance);
}

void AMEOLootItemActor::InitializeLootItem(const FMEOInventoryItemInstance& InItemInstance, const FVector& DropOrigin, bool bApplyScatter)
{
    if (!HasAuthority())
    {
        return;
    }

    ItemInstance = InItemInstance;

    FVector FinalLocation = DropOrigin;
    if (bApplyScatter)
    {
        const FVector2D RandOffest2D = FMath::RandPointInCircle(DropScatterRadius);
        FinalLocation += FVector(RandOffest2D.X, RandOffest2D.Y, 0.0f);
    }
    SetActorLocation(FinalLocation);

    //  리슨 서버(호스트) 로컬 시각화 즉시 갱신
    OnRep_ItemInstance();
}

bool AMEOLootItemActor::TryPickupByPlayer(AMEOPlayerCharacter* PickerPlayer)
{
    //  살아 있는 플레이어가 있고 아직 아이템을 줍지 않았는가?
    if (!HasAuthority() || bIsPickedUp || !IsValid(PickerPlayer) || PickerPlayer->IsCharacterDead())
    {
        return false;
    }

    //  1. 서버 기준 픽업 사기러 검증 (원거리 패킷 변조 줍기 방지)
    const float Dist2D = FVector::Dist2D(GetActorLocation(), PickerPlayer->GetActorLocation());
    if (Dist2D > MaxPickupDistance)
    {
        return false;
    }

    //  2. 플레이어 2D 격자 인벤토리에 빈 공간이 있는지 확인 후 삽입
    UMEOInventoryComponent* InvComp = PickerPlayer->GetInventoryComponent();
    if (!InvComp)
    {
        return false;
    }

    if (InvComp->TryAddItem(ItemInstance))
    {
        bIsPickedUp = true;
        Destroy();
        return true;
    }

    return false;
}

bool AMEOLootItemActor::Interact_Implementation(APlayerController* Interactor)
{
    AMEOPlayerController* MEOPC = Cast<AMEOPlayerController>(Interactor);
    AMEOPlayerCharacter* PickerPlayer = MEOPC ? Cast<AMEOPlayerCharacter>(MEOPC->GetControlledCombatCharacter()) : nullptr;
    return TryPickupByPlayer(PickerPlayer);
}

bool AMEOLootItemActor::CanInteract_Implementation(const APlayerController* Interactor) const
{
    return !bIsPickedUp && IsValid(Interactor);
}

float AMEOLootItemActor::GetInteractRange_Implementation() const
{
    return MaxPickupDistance;
}

FText AMEOLootItemActor::GetInteractPromptText_Implementation() const
{
    return FText::FromName(ItemInstance.ItemBaseRowName);
}

void AMEOLootItemActor::OnRep_ItemInstance()
{
    OnLootItemInitialized.Broadcast(ItemInstance);
    BP_OnLootVisualUpdated(ItemInstance);
}

void AMEOLootItemActor::HandleAutoDespawn()
{
    if (HasAuthority() && !bIsPickedUp)
    {
        Destroy();
    }
}




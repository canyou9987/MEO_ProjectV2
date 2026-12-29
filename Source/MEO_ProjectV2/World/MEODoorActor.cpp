// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/World/MEODoorActor.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerController.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "MEO_ProjectV2/SaveGame/MEOGameInstance.h"
#include "MEO_ProjectV2/SubSystem/MEOMapManagerSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"

// Sets default values
AMEODoorActor::AMEODoorActor()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    SetRootComponent(SceneRoot);

    DoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorMesh"));
    DoorMesh->SetupAttachment(SceneRoot);
    DoorMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    DoorMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

// Called when the game starts or when spawned
void AMEODoorActor::BeginPlay()
{
	Super::BeginPlay();

    //  서버에서 스냅샷 복원
    if (HasAuthority())
    {
        if (UMEOGameInstance* GI = GetGameInstance<UMEOGameInstance>())
        {
            if (UMEOMapManagerSubsystem* MapSub = GI->GetSubsystem<UMEOMapManagerSubsystem>())
            {
                FMEOInteractableSnapshot SavedState;
                if (MapSub->GetInteractableState(GetEffectiveSnapshotId(), SavedState))
                {
                    bIsOpen = SavedState.bOpened;
                }
            }
        }
    }

    ApplyDoorState();
}

void AMEODoorActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AMEODoorActor, bIsOpen);
}

bool AMEODoorActor::Interact_Implementation(APlayerController* Interactor)
{
    if (!HasAuthority() || (!bCanClose && bIsOpen))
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

    bIsOpen = !bIsOpen;
    ApplyDoorState();

    //  스냅샷 상태 저장
    if (UMEOGameInstance* GI = GetGameInstance<UMEOGameInstance>())
    {
        if (UMEOMapManagerSubsystem* MapSub = GI->GetSubsystem<UMEOMapManagerSubsystem>())
        {
            FMEOInteractableSnapshot State;
            State.bOpened = bIsOpen;
            MapSub->SaveInteractableState(GetEffectiveSnapshotId(), State);
        }
    }

    return true;
}

bool AMEODoorActor::CanInteract_Implementation(const APlayerController* Interactor) const
{
    if (!bCanClose && bIsOpen)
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

float AMEODoorActor::GetInteractRange_Implementation() const
{
    return InteractRange;
}

FText AMEODoorActor::GetInteractPromptText_Implementation() const
{
    return bIsOpen ? FText::FromString(TEXT("문 닫기")) : FText::FromString(TEXT("문 열기"));
}

void AMEODoorActor::OnRep_IsOpen()
{
    ApplyDoorState();
}

void AMEODoorActor::ApplyDoorState()
{
    //  열리면 이동/시야 통과, 닫히면 차단
    if (bIsOpen)
    {
        DoorMesh->SetCollisionEnabled(bCanClose ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
        DoorMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
        DoorMesh->SetCollisionResponseToChannel(ECC_Visibility, bCanClose ? ECR_Block : ECR_Ignore);
    }
    else
    {
        DoorMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        DoorMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
        DoorMesh->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    }

    BP_OnDoorStateChanged(bIsOpen);
}

FName AMEODoorActor::GetEffectiveSnapshotId() const
{
    return SnapshotId.IsNone()?GetFName() : SnapshotId;
}

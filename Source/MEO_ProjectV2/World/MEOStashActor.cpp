// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/World/MEOStashActor.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerController.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "Components/StaticMeshComponent.h"

// Sets default values
AMEOStashActor::AMEOStashActor()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    SetRootComponent(SceneRoot);

    StashMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StashMesh"));
    StashMesh->SetupAttachment(SceneRoot);
    StashMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    StashMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

bool AMEOStashActor::Interact_Implementation(APlayerController* Interactor)
{
    if (!HasAuthority())
    {
        return false;
    }

    AMEOPlayerController* MEOPC = Cast<AMEOPlayerController>(Interactor);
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

    //  추후 PlayerController에 Client_OpenStashUI() RPC 추가 시 여기서 호출
    MEOPC->Client_OpenStashUI();
    BP_OnStashOpened(Interactor);
    return true;
}

bool AMEOStashActor::CanInteract_Implementation(const APlayerController* Interactor) const
{
    const AMEOPlayerController* MEOPC = Cast<AMEOPlayerController>(Interactor);
    const APawn* CombatPawn = MEOPC ? MEOPC->GetControlledCombatCharacter() : nullptr;

    if (!IsValid(CombatPawn))
    {
        return false;
    }

    const UMEOStatComponent* StatComp = CombatPawn->FindComponentByClass<UMEOStatComponent>();
    return StatComp && !StatComp->isDead();
}

float AMEOStashActor::GetInteractRange_Implementation() const
{
    return InteractRange;
}

FText AMEOStashActor::GetInteractPromptText_Implementation() const
{
    return FText::FromString(TEXT("창고 열기"));
}

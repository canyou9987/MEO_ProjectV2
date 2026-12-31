// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/World/MEOWellActor.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerController.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "Components/StaticMeshComponent.h"

// Sets default values
AMEOWellActor::AMEOWellActor()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    SetRootComponent(SceneRoot);

    WellMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WellMesh"));
    WellMesh->SetupAttachment(SceneRoot);
    WellMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    WellMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

bool AMEOWellActor::Interact_Implementation(APlayerController* Interactor)
{
    if (!HasAuthority())
    {
        return false;
    }

    AMEOPlayerController* MEOPC = Cast<AMEOPlayerController>(Interactor);
    APawn* CombatPawn = MEOPC ? MEOPC->GetControlledCombatCharacter() : nullptr;
    if (!IsValid(CombatPawn))
    {
        return false;
    }

    UMEOStatComponent* StatComp = CombatPawn->GetComponentByClass<UMEOStatComponent>();
    if (!StatComp || StatComp->isDead())
    {
        return false;
    }

    //  우물이 힐을 시키는게 아닌,스텟 컴포넌트 한테 풀피로 체워라 시킨다.
    StatComp->FillResourcesToMax();
    BP_OnWellUsed(Interactor);
    return true;
}

bool AMEOWellActor::CanInteract_Implementation(const APlayerController* Interactor) const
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

float AMEOWellActor::GetInteractRange_Implementation() const
{
    return InteractRange;
}

FText AMEOWellActor::GetInteractPromptText_Implementation() const
{
    return FText::FromString(TEXT("우물 (회복)"));
}

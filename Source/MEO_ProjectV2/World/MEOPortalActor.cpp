// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/World/MEOPortalActor.h"
#include "MEO_ProjectV2/GameMode/MEOGameMode.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerState.h"
#include "MEO_ProjectV2/SaveGame/MEOGameInstance.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

// Sets default values
AMEOPortalActor::AMEOPortalActor()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    SetRootComponent(SceneRoot);

    PortalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortalMesh"));
    PortalMesh->SetupAttachment(SceneRoot);
    //  마우스 커서 (GetActorUnderCursor)에 잡히도록 c 응답 보장
    PortalMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    PortalMesh->SetCollisionResponseToAllChannels(ECR_Ignore);              //  모두 무시 처리하고
    PortalMesh->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);    //  그중에서 ECC_Visibility만 Block으로 킴
}

bool AMEOPortalActor::Interact_Implementation(APlayerController* Interactor)
{
    UWorld* World = GetWorld();
    if (!World || !IsValid(Interactor) || TargetLevelName.IsNone())
    {
        return false;
    }

    //UE_LOG(LogTemp, Warning, TEXT("[Portal] Interact 호출됨. Target=%s, Consume=%d"),
    //    *TargetLevelName.ToString(), bConsumePortalOnEnter ? 1 : 0);

    if (AMEOGameMode* GM = World->GetAuthGameMode<AMEOGameMode>())
    {
        if (bConsumePortalOnEnter)
        {
            if (!GM->RequestPortalUse(Interactor))
            {
                return false;
            }
        }

        //  입장/복귀 여부와 무관 하게 OpenLevel 직전 항상 최신 캐릭터 상태 회수 + 저장
        GM->SavePlayerProgressBeforeTravel(Interactor);
    }
    else if (UMEOGameInstance* GI = World->GetGameInstance<UMEOGameInstance>())
    {
        if (AMEOPlayerState* PS = Interactor->GetPlayerState<AMEOPlayerState>())
        {
            GI->SaveCharacterDataToSlot(GI->DefaultSaveSlotName, PS);
        }
    }

    UGameplayStatics::OpenLevel(this, TargetLevelName);
    return true;

    //  흠 언젠간 로딩창을 만들고 싶다......
}

void AMEOPortalActor::InitializePortal(FName InTargetLevelName, bool bInConsumePortalOnEnter)
{
    TargetLevelName = InTargetLevelName;
    bConsumePortalOnEnter = bInConsumePortalOnEnter;
}

bool AMEOPortalActor::CanInteract_Implementation(const APlayerController* Interactor) const
{
    return IsValid(Interactor)&&!TargetLevelName.IsNone();
}

float AMEOPortalActor::GetInteractRange_Implementation() const
{
    return InteractRange;
}

FText AMEOPortalActor::GetInteractPromptText_Implementation() const
{
    return bConsumePortalOnEnter
        ? FText::FromString(TEXT("맵 입장"))
        : FText::FromString(TEXT("은신처 복귀"));
}

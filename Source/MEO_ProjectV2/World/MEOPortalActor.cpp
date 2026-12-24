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

bool AMEOPortalActor::Interact(APlayerController* Interactor)
{
    UWorld* World = GetWorld();
    if (!World || !IsValid(Interactor) || TargetLevelName.IsNone())
    {
        return false;
    }

    //UE_LOG(LogTemp, Warning, TEXT("[Portal] Interact 호출됨. Target=%s, Consume=%d"),
    //    *TargetLevelName.ToString(), bConsumePortalOnEnter ? 1 : 0);

    if (bConsumePortalOnEnter)
    {
        //  전투맵 입장: 포탈 1회 차감 + PlayerState 백업 (MEOGameMode::RequestPortalUse 내부 처리)
        if (AMEOGameMode* GM = World->GetAuthGameMode<AMEOGameMode>())
        {
            if (!GM->RequestPortalUse(Interactor))
            {
                //UE_LOG(LogTemp, Error, TEXT("[Portal] RequestPortalUse 반환값 false!"));
                return false;
            }
        }
    }
    else
    {
        //  은신처 복귀 : 포탈 차감 없이 현재 PlayerState만 GameInstance/디스크 백업
        if (UMEOGameInstance* GI = World->GetGameInstance<UMEOGameInstance>())
        {
            if (AMEOPlayerState* PS = Interactor->GetPlayerState<AMEOPlayerState>())
            {
                GI->SaveCharacterDataToSlot(GI->DefaultSaveSlotName, PS);
            }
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

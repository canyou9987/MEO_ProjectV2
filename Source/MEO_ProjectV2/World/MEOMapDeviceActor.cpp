// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/World/MEOMapDeviceActor.h"
#include "MEO_ProjectV2/World/MEOPortalActor.h"
#include "Components/StaticMeshComponent.h"
#include "MEO_ProjectV2/SubSystem/MEOMapManagerSubsystem.h"
#include "MEO_ProjectV2/SaveGame/MEOGameInstance.h"
#include "Engine/World.h"

// Sets default values
AMEOMapDeviceActor::AMEOMapDeviceActor()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    SetRootComponent(SceneRoot);

    DeviceMesh=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DeviceMesh"));
    DeviceMesh->SetupAttachment(SceneRoot);
    DeviceMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

    //  그래도 지도 "장치"라서 Ignore 박으면 어색할거 같은데?
    //DeviceMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
    DeviceMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

void AMEOMapDeviceActor::BeginPlay()
{
    Super::BeginPlay();

    if (!HasAuthority())
    {
        return;
    }

    if (UMEOGameInstance* GI = GetGameInstance<UMEOGameInstance>())
    {
        if (UMEOMapManagerSubsystem* MapSub = GI->GetSubsystem<UMEOMapManagerSubsystem>())
        {
            if (MapSub->HasValidActiveInstance())
            {
                const FName TargetLevel = MapSub->GetActiveTargetLevelName().IsNone()
                    ? FName("L_CombatMap")
                    : MapSub->GetActiveTargetLevelName();

                SpawnCircularPortals(TargetLevel, MapSub->GetRemainingPortals());
            }
        }
    }
}

bool AMEOMapDeviceActor::Interact_Implementation(APlayerController* Interactor)
{
    if (!IsValid(Interactor))
    {
        return false;
    }

    BP_OnInteracted(Interactor);

    return true;
}

bool AMEOMapDeviceActor::CanInteract_Implementation(const APlayerController* Interactor) const
{
    return IsValid(Interactor);
}

float AMEOMapDeviceActor::GetInteractRange_Implementation() const
{
    return InteractRange;
}

FText AMEOMapDeviceActor::GetInteractPromptText_Implementation() const
{
    return FText::FromString(TEXT("맵 장치"));
}


void AMEOMapDeviceActor::SpawnCircularPortals(FName TargetLevelName, int32 PortalCount)
{
    UWorld* World = GetWorld();
    if (!World || !HasAuthority() || PortalCount <= 0)
    {
        return;
    }

    ClearSpawnedPortals();

    UClass* SpawnClass = PortalActorClass ? PortalActorClass.Get() : AMEOPortalActor::StaticClass();
    const FVector CurrentLoc = GetActorLocation();
    const float AngleStepRad = (2.0f * PI) / static_cast<float>(PortalCount);

    FActorSpawnParameters SpawnParmas;
    SpawnParmas.Owner = this;
    SpawnParmas.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    for (int32 i = 0; i < PortalCount; ++i)
    {
        const float AngleRad = AngleStepRad * static_cast<float>(i);
        const FVector Offset(
            FMath::Cos(AngleRad) * PortalSpawnRadius,
            FMath::Sin(AngleRad) * PortalSpawnRadius,
            PortalSpawnHeightOffset
        );

        const FVector SpawnLoc = CurrentLoc + Offset;
        const FRotator FacingRot = (CurrentLoc - SpawnLoc).Rotation();

        if (AMEOPortalActor* Portal = World->SpawnActor<AMEOPortalActor>(SpawnClass, SpawnLoc, FacingRot, SpawnParmas))
        {
            //  입장 시에는 차감하지 않고, HandlePlayerDeath에서만 차감으로 변경
            Portal->InitializePortal(TargetLevelName, false);
            SpawnedPortals.Add(Portal);
        }
    }

    //  목적지 이름이 정확히 저장하기 위한 방어 코드
    if (UMEOGameInstance* GI = GetGameInstance<UMEOGameInstance>())
    {
        if (UMEOMapManagerSubsystem* MapSub = GI->GetSubsystem<UMEOMapManagerSubsystem>())
        {
            MapSub->SetActiveTargetLevelName(TargetLevelName);
        }
    }
}

void AMEOMapDeviceActor::ClearSpawnedPortals()
{
    for (AMEOPortalActor* Portal : SpawnedPortals)
    {
        if (IsValid(Portal))
        {
            Portal->Destroy();
        }
    }
    SpawnedPortals.Empty();
}

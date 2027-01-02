// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/World/MEOCheckpointActor.h"
#include "MEO_ProjectV2/Character/MEOPlayerCharacter.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "MEO_ProjectV2/SaveGame/MEOGameInstance.h"
#include "MEO_ProjectV2/SubSystem/MEOMapManagerSubsystem.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"

// Sets default values
AMEOCheckpointActor::AMEOCheckpointActor()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    SetRootComponent(SceneRoot);

    BaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMesh"));
    BaseMesh->SetupAttachment(SceneRoot);
    //  커서 트레이스(ECC_Visibility)에 걸리도록 Block 유지
    BaseMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

    StatusLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("StatusLight"));
    StatusLight->SetupAttachment(SceneRoot);
    StatusLight->SetRelativeLocation(FVector(0.0f, 0.0f, 160.0f));
    StatusLight->SetIntensity(3000.0f);
    StatusLight->SetAttenuationRadius(350.0f);
    //  흠....초기 쓰더라도 초기값을 줄이고 체크포인트 찍으면 그때 밝아지는게 맞는거 같은데?

    TeleportPoint = CreateDefaultSubobject<USceneComponent>(TEXT("TeleportPoint"));
    TeleportPoint->SetupAttachment(SceneRoot);
    TeleportPoint->SetRelativeLocation(FVector(150.0f, 0.0f, 90.0f));

    ActivationTrigger = CreateDefaultSubobject<USphereComponent>(TEXT("ActivationTrigger"));
    ActivationTrigger->SetupAttachment(RootComponent);
    ActivationTrigger->SetSphereRadius(ActivateRadius);
    ActivationTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    ActivationTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
    ActivationTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
}

bool AMEOCheckpointActor::CanInteract_Implementation(const APlayerController* InteractingPC) const
{
    //  이미 활성화된 체크포인트는 재활성화 불가 (추후 빠른 이동 UI 열기로 확장 가능)
    return IsValid(InteractingPC) && bIsActivated;

    //  빠른 이동 UI에서 체크포인트를 "표시"할지는 IsActivated()로 검사 예정
}

float AMEOCheckpointActor::GetInteractRange_Implementation() const
{
    return InteractRange;
}

bool AMEOCheckpointActor::Interact_Implementation(APlayerController* InteractingPC)
{
    // TODO: 활성화된 체크포인트 클릭 시 빠른 이동(웨이포인트) UI 오픈

    return true;
}

FText AMEOCheckpointActor::GetInteractPromptText_Implementation() const
{
    return FText::FromString(TEXT("체크포인트"));
}

FTransform AMEOCheckpointActor::GetTeleportTransform() const
{
    return TeleportPoint ? TeleportPoint->GetComponentTransform() : GetActorTransform();
}

void AMEOCheckpointActor::SetActiveFromSnapshot(bool bInActivated)
{
    if (bIsActivated == bInActivated)
    {
        return;
    }

    bIsActivated = bInActivated;
    UpdateVisual();
}

// Called when the game starts or when spawned
void AMEOCheckpointActor::BeginPlay()
{
	Super::BeginPlay();

    //  인스턴스 ID가 비어 있으면 액터 이름을 폴백 ID로 사용
    if (CheckpointId.IsNone())
    {
        CheckpointId = GetFName();
    }

    if (ActivationTrigger)
    {
        ActivationTrigger->SetSphereRadius(ActivateRadius);
        ActivationTrigger->OnComponentBeginOverlap.AddDynamic(this, &AMEOCheckpointActor::OnComponentBeginOverlap);
    }
    //  서버에서 스냅샷 복원
    if (HasAuthority())
    {
        if (UMEOGameInstance* MEOGI = GetGameInstance<UMEOGameInstance>())
        {
            if (UMEOMapManagerSubsystem* MapSub = MEOGI->GetSubsystem<UMEOMapManagerSubsystem>())
            {
                FMEOInteractableSnapshot SavedStae;
                //  CheckpointId를 SavedStae에 조회
                if (MapSub->GetInteractableState(CheckpointId, SavedStae))
                {
                    //  저장된 체크포인트 상태를 복원
                    bIsActivated = SavedStae.bActivated;
                }
            }
        }
    }

    UpdateVisual();
}

void AMEOCheckpointActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AMEOCheckpointActor, bIsActivated);
}

void AMEOCheckpointActor::OnRep_IsActivated()
{
    UpdateVisual();
}

void AMEOCheckpointActor::UpdateVisual()
{
    if (StatusLight)
    {
        StatusLight->SetLightColor(bIsActivated ? ActiveLightColor : InactiveLightColor);
        StatusLight->SetIntensity(bIsActivated ? 6000.0f : 1500.0f);
    }

    BP_OnActivationVisualChanged(bIsActivated);
}

void AMEOCheckpointActor::OnComponentBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
    if (!HasAuthority())
    {
        return;
    }

    AMEOPlayerCharacter* PlayerChar = Cast<AMEOPlayerCharacter>(OtherActor);
    if (!PlayerChar)
    {
        return;
    }

    // 1. 최초 활성화일 때만 불 켜기 + 회복 + 스냅샷 bActivated 저장
    if (!bIsActivated)
    {
        bIsActivated = true;
        UpdateVisual();

        if (UMEOStatComponent* StatComp = PlayerChar->GetStatComponent())
        {
            //  플레이어가 가진 StatComp를 통해 회복
            StatComp->FillResourcesToMax();
        }

        if (UMEOGameInstance* MEOGI = GetGameInstance<UMEOGameInstance>())
        {
            if (UMEOMapManagerSubsystem* MapSub = MEOGI->GetSubsystem<UMEOMapManagerSubsystem>())
            {
                //  체크포인트가 UMEOMapManagerSubsystem의 현상태 저장함수 호출
                FMEOInteractableSnapshot State;
                State.bActivated = true;
                MapSub->SaveInteractableState(CheckpointId, State);
            }
        }
    }

    // 2. 최초/재방문 상관없이 항상 마지막 방문 체크포인트로 갱신
    // (기존 Broadcast를 그대로 쓰거나, 나중에 LastCheckpointId 저장 로직을 여기에 연결)
    OnCheckpointActivated.Broadcast(this);
}


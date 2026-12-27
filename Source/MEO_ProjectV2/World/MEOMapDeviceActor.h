// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MEO_ProjectV2/Interface/MEOInteractableInterface.h"
#include "MEOMapDeviceActor.generated.h"

class UStaticMeshComponent;
class AMEOPortalActor;
class APlayerController;

UCLASS()
class MEO_PROJECTV2_API AMEOMapDeviceActor : public AActor, public IMEOInteractableInterface
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AMEOMapDeviceActor();

    virtual void BeginPlay() override;

    // IMEOInteractableInterface 구현
    virtual bool Interact_Implementation(APlayerController* Interactor) override;
    virtual bool CanInteract_Implementation(const APlayerController* Interactor) const override;
    virtual float GetInteractRange_Implementation() const override;
    virtual FText GetInteractPromptText_Implementation() const override;

    //  경로석 활성화 완료 후 주변 원형 6포탈 스폰
    UFUNCTION(BlueprintCallable, Category = "MEO|MapDevice")
    void SpawnCircularPortals(FName TargetLevelName, int32 PortalCount = 6);

    //  기존 스폰된 포탈 일괄 제거
    UFUNCTION(BlueprintCallable, Category = "MEO|MapDevice")
    void ClearSpawnedPortals();

protected:
    //  추후 BP에서 위젯 열기나 이팩트 연결용
    UFUNCTION(BlueprintImplementableEvent, Category = "MEO|MapDevice")
    void BP_OnInteracted(APlayerController* Interactor);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> SceneRoot = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> DeviceMesh = nullptr;

    //  스폰할 포탈 블루프린트 클래스 (BP_MEOPortal 할당)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|MapDevice")
    TSubclassOf<AMEOPortalActor> PortalActorClass;

    //  장치 중심으로부터 포탈이 배치될 원형 반지름
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|MapDevice")
    float PortalSpawnRadius = 300.0f;

    //  포탈 Z 오프셋 (바닥에 파묻히지 않게 보정)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|MapDevice")
    float PortalSpawnHeightOffset = 0.0f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "MEO|MapDevice")
    TArray<TObjectPtr<AMEOPortalActor>> SpawnedPortals;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|MapDevice")
    float InteractRange = 300.0f;
};

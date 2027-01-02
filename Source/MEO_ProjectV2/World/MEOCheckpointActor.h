// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MEO_ProjectV2/Interface/MEOInteractableInterface.h"
#include "MEOCheckpointActor.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
//  직접 조명을 박아도 되긴하는데,그냥 밝아지는 부분을 이미시브 처리해서 "메트리얼선에서 "빤짝" 해도 되지않을까?" 생각중.
class USceneComponent;
class APlayerController;
class USphereComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCheckpointActivated, AMEOCheckpointActor*, Checkpoint);

UCLASS()
class MEO_PROJECTV2_API AMEOCheckpointActor : public AActor, public IMEOInteractableInterface
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AMEOCheckpointActor();

    // IMEOInteractableInterface 구현
    virtual bool CanInteract_Implementation(const APlayerController* InteractingPC) const override;
    virtual float GetInteractRange_Implementation() const override;
    virtual bool Interact_Implementation(APlayerController* InteractingPC) override;
    virtual FText GetInteractPromptText_Implementation() const override;

    //  상태 조회 및 스냅샷 복원

    //  체크포인트 ID 조회
    UFUNCTION(BlueprintPure, Category = "MEO|Checkpoint")
    FName GetCheckpointId() const { return CheckpointId; }

    //  체크포인트 활성화 여부 조회
    UFUNCTION(BlueprintPure, Category = "MEO|Checkpoint")
    bool IsActivated() const { return bIsActivated; }

    UFUNCTION(BlueprintPure, Category = "MEO|Checkpoint")
    FTransform GetTeleportTransform() const;

    UFUNCTION(BlueprintCallable, Category = "MEO|Checkpoint")
    void SetActiveFromSnapshot(bool bInActivated);

    UPROPERTY(BlueprintAssignable, Category = "MEO|Checkpoint")
    FOnCheckpointActivated OnCheckpointActivated;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UFUNCTION()
    void OnRep_IsActivated();

    //  활성화 상태에 따른 비주얼(라이트/BP 이벤트 등) 갱신
    UFUNCTION(BlueprintImplementableEvent, Category = "MEO|Checkpoint")
    void BP_OnActivationVisualChanged(bool bNewActivated);
    //  흠 역시 라이트 오바일꺼 같은데 아닌가?

    void UpdateVisual();

    UFUNCTION()
    void OnComponentBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Components")
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Components")
    TObjectPtr<UStaticMeshComponent> BaseMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Components")
    TObjectPtr<UPointLightComponent> StatusLight;

    // 부활 / 체크포인트 이동 시 플레이어가 설 위치
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Components")
    TObjectPtr<USceneComponent> TeleportPoint;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Components")
    TObjectPtr<USphereComponent> ActivationTrigger;

    //  맵 스냅샷 저장용 고유 식별자 (에디터에서 체크포인트마다 다르게 지정)
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "MEO|Checkpoint")
    FName CheckpointId = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|Checkpoint")
    float InteractRange = 250.0f;

    //  활성화 스피어 지름
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|Checkpoint")
    float ActivateRadius = 300.0f;

    UPROPERTY(ReplicatedUsing = OnRep_IsActivated, BlueprintReadOnly, Category = "MEO|Checkpoint")
    bool bIsActivated = false;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Visual")
    FLinearColor InactiveLightColor = FLinearColor(0.25f, 0.3f, 0.4f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Visual")
    FLinearColor ActiveLightColor = FLinearColor(0.15f, 0.85f, 1.0f);




};

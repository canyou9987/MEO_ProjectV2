// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MEO_ProjectV2/Interface/MEOInteractableInterface.h"
#include "MEODoorActor.generated.h"

class UStaticMeshComponent;
class APlayerController;

UCLASS()
class MEO_PROJECTV2_API AMEODoorActor : public AActor, public IMEOInteractableInterface
{
	GENERATED_BODY()
	
public:	
	AMEODoorActor();

    virtual void BeginPlay() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // IMEOInteractableInterface 구현
    virtual bool Interact_Implementation(APlayerController* Interactor) override;
    virtual bool CanInteract_Implementation(const APlayerController* Interactor) const override;
    virtual float GetInteractRange_Implementation() const override;
    virtual FText GetInteractPromptText_Implementation() const override;

    UFUNCTION(BlueprintPure, Category = "MEO|Door")
    bool IsOpen() const { return bIsOpen; }

protected:
    UFUNCTION()
    void OnRep_IsOpen();

    //  콜리전/가시성 및 BP 연출(회전,애니메이션 등) 일괄 반영
    void ApplyDoorState();

    UFUNCTION(BlueprintImplementableEvent, Category = "MEO|Door")
    void BP_OnDoorStateChanged(bool bNewIsOpen);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> SceneRoot = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> DoorMesh = nullptr;

    UPROPERTY(ReplicatedUsing = OnRep_IsOpen,VisibleAnywhere ,BlueprintReadOnly, Category = "MEO|Door")
    bool bIsOpen = false;

    //  true면 닫히면/열렸다 토글 가능,false면 한 번 열리면 계속 열림
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|Door")
    bool bCanClose = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|Door")
    FName SnapshotId = NAME_None;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Door")
    float InteractRange = 280.0f;

private:
    FName GetEffectiveSnapshotId() const;
};

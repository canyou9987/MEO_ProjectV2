// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MEO_ProjectV2/Interface/MEOInteractableInterface.h"
#include "MEOStashActor.generated.h"

class UStaticMeshComponent;
class APlayerController;

UCLASS()
class MEO_PROJECTV2_API AMEOStashActor : public AActor , public IMEOInteractableInterface
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AMEOStashActor();

    // IMEOInteractableInterface 구현
    virtual bool Interact_Implementation(APlayerController* Interactor) override;
    virtual bool CanInteract_Implementation(const APlayerController* Interactor) const override;
    virtual float GetInteractRange_Implementation() const override;
    virtual FText GetInteractPromptText_Implementation() const override;

protected:
	//  클라이언트에서 창고 UI 열기 (PlayerController RPC 또는 HUD 연동용)
    UFUNCTION(BlueprintImplementableEvent, Category = "MEO|Stash")
    void BP_OnStashOpened(APlayerController* Interactor);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> SceneRoot = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> StashMesh = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|Stash")
    float InteractRange = 260.0f;
};

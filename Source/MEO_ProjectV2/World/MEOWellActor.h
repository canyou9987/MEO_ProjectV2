// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MEO_ProjectV2/Interface/MEOInteractableInterface.h"
#include "MEOWellActor.generated.h"

class UStaticMeshComponent;
class APlayerController;

UCLASS()
class MEO_PROJECTV2_API AMEOWellActor : public AActor,public IMEOInteractableInterface
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AMEOWellActor();

    // IMEOInteractableInterface 구현
    virtual bool Interact_Implementation(APlayerController* Interactor) override;
    virtual bool CanInteract_Implementation(const APlayerController* Interactor) const override;
    virtual float GetInteractRange_Implementation() const override;
    virtual FText GetInteractPromptText_Implementation() const override;

protected:
    //  BP에서 회복 이팩트/사운드 연결용 훅
    UFUNCTION(BlueprintImplementableEvent, Category = "MEO|Well")
    void BP_OnWellUsed(APlayerController* Interactor);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> SceneRoot = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> WellMesh = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Well")
    float InteractRange = 280.0f;
};

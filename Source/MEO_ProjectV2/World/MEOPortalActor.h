// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MEOPortalActor.generated.h"

class UStaticMeshComponent;
class APlayerController;

UCLASS()
class MEO_PROJECTV2_API AMEOPortalActor : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AMEOPortalActor();

    //  포탈 클릭(LMB) 상호작용 실행
    UFUNCTION(BlueprintCallable, Category = "MEO|Portal")
    bool Interact(APlayerController* Interactor);

    //  동적 스폰 시 목적지 및 포탈 차감 여부 주입
    UFUNCTION(BlueprintCallable, Category = "MEO|Portal")
    void InitializePortal(FName InTargetLevelName, bool bInConsumePortalOnEnter);

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> SceneRoot = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> PortalMesh = nullptr;

    //  이동할 목적지 레벨 이름 (예: L_CombatMap,L_HideOut)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MEO|Portal")
    FName TargetLevelName = FName("L_CombatMap");

    //  true :  입장 시 포탈 1회 차감 (은신처->전투맵)
    //  false:  차감 없이 복귀만 수행 (전투맵 -> 은신처)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MEO|Portal")
    bool bConsumePortalOnEnter = true;
};

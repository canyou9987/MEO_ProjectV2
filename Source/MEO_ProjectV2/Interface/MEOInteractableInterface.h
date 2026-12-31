// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "MEOInteractableInterface.generated.h"

class APlayerController;


UINTERFACE(MinimalAPI)
class UMEOInteractableInterface : public UInterface
{
	GENERATED_BODY()
};

class MEO_PROJECTV2_API IMEOInteractableInterface
{
	GENERATED_BODY()

public:
    //  서버 권한에서 실제 상호작용 실행 (루팅, 포탈 이동, 우물 획복 등)
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "MEO|Interact")
    bool Interact(APlayerController* Interactor);

    //  현재 상호작용 가능한 상태인지 확인 (예: 이미 주운 아이템이면 false)
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "MEO|Interact")
    bool CanInteract(const APlayerController* Interactor) const;

    //  상호작용 허용 2D 사거리 (cm), LMB 자동 접근 판정에도 사용
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "MEO|Interact")
    float GetInteractRange() const;

    //  UI/호버 표시용 상호작용 텍스트 (선택)
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "MEO|Interact")
    FText GetInteractPromptText() const;
};

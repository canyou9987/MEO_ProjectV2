// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "MEOBTService_UpdateTarget.generated.h"

/**
 * 
 */
UCLASS()
class MEO_PROJECTV2_API UMEOBTService_UpdateTarget : public UBTService
{
	GENERATED_BODY()

public:
    UMEOBTService_UpdateTarget();

protected:
    virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

    //  사거리 판정 여유 오차 (이동 정지 후 미세 거리 오차로 공격이 끊기는 현상 방지)
    UPROPERTY(EditAnywhere, Category = "MEO|AI")
    float AttackRangeBuffer = 25.0f;
};

//  흠 근데 UBTService는 뭐지? BTTask랑 다른건가?

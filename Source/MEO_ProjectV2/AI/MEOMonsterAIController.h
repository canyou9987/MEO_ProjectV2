// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "MEOMonsterAIController.generated.h"

class UBehaviorTree;
class UBlackboardData;

UCLASS()
class MEO_PROJECTV2_API AMEOMonsterAIController : public AAIController
{
	GENERATED_BODY()

public:
    AMEOMonsterAIController();

    //  블랙보드 키 이름 상수 (오타 방지용 SSOT)
    static const FName BBKey_TargetActor;
    static const FName BBKey_TargetLocation;
    static const FName BBKey_IsInAttackRange;

    //  사망 또는 비활성화 시 AI 이동 및 트리 즉시 중단
    UFUNCTION(BlueprintCallable, Category = "MEO|AI")
    void StopMonsterAI(const FString& Reason = TEXT("Stopped"));

protected:
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|AI")
    TObjectPtr<UBehaviorTree> BehaviorTreeAsset = nullptr;
};

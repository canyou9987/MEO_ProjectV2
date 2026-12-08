// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "MEOBTTask_AttackTarget.generated.h"

/**
 * 
 */
UCLASS()
class MEO_PROJECTV2_API UMEOBTTask_AttackTarget : public UBTTaskNode
{
	GENERATED_BODY()

public:
    UMEOBTTask_AttackTarget();

protected:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
};

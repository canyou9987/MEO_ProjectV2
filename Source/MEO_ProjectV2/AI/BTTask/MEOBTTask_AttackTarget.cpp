// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/AI/BTTask/MEOBTTask_AttackTarget.h"
#include "MEO_ProjectV2/AI/MEOMonsterAIController.h"
#include "MEO_ProjectV2/Character/MEOMonsterBase.h"
#include "MEOBTTask_AttackTarget.h"

UMEOBTTask_AttackTarget::UMEOBTTask_AttackTarget()
{
    NodeName = TEXT("MEO Attack Current Target");
}

EBTNodeResult::Type UMEOBTTask_AttackTarget::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    AMEOMonsterAIController* AIController = Cast<AMEOMonsterAIController>(OwnerComp.GetAIOwner());
    if (!AIController)
    {
        return EBTNodeResult::Failed;
    }

    AMEOMonsterBase* Monster = Cast<AMEOMonsterBase>(AIController->GetPawn());
    if (!IsValid(Monster) || Monster->IsCharacterDead())
    {
        return EBTNodeResult::Failed;
    }

    // 공격 시전 중에는 미끄러짐 방지를 위해 이동 정지
    AIController->StopMovement();

    const bool bAttackStarted = Monster->TryAttackCurrentTarget();
    return bAttackStarted ? EBTNodeResult::Succeeded : EBTNodeResult::Failed;
}

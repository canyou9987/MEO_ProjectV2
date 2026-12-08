// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/AI/BTService/MEOBTService_UpdateTarget.h"
#include "MEO_ProjectV2/AI/MEOMonsterAIController.h"
#include "MEO_ProjectV2/Character/MEOMonsterBase.h"
#include "BehaviorTree/BlackboardComponent.h"

UMEOBTService_UpdateTarget::UMEOBTService_UpdateTarget()
{
    NodeName = TEXT("MEO Update Target & Range");
    Interval = 0.25f;
    RandomDeviation = 0.05;
}

void UMEOBTService_UpdateTarget::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

    AMEOMonsterAIController* AIController = Cast<AMEOMonsterAIController>(OwnerComp.GetAIOwner());
    UBlackboardComponent* BBComp = OwnerComp.GetBlackboardComponent();
    if (!AIController || !BBComp)
    {
        return;
    }

    AMEOMonsterBase* Monster = Cast<AMEOMonsterBase>(AIController->GetPawn());
    if (!IsValid(Monster))
    {
        return;
    }

    //  몬스터가 사망했다면 AI 로직 즉시 중단
    if (Monster->IsCharacterDead())
    {
        AIController->StopMonsterAI(TEXT("MonsterDead"));
        return;
    }

    AActor* TargetActor = Monster->FindNearestPlayerTarget();
    if (IsValid(TargetActor))
    {
        const FVector TargetLoc = TargetActor->GetActorLocation();
        const float Dist2D = FVector::Dist2D(Monster->GetActorLocation(), TargetLoc);
        const bool bInAttackRange = (Dist2D <= (Monster->GetAttackRange() + AttackRangeBuffer));

        BBComp->SetValueAsObject(AMEOMonsterAIController::BBKey_TargetActor, TargetActor);
        BBComp->SetValueAsVector(AMEOMonsterAIController::BBKey_TargetLocation, TargetLoc);
        BBComp->SetValueAsBool(AMEOMonsterAIController::BBKey_IsInAttackRange, bInAttackRange);
    }
    else
    {
        BBComp->ClearValue(AMEOMonsterAIController::BBKey_TargetActor);
        BBComp->ClearValue(AMEOMonsterAIController::BBKey_TargetLocation);
        BBComp->SetValueAsBool(AMEOMonsterAIController::BBKey_IsInAttackRange, false);
    }
}

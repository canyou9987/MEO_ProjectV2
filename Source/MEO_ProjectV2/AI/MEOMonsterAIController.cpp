// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/AI/MEOMonsterAIController.h"
#include "MEO_ProjectV2/Character/MEOMonsterBase.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BrainComponent.h"

const FName AMEOMonsterAIController::BBKey_TargetActor(TEXT("TargetActor"));
const FName AMEOMonsterAIController::BBKey_TargetLocation(TEXT("TargetLocation"));
const FName AMEOMonsterAIController::BBKey_IsInAttackRange(TEXT("IsInAttackRange"));

AMEOMonsterAIController::AMEOMonsterAIController()
{
    bAttachToPawn = true;
}

void AMEOMonsterAIController::StopMonsterAI(const FString& Reason)
{
    StopMovement();

    if (UBrainComponent* Brain = GetBrainComponent())
    {
        Brain->StopLogic(Reason);
    }
}

void AMEOMonsterAIController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);

    if (!HasAuthority() || !BehaviorTreeAsset)
    {
        return;
    }

    UBlackboardComponent* BBComp = Blackboard.Get();
    if(BehaviorTreeAsset->BlackboardAsset&& UseBlackboard(BehaviorTreeAsset->BlackboardAsset,BBComp))
    {
        RunBehaviorTree(BehaviorTreeAsset);
    }
}

void AMEOMonsterAIController::OnUnPossess()
{
    StopMonsterAI(TEXT("UnPossessed"));
    Super::OnUnPossess();
}

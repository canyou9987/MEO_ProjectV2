// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MEO_ProjectV2/DataStruct/MEOWorldTypes.h"
#include "MEOQuestSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMEOQuestStateChanged, FName, QuestId, EMEOQuestState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMEOQuestProgressUpdated, const FMEOActiveQuestEntry&, QuestEntry);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMEOQuestRewardGranted, FName, QuestId, const FMEOQuestTableRow&, QuestRewardData);

UCLASS()
class MEO_PROJECTV2_API UMEOQuestSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
    //  퀘스트 데이터 테이블 등록 (게임 시작시/레벨 로드 시 GameMode에서 주입)
    UFUNCTION(BlueprintCallable, Category = "MEO|Quest")
    void SetQuestDataTable(UDataTable* InQuestDataTable);

    //  신규 퀘스트 수락 (선행 조건 및 중복 여부 검증)
    UFUNCTION(BlueprintCallable, Category = "MEO|Quest")
    bool AcceptQuest(FName QuestId);

    //  진행 중인 모든 퀘스트에 이벤트 보고 (몬스터 처치,구역 도달,아이템 획득,경로석 클리어 등)
    UFUNCTION(BlueprintCallable, Category = "MEO|Quest")
    void NotifyQuestEvent(EMEOQuestObjectiveType EventType, FName TargetId, int32 DeltaCount = 1, int32 ContextTier = 1);

    //  목표 달성 완료된 퀘스트(ReadyToTrunIn)의 보상을 수령하고 Completed 상태로 확정
    UFUNCTION(BlueprintCallable, Category = "MEO|Quest")
    bool CompleteAndClaimQuest(FName QuestId);

    //  특정 퀘스트의 현재 상태 조회
    UFUNCTION(BlueprintPure, Category = "MEO|Quest")
    EMEOQuestState GetQuestState(FName QuestId)const;

    //  현재 진행 중이거나 완료 보고 대기 중인 퀘스트 목록 반환 (UI 퀘스트 트래커용)
    UFUNCTION(BlueprintPure, Category = "MEO|Quest")
    TArray<FMEOActiveQuestEntry> GetActiveQuestEntries() const;

    //  세이브 파일 저장용 퀘스트 전체 기록 추출
    UFUNCTION(BlueprintCallable, Category = "MEO|Quest")
    void ExportQuestDataForSave(TArray<FMEOActiveQuestEntry>& OutActiveQuests, TArray<FName>& OutCompletedQuestIds) const;

    //  세이브 파일 로드 시 퀘스트 진행 상태 복원
    UFUNCTION(BlueprintCallable, Category = "MEO|Quest")
    void RestoreQuestDataFromeSave(const TArray<FMEOActiveQuestEntry>& InActiveQuests, const TArray<FName>& InCompletedQuestIds);

    //  델리게이트 이벤트 변수
    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOQuestStateChanged OnQuestStateChanged;

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOQuestProgressUpdated OnQuestProgressUpdated;

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOQuestRewardGranted OnQuestRewardGranted;

private:
    bool ArePrerequisitesMet(const FMEOQuestTableRow& QuestRow) const;
    void EvaluateQuestObjective(FMEOActiveQuestEntry& Entry, const FMEOQuestTableRow& QuestRow);

    UPROPERTY()
    TObjectPtr<UDataTable> QuestDataTable = nullptr;

    //  진행 중(InProgress) 또는 보상 대기(ReadyToTurnIn) 퀘스트 맵
    TMap<FName, FMEOActiveQuestEntry> ActiveQuestsMap;

    //  최종 완료(Completed)된 퀘스트 ID 집합 (선행 퀘스트 검증 및 중복 수락 차단용)
    TSet<FName> CompletedQuestIds;
};

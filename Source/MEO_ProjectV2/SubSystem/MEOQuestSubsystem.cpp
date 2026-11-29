// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/SubSystem/MEOQuestSubsystem.h"
#include "Engine/World.h"

void UMEOQuestSubsystem::SetQuestDataTable(UDataTable* InQuestDataTable)
{
    QuestDataTable = InQuestDataTable;
}

bool UMEOQuestSubsystem::AcceptQuest(FName QuestId)
{
    UWorld* World = GetWorld();
    if (!World || World->GetNetMode() == NM_Client || !QuestDataTable || QuestId.IsNone())
    {
        return false;
    }

    //  이미 완료했거나 현재 진행 중인 퀘스트는 중복 수락 불가
    if (CompletedQuestIds.Contains(QuestId) || ActiveQuestsMap.Contains(QuestId))
    {
        return false;
    }

    //  퀘스트가 없거나 이전 퀘스트가 완료되지 못하면 수락 불가
    const FMEOQuestTableRow* QuestRow = QuestDataTable->FindRow<FMEOQuestTableRow>(QuestId, TEXT("AcceptQuest"));
    if (!QuestRow || !ArePrerequisitesMet(*QuestRow))
    {
        return false;
    }

    //  퀘스트 구조체 작성
    FMEOActiveQuestEntry NewEntry;
    NewEntry.QuestId = QuestId;
    NewEntry.State = EMEOQuestState::InProgress;
    NewEntry.CurrentCounts.Init(0, QuestRow->Objectives.Num());

    //  새롭게 작성된 퀘스트를 각 브로드케스트로 날림
    ActiveQuestsMap.Add(QuestId, NewEntry);
    OnQuestStateChanged.Broadcast(QuestId, EMEOQuestState::InProgress);
    OnQuestProgressUpdated.Broadcast(NewEntry);

    //  목표가 0개인 대화 전용 퀘스트일 경우 즉시 완료 보고 가능 상태로 전이
    EvaluateQuestObjective(ActiveQuestsMap[QuestId],*QuestRow);
    return true;
}

void UMEOQuestSubsystem::NotifyQuestEvent(EMEOQuestObjectiveType EventType, FName TargetId, int32 DeltaCount, int32 ContextTier)
{
    UWorld* World = GetWorld();
    if (!World || World->GetNetMode() == NM_Client || !QuestDataTable || DeltaCount<=0)
    {
        return;
    }
    //  현재 활성화 되있는 퀘스트를 순회해서 찾음
    for (TPair<FName, FMEOActiveQuestEntry>& Pair : ActiveQuestsMap)
    {
        FMEOActiveQuestEntry& Entry = Pair.Value;
        if (Entry.State != EMEOQuestState::InProgress)
        {
            continue;
        }

        const FMEOQuestTableRow* QuestRow = QuestDataTable->FindRow<FMEOQuestTableRow>(Entry.QuestId, TEXT("NotifyQuestEvent"));
        if (!QuestRow)
        {
            continue;
        }

        bool bAnyObjectiveUpdated = false;
        const int32 ObjCount = FMath::Min(QuestRow->Objectives.Num(), Entry.CurrentCounts.Num());   //  퀘스트에 달성해야하는 목록에서 현재 달성 카운트를 저장함

        for (int32 i = 0; i < ObjCount; ++i)
        {
            const FMEOQuestObjectiveDef& ObjDef = QuestRow->Objectives[i];
            if (ObjDef.ObjectiveType != EventType)
            {
                continue;
            }

            //  대상 ID 일치 검사 ("Any"는 모든 대상 허용)
            const bool bTargetMatches = (ObjDef.TargetId == FName("Any") || ObjDef.TargetId == TargetId);
            const bool bTierMatches = (ContextTier >= ObjDef.MinimumTier);

            if(bTargetMatches&&bTierMatches&&Entry.CurrentCounts[i]<ObjDef.RequiredCount)
            {
                Entry.CurrentCounts[i] = FMath::Clamp(Entry.CurrentCounts[i] + DeltaCount, 0, ObjDef.RequiredCount);    //  달성 수치를 갱신함?
                bAnyObjectiveUpdated = true;
            }

        }
        if (bAnyObjectiveUpdated)   //  퀘스트 진행도를 브로드케스트 이벤트로 날림(받는곳은 UI나 캐릭터 예정?)
        {
            OnQuestProgressUpdated.Broadcast(Entry);
            EvaluateQuestObjective(Entry, *QuestRow);
        }
    }
}

bool UMEOQuestSubsystem::CompleteAndClaimQuest(FName QuestId)
{
    UWorld* World = GetWorld();
    if (!World || World->GetNetMode() == NM_Client || !QuestDataTable)
    {
        return false;
    }

    FMEOActiveQuestEntry* FoundedEntry = ActiveQuestsMap.Find(QuestId);
    if (!FoundedEntry || FoundedEntry->State != EMEOQuestState::ReadyToTurnIn)
    {
        return false;
    }

    const FMEOQuestTableRow* QuestRow = QuestDataTable->FindRow<FMEOQuestTableRow>(QuestId, TEXT("CompleteAndClaimQuest"));
    if (!QuestRow)
    {
        return false;
    }

    //  활성 맵에서 제거하고 영구 완료 집합에 등록
    ActiveQuestsMap.Remove(QuestId);
    CompletedQuestIds.Add(QuestId);

    OnQuestStateChanged.Broadcast(QuestId, EMEOQuestState::Completed);
    OnQuestRewardGranted.Broadcast(QuestId, *QuestRow);

    //  퀘스트 보상을 주는건 누가 호출하는거지?
    //  NPC가 줘야하나? CompleteAndClaimQuest()를 호출하는게 NPC 인건가???
    //  근데 그 완료창을 누르는건 플레이어 잖아?
    //  근데 그 완료됬다는 창을 출력하는건 UI고 그 UI가 호출하라고 브로드 케스트하는건 UMEOQuestSubsystem이고
    //  그럼 이걸 관리하는곳은 NPC야? 게임모드야? 아니면 UI자체에서 하는건가???
    //  싹다 아니고 그냥 메니저를 새로 만드나?

    return true;
}

EMEOQuestState UMEOQuestSubsystem::GetQuestState(FName QuestId) const
{
    if (CompletedQuestIds.Contains(QuestId))
    {
        return EMEOQuestState::Completed;
    }

    if (const FMEOActiveQuestEntry* Found = ActiveQuestsMap.Find(QuestId))
    {
        return Found->State;
    }

    if (QuestDataTable)
    {
        if (const FMEOQuestTableRow* QuestRow = QuestDataTable->FindRow<FMEOQuestTableRow>(QuestId, TEXT("GetQuestState")))
        {
            return ArePrerequisitesMet(*QuestRow) ? EMEOQuestState::Available : EMEOQuestState::Locked;
        }
    }
    return EMEOQuestState::Locked;
}

TArray<FMEOActiveQuestEntry> UMEOQuestSubsystem::GetActiveQuestEntries() const
{
    TArray<FMEOActiveQuestEntry> Result;
    ActiveQuestsMap.GenerateValueArray(Result);
    return Result;
}

void UMEOQuestSubsystem::ExportQuestDataForSave(TArray<FMEOActiveQuestEntry>& OutActiveQuests, TArray<FName>& OutCompletedQuestIds) const
{
    ActiveQuestsMap.GenerateValueArray(OutActiveQuests);
    OutCompletedQuestIds = CompletedQuestIds.Array();
}

void UMEOQuestSubsystem::RestoreQuestDataFromeSave(const TArray<FMEOActiveQuestEntry>& InActiveQuests, const TArray<FName>& InCompletedQuestIds)
{
    ActiveQuestsMap.Empty();
    CompletedQuestIds.Empty();

    for (const FName& Completedid : InCompletedQuestIds)
    {
        if (!Completedid.IsNone())
        {
            CompletedQuestIds.Add(Completedid);
          
        }
    }

    for (const FMEOActiveQuestEntry& Entry : InActiveQuests)
    {
        if (!Entry.QuestId.IsNone() && !CompletedQuestIds.Contains(Entry.QuestId))
        {
            ActiveQuestsMap.Add(Entry.QuestId, Entry);
        }
    }
}

bool UMEOQuestSubsystem::ArePrerequisitesMet(const FMEOQuestTableRow& QuestRow) const
{
    for (const FName& PrereqId : QuestRow.PrerequisiteQuestIds)
    {
        if (!PrereqId.IsNone() && !CompletedQuestIds.Contains(PrereqId))
        {
            return false;
        }
    }
    return true;
}

void UMEOQuestSubsystem::EvaluateQuestObjective(FMEOActiveQuestEntry& Entry, const FMEOQuestTableRow& QuestRow)
{
    if (Entry.State != EMEOQuestState::InProgress)
    {
        return;
    }

    const int32 ObjCount = FMath::Min(QuestRow.Objectives.Num(), Entry.CurrentCounts.Num());
    for (int32 i = 0; i < ObjCount; ++i)
    {
        if (Entry.CurrentCounts[i] < QuestRow.Objectives[i].RequiredCount)
        {
            return;
        }
    }
    Entry.State = EMEOQuestState::ReadyToTurnIn;
    OnQuestStateChanged.Broadcast(Entry.QuestId, EMEOQuestState::ReadyToTurnIn);
}

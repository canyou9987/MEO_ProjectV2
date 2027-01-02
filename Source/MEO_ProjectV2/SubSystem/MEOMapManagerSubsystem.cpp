// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/SubSystem/MEOMapManagerSubsystem.h"
#include "Engine/World.h"

bool UMEOMapManagerSubsystem::InitializeWaystoneSession(const FMEOInventoryItemInstance& WaystoneItme, FName MapZoneRowName, int32 WaystoneTier, int32 InitialPortals)
{
    UWorld* World = GetWorld();
    if (!World || World->GetNetMode() == NM_Client || !WaystoneItme.IsValid())
    {
        return false;
    }

    CurrentMapData = FMEOWaystoneMapData();
    CurrentMapData.WaystoneIstanceId = WaystoneItme.InstanceId;
    CurrentMapData.MapZoneRowName = MapZoneRowName;
    CurrentMapData.WaystoneTier = FMath::Clamp(WaystoneTier,1, 16);
    //  티어 1 = 65레벨 부터 티어당 1 레벨씩 상승 (티어 16 = 80레벨) <- 근데 만약 1레벨 시작으로 만든다?? 그러면 (65 ~ 80) -> (1 ~ 15 또는 30 )이 될수도 있다.(아니면 1 ~ 80을하고 1티어당 레벨 구간을 설정해도 되고.....)
    //  (개발 스코프의 문제)
    CurrentMapData.AreaLevel = 64 + CurrentMapData.WaystoneTier;
    CurrentMapData.RemainingPortals = FMath::Max(1, InitialPortals);

    //  경로석에 부여된 접사(Modifiers)를 맵 전역 모디파이어로 변환하고 보상 보너스(IIQ/IIR/PackSize) 집계
    for (const FMEOItemModifierInstance& Mod : WaystoneItme.Modifiers)
    {
        FMEOZoneModifierData ZoneMod;
        ZoneMod.ModifierId = Mod.StatTag;
        ZoneMod.Magnitude = Mod.RolledValue;
        CurrentMapData.ActiveModifiers.Add(ZoneMod);

        if (Mod.StatTag == FName("Map.IIQ"))
        {
            CurrentMapData.BonusItemQuantity += Mod.RolledValue;
        }
        else if (Mod.StatTag == FName("Map.IIR"))
        {
            CurrentMapData.BonusItemRarity += Mod.RolledValue;
        }
        else if (Mod.StatTag == FName("Map.PackSize"))
        {
            CurrentMapData.BonusPackSize += Mod.RolledValue;
        }
    }

    MapProgress = FMEOMapProgressData();    //  이게 무슨말이지? 그냥 초기화 빈데이터로 초기화 한다는말인가?
    /*
    네, 맞습니다. 새 경로석 세션을 열 때 이전 맵의 희귀 몬스터 수·보스 처치 여부 같은 찌꺼기를 기본값(0/false)으로 초기화하는 코드입니다.
    */

    InstanceSnapshot = FMEOMapInstanceSnapshot();
    InstanceSnapshot.TargetLevelName = MapZoneRowName;
    InstanceSnapshot.LastExitUtc = FDateTime::UtcNow();

    SetZoneState(EMEOZoneState::Inprogress);
    OnPortalCountChanged.Broadcast(CurrentMapData.RemainingPortals);

    return true;
}

void UMEOMapManagerSubsystem::RegisterMapObjectives(int32 InTotalRareMonsters, bool bInHasMapBoss)
{
    UWorld* World = GetWorld();
    if (!World || World->GetNetMode() == NM_Client)
    {
        return;
    }

    MapProgress.TotalRareMonsters = FMath::Max(0, InTotalRareMonsters);
    MapProgress.RemainingRareMonsters = MapProgress.TotalRareMonsters;
    MapProgress.bHasMapBoss = bInHasMapBoss;
    MapProgress.bBossDefeated = false;

    OnMapProgressUpdated.Broadcast(MapProgress);
    EvaluateCompletionCondition();
}

void UMEOMapManagerSubsystem::NotifyRareMonsterKilled()
{
    UWorld* World = GetWorld();
    if (!World || World->GetNetMode() == NM_Client || CurrentZoneState != EMEOZoneState::Inprogress)
    {
        return;
    }

    if (MapProgress.RemainingRareMonsters > 0)
    {
        MapProgress.RemainingRareMonsters--;
        OnMapProgressUpdated.Broadcast(MapProgress);
        EvaluateCompletionCondition();
    }
}

void UMEOMapManagerSubsystem::NotifyMapBossDefeated()
{
    UWorld* World = GetWorld();
    if (!World || World->GetNetMode() == NM_Client)
    {
        return;
    }

    if (CurrentZoneState == EMEOZoneState::Inprogress || CurrentZoneState == EMEOZoneState::BossEncounter)
    {
        MapProgress.bBossDefeated = true;
        OnMapProgressUpdated.Broadcast(MapProgress);
        EvaluateCompletionCondition();
    }
}

bool UMEOMapManagerSubsystem::ConsumePortal()
{
    UWorld* World = GetWorld();
    if (!World || World->GetNetMode() == NM_Client)
    {
        return false;
    }

    if (CurrentMapData.RemainingPortals <= 0)
    {
        return false;
    }

    CurrentMapData.RemainingPortals--;
    OnPortalCountChanged.Broadcast(CurrentMapData.RemainingPortals);

    if (CurrentMapData.RemainingPortals == 0 && CurrentZoneState != EMEOZoneState::Completed)
    {
        SetZoneState(EMEOZoneState::Failed);
    }

    return true;
}

float UMEOMapManagerSubsystem::GetAggregatedZoneModifierValue(FName Modifierld) const
{
    float TotalValue = 0.0f;
    //  모디파이 수치를 검색해서 다 더하는것,그게 어떤 모디파이인가? CurrentMapData.ActiveModifiers에 있는 FName Modifierld 이름을 찾아서 더한다.
    for (const FMEOZoneModifierData& Mod : CurrentMapData.ActiveModifiers)
    {
        if (Mod.ModifierId == Modifierld)
        {
            TotalValue += Mod.Magnitude;
        }
    }
    return TotalValue;
}

FMEOLootGenerationContext UMEOMapManagerSubsystem::BuildLootContextForCurrentZone(float PlayerBonusIIQ, float PlayerBonusIIR) const
{
    FMEOLootGenerationContext Context;
    Context.AreaLevel = (CurrentZoneState == EMEOZoneState::Hub) ? 1 : CurrentMapData.AreaLevel;
    Context.IncreasedItemQuantity = CurrentMapData.BonusItemQuantity + PlayerBonusIIQ;
    Context.IncreasedItemRarity = CurrentMapData.BonusItemRarity + PlayerBonusIIR;

    return Context;
}

void UMEOMapManagerSubsystem::ResetSession()
{
    CurrentMapData = FMEOWaystoneMapData();
    MapProgress = FMEOMapProgressData();
    InstanceSnapshot = FMEOMapInstanceSnapshot();
    SetZoneState(EMEOZoneState::Hub);
    OnMapProgressUpdated.Broadcast(MapProgress);
    OnPortalCountChanged.Broadcast(CurrentMapData.RemainingPortals);
}

bool UMEOMapManagerSubsystem::HasValidActiveInstance() const
{
    const bool bIsActiveState =
        (CurrentZoneState == EMEOZoneState::Inprogress ||
            CurrentZoneState == EMEOZoneState::BossEncounter ||
            CurrentZoneState == EMEOZoneState::Completed);

    if (!bIsActiveState || CurrentMapData.RemainingPortals <= 0)
    {
        return false;
    }

    //  시간이 만료 됬지 않았다면?
    if (InstanceSnapshot.LastExitUtc != FDateTime::MinValue())
    {
        //  현재 얼마동안 유지됬는지 시간을 확인
        const double ElapsedSeconds = (FDateTime::UtcNow() - InstanceSnapshot.LastExitUtc).GetTotalSeconds();
        //  만료시간 (8분 = 480초 )을 넘겼는가?
        if (ElapsedSeconds >= InstanceSnapshot.ExpireSeconds) 
        {
            return false;
        }
    }

    return true;
}

void UMEOMapManagerSubsystem::SetActiveTargetLevelName(FName InTargetLevelName)
{
    InstanceSnapshot.TargetLevelName = InTargetLevelName;
}

void UMEOMapManagerSubsystem::SaveMonsterStatesSnapshot(const TMap<FName, FMEOSavedMonsterState>& InStates, FName InTargetLevelName)
{
    InstanceSnapshot.bHasSnapshot = true;
    InstanceSnapshot.MonsterStates = InStates;
    if (!InTargetLevelName.IsNone())
    {
        InstanceSnapshot.TargetLevelName = InTargetLevelName;
    }
    InstanceSnapshot.LastExitUtc = FDateTime::UtcNow();
}

void UMEOMapManagerSubsystem::MarkInstanceExitTime()
{
    InstanceSnapshot.LastExitUtc = FDateTime::UtcNow();
}

void UMEOMapManagerSubsystem::MarkMonsterDead(FName MonsterFName)
{
    if (MonsterFName.IsNone())
    {
        return;
    }

    InstanceSnapshot.bHasSnapshot = true;
    FMEOSavedMonsterState& MState = InstanceSnapshot.MonsterStates.FindOrAdd(MonsterFName);
    MState.bIsDead = true;
    MState.CurrentHealth = 0.0f;
    MState.CurrentEnergyShield = 0.0f;
}

void UMEOMapManagerSubsystem::SaveGroundLootSnapshot(const TArray<FMEOSavedLootItem>& InLootItem)
{
    InstanceSnapshot.bHasSnapshot = true;
    InstanceSnapshot.GroundLootItems = InLootItem;
}

void UMEOMapManagerSubsystem::SaveInteractableState(FName InteractableId, const FMEOInteractableSnapshot& InState)
{
    if (InteractableId.IsNone())
    {
        return;
    }

    //  저장 됬는지 확인 플래그를 true,현재 상태를 저장.
    InstanceSnapshot.bHasSnapshot = true;
    InstanceSnapshot.InteractableStates.Add(InteractableId, InState);
}

bool UMEOMapManagerSubsystem::GetInteractableState(FName InteractableId, FMEOInteractableSnapshot& OutState) const
{
    if (const FMEOInteractableSnapshot* Found = InstanceSnapshot.InteractableStates.Find(InteractableId))
    {
        OutState = *Found;
        return true;
    }

    return false;
}

void UMEOMapManagerSubsystem::SetActiveCheckPoint(const FVector& InLocation)
{
    //  저장 됬는지 확인 플래그를 true,현재 상태와 위치를 저장.
    InstanceSnapshot.bHasSnapshot = true;
    InstanceSnapshot.bHasActiveCheckpoint = true;
    InstanceSnapshot.ActiveCheckpointLocation = InLocation;
}

bool UMEOMapManagerSubsystem::GetActiveCheckPoint(FVector& OutLocation) const
{
    if (!InstanceSnapshot.bHasActiveCheckpoint)
    {
        return false;
    }

    OutLocation = InstanceSnapshot.ActiveCheckpointLocation;
    return true;
}

void UMEOMapManagerSubsystem::SetLastActiveCheckpointId(FName InCheckpointId)
{
    if (InCheckpointId.IsNone())
    {
        return;
    }

    InstanceSnapshot.bHasSnapshot = true;
    InstanceSnapshot.bHasActiveCheckpoint = true;
    InstanceSnapshot.LastActiveCheckpointId = InCheckpointId;
}

void UMEOMapManagerSubsystem::SetZoneState(EMEOZoneState NewState)
{
    if (CurrentZoneState == NewState)
    {
        return;
    }
    const EMEOZoneState OldState = CurrentZoneState;
    CurrentZoneState = NewState;
    OnZoneStateChanged.Broadcast(OldState, NewState);

}

void UMEOMapManagerSubsystem::EvaluateCompletionCondition()
{
    if (CurrentZoneState != EMEOZoneState::Inprogress && CurrentZoneState != EMEOZoneState::BossEncounter)
    {
        return;
    }

    const bool bAllRareCleared = (MapProgress.RemainingRareMonsters <= 0);
    const bool bBossRequirementMet = (!MapProgress.bHasMapBoss || MapProgress.bBossDefeated);

    if (bAllRareCleared && bBossRequirementMet)
    {
        SetZoneState(EMEOZoneState::Completed);
    }
}

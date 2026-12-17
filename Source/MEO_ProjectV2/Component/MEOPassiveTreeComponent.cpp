// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/Component/MEOPassiveTreeComponent.h"
#include "MEO_ProjectV2/Component/MEOInventoryComponent.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "Net/UnrealNetwork.h"

// Sets default values for this component's properties
UMEOPassiveTreeComponent::UMEOPassiveTreeComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}


// Called when the game starts
void UMEOPassiveTreeComponent::BeginPlay()
{
	Super::BeginPlay();

	// ...
	
}

void UMEOPassiveTreeComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(UMEOPassiveTreeComponent, RootStartingNodeId);
    DOREPLIFETIME(UMEOPassiveTreeComponent, UnspentCommonPoints);
    DOREPLIFETIME(UMEOPassiveTreeComponent, UnspentWeaponSet1Points);
    DOREPLIFETIME(UMEOPassiveTreeComponent, UnspentWeaponSet2Points);
    DOREPLIFETIME(UMEOPassiveTreeComponent, CommonPassiveNodes);
    DOREPLIFETIME(UMEOPassiveTreeComponent, WeaponSet1PassiveNodes);
    DOREPLIFETIME(UMEOPassiveTreeComponent, WeaponSet2PassiveNodes);
    DOREPLIFETIME(UMEOPassiveTreeComponent, ActiveWeaponSet);
}

void UMEOPassiveTreeComponent::SetPassiveTreeDataTable(UDataTable* InPassiveTreeDataTable)
{
    PassiveTreeDataTable = InPassiveTreeDataTable;
}

void UMEOPassiveTreeComponent::InitializeStartingNode(FName StartingNodeId)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || StartingNodeId.IsNone())
    {
        return;
    }

    RootStartingNodeId = StartingNodeId;
    CommonPassiveNodes.Empty();
    WeaponSet1PassiveNodes.Empty();
    WeaponSet2PassiveNodes.Empty();

    CommonPassiveNodes.Add(RootStartingNodeId);

    NotifyStatsRecalcualtion();
    OnPassiveNodeAllocated.Broadcast(RootStartingNodeId, 0);

}

void UMEOPassiveTreeComponent::AddPassivePoints(int32 CommonPointsToAdd, int32 WeaponSetPointsToAdd)
{
    if (!GetOwner() || !GetOwner()->HasAuthority())
    {
        return;
    }

    if (CommonPointsToAdd == 0 && WeaponSetPointsToAdd == 0)
    {
        return;
    }

    UnspentCommonPoints = FMath::Max(0, UnspentCommonPoints + CommonPointsToAdd);
    UnspentWeaponSet1Points = FMath::Max(0, UnspentWeaponSet1Points + WeaponSetPointsToAdd);
    UnspentWeaponSet2Points = FMath::Max(0, UnspentWeaponSet2Points + WeaponSetPointsToAdd);

    OnPassivePointsChanged.Broadcast(UnspentCommonPoints, UnspentWeaponSet1Points, UnspentWeaponSet2Points);
}

bool UMEOPassiveTreeComponent::CanAllocateNode(FName NodeId, int32 WeaponSetIndex) const
{
    if (!PassiveTreeDataTable || NodeId.IsNone() || WeaponSetIndex < 0 || WeaponSetIndex>2)
    {
        return false;
    }

    const FMEOPassiveNodeTableRow* TargetRow = PassiveTreeDataTable->FindRow<FMEOPassiveNodeTableRow>(
        NodeId, TEXT("CanAllocateNode"));
    if (!TargetRow)
    {
        return false;
    }

    //  시작 노드는 초기화 전용이며 수동 투자 불가
    if (TargetRow->NodeType == EMEOPassiveNodeType::ClassStart)
    {
        return false;
    }

    //  키스톤(Keystone)은 공용 포인트(0)로만 투자 가능
    if (TargetRow->NodeType == EMEOPassiveNodeType::Keystone && WeaponSetIndex != 0)
    {
        return false;
    }

    //  잔여 포인트 확인
    if (WeaponSetIndex == 0)
    {
        if (UnspentCommonPoints <= 0)
        {
            return false;
        }
        //  공용 노드로 투자 시 공용 또는 어느 한쪽 무기 세트에 이미 찍혀 있으면 중복 불가
        if (CommonPassiveNodes.Contains(NodeId) ||
            WeaponSet1PassiveNodes.Contains(NodeId) ||
            WeaponSet2PassiveNodes.Contains(NodeId))
        {
            return false;
        }
    }
    else
    {
        const int32 TargetSetPoints = (WeaponSetIndex == 1) ? UnspentWeaponSet1Points : UnspentWeaponSet2Points;
        if (TargetSetPoints <= 0)
        {
            return false;
        }
        //  공용 노드에 이미 찍혀 있거나, 해당 무기 세트에 이미 찍혀 있으면 불가
        if (CommonPassiveNodes.Contains(NodeId))
        {
            return false;
        }
        const TArray<FName>& TargetSetArray = (WeaponSetIndex == 1) ? WeaponSet1PassiveNodes : WeaponSet2PassiveNodes;
        if (TargetSetArray.Contains(NodeId))
        {
            return false;
        }
    }

    //  해당 브랜치(공용 + 지정 무기세트) 관점에서 인접 노드 중 하나 이상이 이미 활성화되어 있는지 검사
    const TSet<FName>BranchActiveNodes = GatherNodeSetForBranch(WeaponSetIndex);
    for (const FName& NeighborId : TargetRow->ConnectedNodeIds)
    {
        if (BranchActiveNodes.Contains(NeighborId))
        {
            return true;
        }
    }
    return false;
}

bool UMEOPassiveTreeComponent::AllocateNode(FName NodeId, int32 WeaponSetIndex)
{
    if (!GetOwner() || !GetOwner()->HasAuthority())
    {
        return false;
    }

    if (!CanAllocateNode(NodeId, WeaponSetIndex))
    {
        return false;
    }

    if (WeaponSetIndex == 0)
    {
        UnspentCommonPoints -= 1;
        CommonPassiveNodes.Add(NodeId);
    }
    else if (WeaponSetIndex == 1)
    {
        UnspentWeaponSet1Points -= 1;
        WeaponSet1PassiveNodes.Add(NodeId);
    }
    else
    {
        UnspentWeaponSet2Points -= 1;
        WeaponSet2PassiveNodes.Add(NodeId);
    }
    UE_LOG(LogTemp, Warning, TEXT("[MEO Alloc] Owner=%s | Node=%s | Set=%d | HasStat=%d"),
        *GetNameSafe(GetOwner()),
        *NodeId.ToString(),
        WeaponSetIndex,
        (GetOwner() && GetOwner()->FindComponentByClass<UMEOStatComponent>()) ? 1 : 0
    );
    NotifyStatsRecalcualtion();
    OnPassiveNodeAllocated.Broadcast(NodeId, WeaponSetIndex);
    OnPassivePointsChanged.Broadcast(UnspentCommonPoints, UnspentWeaponSet1Points, UnspentWeaponSet2Points);
    return true;
}

bool UMEOPassiveTreeComponent::CanRefundNode(FName NodeId, int32 WeaponSetIndex) const
{
    if (!PassiveTreeDataTable || NodeId.IsNone() || NodeId == RootStartingNodeId || WeaponSetIndex < 0 || WeaponSetIndex>2)
    {
        return false;
    }

    if (WeaponSetIndex == 0)
    {
        if (!CommonPassiveNodes.Contains(NodeId))
        {
            return false;
        }

        //  공용 노드를 빼면 1번 무기세트 브랜치와 2번 무기세트 브랜치 양쪽 모두 고립되는 노드가 없어야 함
        TSet<FName> Branch1 = GatherNodeSetForBranch(1);
        Branch1.Remove(NodeId);
        if (!IsGraphConnectedAfterRemoval(Branch1))
        {
            return false;
        }

        TSet<FName> Branch2 = GatherNodeSetForBranch(2);
        Branch2.Remove(NodeId);
        return IsGraphConnectedAfterRemoval(Branch2);
    }
    else
    {
        const TArray<FName>& TargetSetArray = (WeaponSetIndex == 1) ? WeaponSet1PassiveNodes : WeaponSet2PassiveNodes;
        if (!TargetSetArray.Contains(NodeId))
        {
            return false;
        }

        TSet<FName> BranchSet = GatherNodeSetForBranch(WeaponSetIndex);
        BranchSet.Remove(NodeId);
        return IsGraphConnectedAfterRemoval(BranchSet);
    }
}

bool UMEOPassiveTreeComponent::RefundNode(FName NodId, int32 WeaponSetIndex)
{
    if (!GetOwner() || !GetOwner()->HasAuthority())
    {
        return false;
    }

    if (!CanRefundNode(NodId, WeaponSetIndex))
    {
        return false;
    }

    if (WeaponSetIndex == 0)
    {
        CommonPassiveNodes.RemoveSingle(NodId);
        UnspentCommonPoints += 1;
    }
    else if (WeaponSetIndex == 1)
    {
        WeaponSet1PassiveNodes.RemoveSingle(NodId);
        UnspentWeaponSet1Points += 1;
    }
    else
    {
        WeaponSet2PassiveNodes.RemoveSingle(NodId);
        UnspentWeaponSet2Points += 1;
    }

    NotifyStatsRecalcualtion();
    OnPassiveNodeRefunded.Broadcast(NodId, WeaponSetIndex);
    OnPassivePointsChanged.Broadcast(UnspentCommonPoints, UnspentWeaponSet1Points, UnspentWeaponSet2Points);
    return true;

    // UnspentWeaponSetPoints가 별다른 구분없이 UnspentWeaponSetPoints+=1 되고있는데,
    // 무기 세트1번이 차감됬는지,무기세트 2번이 차감됬는지 어디서 화인하는거지?
    // 단순히 WeaponSetIndex으로 조건식으로 걸러지면 확인이 가능한건가?
    // WeaponSet2PassiveNodes에서 제거되고 UnspentWeaponSetPoints가 증가했는데 무기세트2번의 잔여포인트가 남아있다는걸 어떻게 증명하지?무기세트 1 20포인트 무기세트 2 20포인트 각각 존재할텐데
    //  WeaponSet1PassiveNodes와 WeaponSet2PassiveNodes를 분리해서 해결
}
void UMEOPassiveTreeComponent::SetActiveWeaponSet(int32 NewWeaponSetIndex)
{
    if (!GetOwner() || !GetOwner()->HasAuthority())
    {
        return;
    }

    const int32 ClampedSet = (NewWeaponSetIndex == 2) ? 2 : 1;
    if (ActiveWeaponSet == ClampedSet)
    {
        return;
    }

    ActiveWeaponSet = ClampedSet;
    NotifyStatsRecalcualtion();
}

TArray<FName> UMEOPassiveTreeComponent::GetActivePassiveNodes() const
{
    TArray<FName> CombinedNodes = CommonPassiveNodes;
    const TArray<FName>& ActiveBranch = (ActiveWeaponSet == 2) ? WeaponSet2PassiveNodes : WeaponSet1PassiveNodes;

    for (const FName& NodeId : ActiveBranch)
    {
        CombinedNodes.AddUnique(NodeId);
    }
    return CombinedNodes;
}

void UMEOPassiveTreeComponent::ExportPassiveTreeForSave(FMEOPlayerLevelData& InOutLevelData, TArray<FName>& OutCommonNodes, TArray<FName>& OutWeaponSet1Nodes, TArray<FName>& OutWeaponSet2Nodes) const
{
    InOutLevelData.UnspentPassivePoints = UnspentCommonPoints;
    // 총 획득한 무기세트 포인트(잔여 + 투자된 노드 수)로 저장
    InOutLevelData.WeaponSetPassivePoints = UnspentWeaponSet1Points + WeaponSet1PassiveNodes.Num();

    OutCommonNodes = CommonPassiveNodes;
    OutWeaponSet1Nodes = WeaponSet1PassiveNodes;
    OutWeaponSet2Nodes = WeaponSet2PassiveNodes;
}



void UMEOPassiveTreeComponent::RestorePassiveTreeFromSave(const FMEOPlayerLevelData& InOutLevelData, const TArray<FName>& InCommonNodes, const TArray<FName>& InWeaponSet1Nodes, const TArray<FName>& InWeaponSet2Nodes)
{
    if (!GetOwner() || !GetOwner()->HasAuthority())
    {
        return;
    }

    UnspentCommonPoints = InOutLevelData.UnspentPassivePoints;

    CommonPassiveNodes = InCommonNodes;
    WeaponSet1PassiveNodes = InWeaponSet1Nodes;
    WeaponSet2PassiveNodes = InWeaponSet2Nodes;

    // 총 획득 포인트에서 각 세트에 이미 투자된 노드 개수를 빼서 세트별 잔여 포인트 복원
    UnspentWeaponSet1Points = FMath::Max(0, InOutLevelData.WeaponSetPassivePoints - WeaponSet1PassiveNodes.Num());
    UnspentWeaponSet2Points = FMath::Max(0, InOutLevelData.WeaponSetPassivePoints - WeaponSet2PassiveNodes.Num());

    if (CommonPassiveNodes.Num() > 0)
    {
        RootStartingNodeId = CommonPassiveNodes[0];
    }

    NotifyStatsRecalcualtion();
    OnPassivePointsChanged.Broadcast(UnspentCommonPoints, UnspentWeaponSet1Points, UnspentWeaponSet2Points);

    //  근데 이 세이브에서 복구하고 가져오는데,그걸 어디서 가져오는거지?
    //  인스턴스? 세이브게임?
}

void UMEOPassiveTreeComponent::OnRep_PassiveNodes()
{
    OnPassiveNodeAllocated.Broadcast(NAME_None, ActiveWeaponSet);
}

void UMEOPassiveTreeComponent::OnRep_PassivePoints()
{
    OnPassivePointsChanged.Broadcast(UnspentCommonPoints, UnspentWeaponSet1Points, UnspentWeaponSet2Points);
}

TSet<FName> UMEOPassiveTreeComponent::GatherNodeSetForBranch(int32 WeaponSetIndex) const
{
    TSet<FName> ResultSet;
    for (const FName& NodeId : CommonPassiveNodes)
    {
        ResultSet.Add(NodeId);
    }

    //  공용(0) 투자 시에는 1번 또는 2번 어느 한쪽 경로 끝에 이어서 찍을 수 있도록 양쪽 합집함 허용
    if (WeaponSetIndex == 0 || WeaponSetIndex == 1)
    {
        for (const FName& NodeId : WeaponSet1PassiveNodes)
        {
            ResultSet.Add(NodeId);
        }
    }

    if (WeaponSetIndex == 0 || WeaponSetIndex == 2)
    {
        for (const FName& NodeId : WeaponSet2PassiveNodes)
        {
            ResultSet.Add(NodeId);
        }
    }

    return ResultSet;
}

bool UMEOPassiveTreeComponent::IsGraphConnectedAfterRemoval(const TSet<FName>& RemainingNodes) const
{
    if (RemainingNodes.Num() == 0)
    {
        return true;
    }

    if(RootStartingNodeId.IsNone()||!RemainingNodes.Contains(RootStartingNodeId)||!PassiveTreeDataTable)
    {
        return false;
    }

    //  시작 루트 노드에서 BFS 탐색으로 도달 가능한 모든 활성 노드 수집
    TSet<FName> Visited;
    TArray<FName> Queue;

    Visited.Add(RootStartingNodeId);
    Queue.Add(RootStartingNodeId);

    int32 HeadIndex = 0;
    while (HeadIndex < Queue.Num())
    {
        const FName CurrentId = Queue[HeadIndex++];
        const FMEOPassiveNodeTableRow* Row = PassiveTreeDataTable->FindRow<FMEOPassiveNodeTableRow>(
            CurrentId, TEXT("IsGraphConnectedAfterRemoval"));

        if (!Row)   //  <- DT가 있는지 검사.
        {
            continue;
        }

        for (const FName& NeighborId : Row->ConnectedNodeIds)   //  <- 연결되 있는 노드중에서 주변에 있는 노드를 검사한다는 의미 인건가?
        {
            if (RemainingNodes.Contains(NeighborId) && !Visited.Contains(NeighborId))   //  <- 도달 가능한지,도달 했던 놈인지 체크하는건가?
            {
                Visited.Add(NeighborId);
                Queue.Add(NeighborId);
            }
        }
    }

    //  남은 활성 노드 수와 루트에서 도달한 노드 수가 일치해야 단절 없는 정상 트리
    return Visited.Num() == RemainingNodes.Num();
}

void UMEOPassiveTreeComponent::NotifyStatsRecalcualtion()
{
    AActor* OwnerActor = GetOwner();
    if (!OwnerActor)
    {
        return;
    }

    UMEOStatComponent* StatComp = OwnerActor->FindComponentByClass<UMEOStatComponent>();
    if (!StatComp)
    {
        return;
    }
    const TArray<FName> ActiveNodes = GetActivePassiveNodes();

    if (const UMEOInventoryComponent* InvComp = OwnerActor->FindComponentByClass<UMEOInventoryComponent>())
    {
        StatComp->RecalculateAllStats(InvComp->GetEquippedItemsMap(), ActiveNodes);
    }
    else
    {
        static const TMap<EMEOEquipmentSlot, FMEOInventoryItemInstance> EmptyEquipment;
        StatComp->RecalculateAllStats(EmptyEquipment, ActiveNodes);
    }
}

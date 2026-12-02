# Layer 3 (3부): 패시브 스킬 트리 및 Dual Spec 분기 컴포넌트 명세

## 1. 개요 (Overview)

* **클래스명:** `UMEOPassiveTreeComponent` (`UActorComponent` 상속)
* **소유 액터:** 플레이어 캐릭터 또는 `AMEOPlayerState`
* **핵심 역할:**
  * 데이터 테이블(`FMEOPassiveNodeTableRow`) 기반 무방향 그래프 형태의 **패시브 스킬 트리** 관리
  * **Dual Spec(공용 0번 / 무기 세트 1번 / 무기 세트 2번)** 독립 포인트 예산 배분 및 분기 투자 처리
  * 노드 환불(Respec) 시 트리 중간 단절을 차단하는 **BFS(너비 우선 탐색) 그래프 연결성 검증**
  * 노드 변경 및 무기 세트 스왑 시 `UMEOStatComponent` 스탯 재계산 트리거 및 세이브 직렬화 지원

---

## 2. 네트워크 복제 및 아키텍처 설계

* **서버 권한(Server Authority) 검증:** 루트 노드 초기화(`InitializeStartingNode`), 포인트 지급(`AddPassivePoints`), 노드 투자(`AllocateNode`), 노드 환불(`RefundNode`), 무기 세트 전환(`SetActiveWeaponSet`) 등 모든 상태 변경 메서드는 `GetOwner()->HasAuthority()`를 최우선으로 검사합니다.
* **리플리케이션 및 UI 이벤트 분리:**
  * 잔여 포인트(`UnspentCommonPoints`, `UnspentWeaponSet1Points`, `UnspentWeaponSet2Points`)와 활성 노드 배열(`CommonPassiveNodes`, `WeaponSet1PassiveNodes`, `WeaponSet2PassiveNodes`)은 `ReplicatedUsing`을 통해 클라이언트에 동기화되며, `OnRep` 콜백에서 UI 델리게이트를 브로드캐스트합니다.
* **Zero-Tick 설계:** `PrimaryComponentTick.bCanEverTick = false`로 설정하여 매 프레임 폴링 비용을 제거하고, 노드 변경 시점에만 이벤트 구동 방식으로 스탯을 재계산합니다.

---

## 3. 주요 프로퍼티 및 델리게이트

### 3.1 멤버 변수 (`MEOPassiveTreeComponent.h`)

| 변수명 | 타입 | 복제 여부 | 설명 |
| :--- | :--- | :---: | :--- |
| `PassiveTreeDataTable` | `TObjectPtr<UDataTable>` | - | 패시브 트리 마스터 데이터 테이블 (`FMEOPassiveNodeTableRow`) |
| `RootStartingNodeId` | `FName` | `Replicated` | 직업 시작 루트 노드 ID (환불 불가 기준점) |
| `UnspentCommonPoints` | `int32` | `ReplicatedUsing` | 공용 패시브 트리에 투자 가능한 미사용 포인트 |
| `UnspentWeaponSet1Points` | `int32` | `ReplicatedUsing` | 1번 무기 세트 전용 분기에 배분 가능한 미사용 포인트 |
| `UnspentWeaponSet2Points` | `int32` | `ReplicatedUsing` | 2번 무기 세트 전용 분기에 배분 가능한 미사용 포인트 |
| `CommonPassiveNodes` | `TArray<FName>` | `ReplicatedUsing` | 무기 세트와 무관하게 항상 적용되는 공용 패시브 노드 목록 |
| `WeaponSet1PassiveNodes` | `TArray<FName>` | `ReplicatedUsing` | 1번 무기 세트 활성화 시 적용되는 전용 분기 노드 목록 |
| `WeaponSet2PassiveNodes` | `TArray<FName>` | `ReplicatedUsing` | 2번 무기 세트 활성화 시 적용되는 전용 분기 노드 목록 |
| `ActiveWeaponSet` | `int32` | `Replicated` | 현재 활성화된 Dual Spec 무기 세트 (`1` 또는 `2`) |

### 3.2 이벤트 델리게이트

| 델리게이트명 | 시그니처 | 용도 |
| :--- | :--- | :--- |
| `OnPassiveNodeAllocated` | `FOnMEOPassiveNodeChanged(FName NodeId, int32 WeaponSetIndex)` | 패시브 노드 투자 완료 및 복제 수신 시 UI 노드 활성화 렌더링 |
| `OnPassiveNodeRefunded` | `FOnMEOPassiveNodeChanged(FName NodeId, int32 WeaponSetIndex)` | 패시브 노드 환불 완료 시 UI 노드 비활성화 렌더링 |
| `OnPassivePointsChanged` | `FOnMEOPassivePointsChanged(int32 Common, int32 Set1, int32 Set2)` | 공용 및 1·2번 무기 세트 잔여 포인트 수치 UI 갱신 |

---

## 4. 핵심 기능 및 알고리즘 명세

### 4.1 Dual Spec 패시브 투자 규칙 (`CanAllocateNode` / `AllocateNode`)

* **인덱스 규약:** `WeaponSetIndex`는 `0`(공용), `1`(무기 세트 1번), `2`(무기 세트 2번)으로 구분됩니다.
* **등급별 제약:**
  * `ClassStart` 노드는 `InitializeStartingNode()`로만 활성화되며 수동 투자를 차단합니다.
  * `Keystone` 대형 노드는 빌드의 핵심 메커니즘을 변경하므로 공용 포인트(`WeaponSetIndex == 0`)로만 투자할 수 있습니다.
* **독립 예산 및 중복 방지:**
  * 공용 포인트(`0`) 투자 시에는 공용 및 1·2번 세트 어디에도 찍히지 않은 노드여야 합니다.
  * 무기 세트 포인트(`1` 또는 `2`) 투자 시에는 각 세트의 독립 잔여 포인트(`UnspentWeaponSet1Points` / `UnspentWeaponSet2Points`)를 차감하며, 공용 노드에 이미 찍혀 있거나 동일 세트에 중복 투자된 경우를 차단합니다.
* **인접 노드 연결성 검사:** `GatherNodeSetForBranch(WeaponSetIndex)`로 현재 브랜치 관점의 활성 노드 집합을 구성한 뒤, 대상 노드의 `ConnectedNodeIds` 중 하나 이상이 포함되어 있는지 검증합니다.

### 4.2 BFS 기반 그래프 단절 방지 환불 (`CanRefundNode` / `IsGraphConnectedAfterRemoval`)

* **환불 전 가상 시뮬레이션:** 대상 노드를 제거한 가상 활성 노드 집합(`RemainingNodes`)을 생성한 뒤, 루트 노드(`RootStartingNodeId`)에서 시작하는 **너비 우선 탐색(BFS)**을 수행합니다.
* **공용 노드 이중 검증:** 공용 노드(`WeaponSetIndex == 0`)를 환불할 때는 1번 무기 세트 브랜치와 2번 무기 세트 브랜치 **양쪽 모두**에서 고립되는 노드가 발생하지 않는지 두 번 검증합니다.
* **단절 판정:** BFS로 방문한 노드 수(`Visited.Num()`)가 `RemainingNodes.Num()`과 일치할 때만 환불을 허용합니다.

### 4.3 스탯 동기화 및 세이브 직렬화

* **`NotifyStatsRecalcualtion()`:** `GetActivePassiveNodes()`로 `CommonPassiveNodes`와 현재 활성 세트(`ActiveWeaponSet`)의 분기 노드를 합집합(`AddUnique`)으로 결합한 뒤, `UMEOInventoryComponent::GetEquippedItemsMap()`과 함께 `UMEOStatComponent::RecalculateAllStats()`에 전달합니다.
* **`ExportPassiveTreeForSave()` / `RestorePassiveTreeFromSave()`:** 총 획득 무기 세트 포인트를 `FMEOPlayerLevelData::WeaponSetPassivePoints`에 기록하고, 로드 시 각 세트에 이미 투자된 노드 수(`WeaponSet1/2PassiveNodes.Num()`)를 차감하여 세트별 잔여 포인트를 복원합니다.

---

## 5. 구현 상세 Q&A (`MEOPassiveTreeComponent.cpp`)

### Q1. 무기 세트 1번과 2번의 잔여 포인트를 하나의 변수(`UnspentWeaponSetPoints`)로 관리하면 어떤 문제가 생기나요?

```cpp
// 해결: 무기 세트 1번과 2번의 잔여 포인트를 독립 변수로 분리
UPROPERTY(ReplicatedUsing = OnRep_PassivePoints, VisibleAnywhere, Category = "MEO|PassiveTree")
int32 UnspentWeaponSet1Points = 0;

UPROPERTY(ReplicatedUsing = OnRep_PassivePoints, VisibleAnywhere, Category = "MEO|PassiveTree")
int32 UnspentWeaponSet2Points = 0;
```

* 단일 변수로 관리할 경우 20포인트를 획득했을 때 1번 세트와 2번 세트가 동일한 잔여 풀을 공유하게 되어, 각 세트가 독립적으로 20포인트씩 분기 트리를 구성하는 Dual Spec 규칙이 깨집니다.
* 이를 해결하기 위해 `UnspentWeaponSet1Points`와 `UnspentWeaponSet2Points`로 분리하여 포인트 지급(`AddPassivePoints`) 시 양쪽 모두 동일하게 가산하고, 투자·환불 시에는 해당 세트의 포인트만 증감하도록 개선했습니다.

---

### Q2. `RestorePassiveTreeFromSave()`는 어느 클래스에서 호출하여 세이브 데이터를 전달받나요?

```cpp
void UMEOPassiveTreeComponent::RestorePassiveTreeFromSave(
    const FMEOPlayerLevelData& InOutLevelData,
    const TArray<FName>& InCommonNodes,
    const TArray<FName>& InWeaponSet1Nodes,
    const TArray<FName>& InWeaponSet2Nodes)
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
    // ...
}
```

* Layer 1의 **SSOT(단일 원본) 파이프라인** 흐름에 따라 다음과 같이 호출됩니다.
  1. 게임 진입 시 `UMEOGameInstance`가 로컬 디스크의 `UMEOSaveGame` 바이너리를 로드하여 `CurrentSaveData`(`FMEOSaveGameData`)에 캐싱합니다.
  2. 월드 초기화 시 `AMEOGameMode`(또는 `AMEOPlayerState::BeginPlay`)가 `GameInstance->GetCurrentSaveData()`에서 `SavedLevelData`, `CommonPassiveNodes`, `WeaponSet1PassiveNodes`, `WeaponSet2PassiveNodes`를 꺼내 `RestorePassiveTreeFromSave()`에 전달합니다.

---

### Q3. `IsGraphConnectedAfterRemoval()`의 BFS 루프는 어떤 방식으로 고립 노드를 판별하나요?

```cpp
int32 HeadIndex = 0;
while (HeadIndex < Queue.Num())
{
    const FName CurrentId = Queue[HeadIndex++];
    const FMEOPassiveNodeTableRow* Row = PassiveTreeDataTable->FindRow<FMEOPassiveNodeTableRow>(
        CurrentId, TEXT("IsGraphConnectedAfterRemoval"));

    if (!Row)
    {
        continue;
    }

    for (const FName& NeighborId : Row->ConnectedNodeIds)
    {
        if (RemainingNodes.Contains(NeighborId) && !Visited.Contains(NeighborId))
        {
            Visited.Add(NeighborId);
            Queue.Add(NeighborId);
        }
    }
}

// 남은 활성 노드 수와 루트에서 도달한 노드 수가 일치해야 단절 없는 정상 트리
return Visited.Num() == RemainingNodes.Num();
```

1. `if (!Row)`: 데이터 테이블에서 현재 노드(`CurrentId`)의 정의 행이 유효한지 검증하는 안전장치입니다.
2. `for (const FName& NeighborId : Row->ConnectedNodeIds)`: 현재 노드와 간선으로 연결된 모든 인접 노드를 순회합니다.
3. `RemainingNodes.Contains(NeighborId) && !Visited.Contains(NeighborId)`: 인접 노드가 **플레이어가 투자해 둔 활성 노드 집합(`RemainingNodes`)에 속해 있으면서**, 동시에 **아직 방문(`Visited`)하지 않은 노드**인 경우에만 탐색 큐에 추가합니다. 이미 방문한 노드를 제외함으로써 순환(Cycle) 구조의 패시브 트리에서도 무한 루프 없이 모든 도달 가능 노드를 정확히 카운트합니다.
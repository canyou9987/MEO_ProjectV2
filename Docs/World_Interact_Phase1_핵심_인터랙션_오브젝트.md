# [World/Interact] Phase 1: 핵심 인터랙션 오브젝트 통합 문서

## 1. 개요 및 설계 원칙
* **확장 가능한 인터페이스 구조:** 모든 월드 상호작용 액터가 `IMEOInteractableInterface`를 구현하여, `AMEOPlayerController`의 코드를 수정하지 않고도 새로운 상호작용 오브젝트를 추가할 수 있도록 설계했습니다.
* **서버 권한 검증:** 클라이언트에서 상호작용을 요청하면 `Server_RequestInteract` RPC를 통해 서버에서 대상의 유효성(`CanInteract`)과 거리(`GetInteractRange`)를 검증한 뒤 `Execute_Interact`를 실행합니다.
* **상태 영속성 (SSOT):** 레벨 전환(`OpenLevel`) 이후에도 상태가 유지되어야 하는 전투맵 오브젝트(상자, 문, 체크포인트 등)는 고유 `FName` ID를 키로 `UMEOMapManagerSubsystem`의 `FMEOMapInstanceSnapshot`에 상태를 저장하고 재진입 시 복원합니다.

---

## 2. Phase 1 전체 구조 및 공용 상호작용 흐름

```mermaid
flowchart TD
    Input["LMB 입력 (Slot 0) / 커서 호버"] --> Check{"IMEOInteractableInterface 구현 여부<br/>& CanInteract()"}
    Check -- "아니오" --> Skill["기본 스킬 시전 (RequestSkillCast)"]
    Check -- "예" --> Dist{"사거리(GetInteractRange) 내인가?"}
    Dist -- "아니오" --> Move["자동 접근 (PendingInteractTarget)"]
    Move --> Dist
    Dist -- "예" --> RPC["Server_RequestInteract(TargetActor)"]
    RPC --> Validate["서버 거리 / 유효성 검증"]
    Validate --> Exec["Execute_Interact(TargetActor, PC)"]

    Exec --> Well["AMEOWellActor<br/>HP / MP / ES 전체 회복"]
    Exec --> Stash["AMEOStashActor<br/>Client_OpenStashUI()"]
    Exec --> Chest["AMEOChestActor<br/>bOpened 저장 + 드랍 이벤트"]
    Exec --> Door["AMEODoorActor<br/>bOpened 저장 + 콜리전 전환"]
    Exec --> Cpt["AMEOCheckpointActor<br/>bActivated 저장 + 회복 + 부활 지점 갱신"]

    Chest --> Sub["UMEOMapManagerSubsystem<br/>InstanceSnapshot.InteractableStates"]
    Door --> Sub
    Cpt --> Sub
```

---

## 3. 핵심 데이터 구조

### `FMEOInteractableSnapshot`
전투맵 오브젝트의 공통 상태를 저장하기 위한 구조체입니다.

```cpp
USTRUCT(BlueprintType)
struct FMEOInteractableSnapshot
{
    GENERATED_BODY()

    UPROPERTY()
    bool bOpened = false;       // 상자, 문, 금고

    UPROPERTY()
    bool bActivated = false;    // 체크포인트, 트리거, 성소

    UPROPERTY()
    bool bCleared = false;      // 금고, 웨이브, 보스 이벤트 완료 여부
};
```

### `FMEOMapInstanceSnapshot` (관련 필드)
```cpp
UPROPERTY()
TMap<FName, FMEOInteractableSnapshot> InteractableStates;

UPROPERTY()
bool bHasActiveCheckpoint = false;

UPROPERTY()
FVector ActiveCheckpointLocation = FVector::ZeroVector;

UPROPERTY()
FName LastActiveCheckpointId = NAME_None;
```

---

## 4. Phase 1 액터별 요약 및 작동 방식

| 클래스 | 배치 위치 | 핵심 역할 | 스냅샷 저장 |
| :--- | :---: | :--- | :---: |
| `AMEOWellActor` | 은신처 | HP / MP / ES 전체 회복 | 불필요 |
| `AMEOStashActor` | 은신처 | 공용 보관함 UI 및 인벤토리 동시 오픈 | `PlayerState` 영속 |
| `AMEOTrainingDummy` | 은신처 / 테스트 | 데미지·상태이상 확인 및 비전투 리셋 | 제외 |
| `AMEOChestActor` | 전투맵 | 열림 상태 유지 및 랜덤 전리품 드랍 | `bOpened` |
| `AMEODoorActor` | 전투맵 | 열림/닫힘 상태 유지 및 콜리전 제어 | `bOpened` |
| `AMEOCheckpointActor` | 전투맵 | 활성화, 회복 통합, 마지막 부활 지점 등록 | `bActivated` + ID |

---

### 4-1. `AMEOWellActor` (은신처 우물)
* **역할:** 은신처에서 플레이어의 체력(HP), 마나(MP), 에너지 실드(ES)를 즉시 최대로 회복합니다.
* **작동 방식:**
  1. 플레이어가 우물을 클릭해 사거리 내로 접근하면 서버에서 `Execute_Interact`를 실행합니다.
  2. 호출한 플레이어 캐릭터의 `UMEOStatComponent`에 접근해 HP / MP / ES를 최대치로 회복합니다.
  3. 은신처 전용 오브젝트이므로 별도의 전투맵 인스턴스 스냅샷은 저장하지 않습니다.

### 4-2. `AMEOStashActor` (은신처 창고)
* **역할:** 레벨 이동 및 사망 후에도 유지되는 공용 보관함(`AMEOPlayerState::StashItemsData`)에 접근합니다.
* **작동 방식:**
  1. 상호작용 성공 시 서버가 `AMEOPlayerController::Client_OpenStashUI()`를 호출합니다.
  2. 클라이언트는 `CancelPendingInteractMove()`로 대기 중인 이동을 취소한 뒤, `AMEOHUD::SetUIWindowVisibility()`를 통해 **창고(`Stash`)와 인벤토리(`Inventory`) UI를 동시에 오픈**합니다.
  3. 창고-인벤토리-장비 간 아이템 이동은 `Server_RequestMoveItemBetweenContainers` RPC로 서버에서 12x12 그리드 범위 및 겹침을 검증한 뒤 처리합니다.

### 4-3. `AMEOTrainingDummy` (훈련용 허수아비)
* **역할:** 스킬 데미지, 치명타, 상태이상 적용 여부 등을 안전하게 테스트하기 위한 타겟 액터입니다.
* **작동 방식:**
  1. `AMEOMonsterBase` 계열이지만, `AMEOGameMode::BeginPlay()` 및 `SavePlayerProgressBeforeTravel()`에서 `IsA<AMEOTrainingDummy>()`로 분기해 **맵 클리어 목표 집계(희귀 몬스터/보스 수) 및 몬스터 스냅샷 저장 대상에서 제외**됩니다.
  2. 피격 시 데미지와 상태이상을 확인하고, 비전투 상태가 일정 시간 유지되면 체력·상태를 초기화합니다.

### 4-4. `AMEOChestActor` (전투맵 상자)
* **역할:** 상호작용 시 열림 상태로 전환되고 전리품을 바닥에 드랍합니다.
* **작동 방식:**
  1. `AMEOGameMode::BeginPlay()`에서 월드에 배치된 상자들을 순회하며 `RegisterChest()`로 `OnChestLootDropped` 델리게이트를 바인딩합니다.
  2. 플레이어가 상자를 열면 `bOpened = true` 상태를 `UMEOMapManagerSubsystem::SaveInteractableState()`에 기록합니다.
  3. 드랍 이벤트가 발생하면 `AMEOGameMode::HandleChestLootDropped()`가 `SpawnLootItemsAtLocation()`을 호출해 월드에 `AMEOLootItemActor`를 스폰합니다.
  4. 전투맵 재진입 시 스냅샷의 `bOpened` 상태를 읽어 이미 연 상자가 다시 열리지 않도록 유지합니다.

### 4-5. `AMEODoorActor` (전투맵 문)
* **역할:** 전투맵 구역을 구분하고, 열림/닫힘 상태와 콜리전을 연동해 이동 가능 여부를 제어합니다.
* **작동 방식:**
  1. 플레이어가 상호작용하면 문이 열림 상태로 전환되며, 이동을 막던 콜리전이 해제(또는 상태에 맞게 전환)됩니다.
  2. 고유 `FName` ID를 키로 `UMEOMapManagerSubsystem`의 `InteractableStates`에 `bOpened` 상태를 저장합니다.
  3. 은신처를 다녀오거나 전투맵에 재진입할 때 저장된 `bOpened` 상태를 복원해 열렸던 문이 그대로 열려 있도록 유지합니다.

### 4-6. `AMEOCheckpointActor` (체크포인트)
* **역할:** 전투맵 진행 중 활성화 시 체력/마나/ES를 회복하고, 사망 시 부활할 마지막 거점을 등록합니다.
* **작동 방식:**
  1. `AMEOGameMode::BeginPlay()`에서 `RegisterCheckpoint()`로 `OnCheckpointActivated` 이벤트를 바인딩합니다.
  2. 플레이어가 체크포인트를 활성화하면:
     * HP / MP / ES 회복 처리
     * `AMEOGameMode::HandleCheckpointActivated()`에서 `LastCheckpointTransform`을 `GetTeleportTransform()`으로 갱신하고 `bHasActiveCheckpoint = true` 설정
     * `UMEOMapManagerSubsystem::SetLastActiveCheckpointId(CheckpointId)`로 마지막 방문 체크포인트 ID 저장
  3. 전투맵 재진입 시 `SavedLastCheckpointId`와 일치하는 체크포인트를 찾아 부활 좌표를 복원합니다.

---

## 5. 레벨 이동(`OpenLevel`) 시 스냅샷 저장 · 복원 흐름

```mermaid
flowchart LR
    subgraph Exit["전투맵 이탈 직전 (SavePlayerProgressBeforeTravel)"]
        E1["캐릭터 최신 상태 -> PlayerState 백업"] --> E2["몬스터 상태 스냅샷 저장"]
        E2 --> E3["바닥 미획득 전리품 스냅샷 저장"]
        E3 --> E4["InteractableStates 및<br/>LastActiveCheckpointId 유지"]
    end

    subgraph Persist["레벨 전환 중 유지 (GameInstance Subsystem)"]
        P1["UMEOMapManagerSubsystem<br/>FMEOMapInstanceSnapshot"]
    end

    subgraph Enter["전투맵 재진입 (AMEOGameMode::BeginPlay)"]
        R1{"bHasSnapshot && bIsTargetCombatLevel?"}
        R1 -- "예" --> R2["사망 몬스터 Destroy /<br/>생존 몬스터 위치·체력 복원"]
        R2 --> R3["남겨둔 바닥 전리품 복원"]
        R3 --> R4["상자·문·체크포인트 상태 및<br/>LastActiveCheckpointId 부활 좌표 복원"]
        R1 -- "아니오" --> R5["최초 진입: 목표 몬스터 수 등록"]
    end

    E4 --> P1 --> R1
```

---

## 6. 체크포인트 활성화 · 사망 · 부활 분기 시퀀스

```mermaid
sequenceDiagram
    actor Player
    participant Cpt as AMEOCheckpointActor
    participant GM as AMEOGameMode
    participant MapSub as UMEOMapManagerSubsystem
    participant PC as AMEOPlayerController
    participant HUD as AMEOHUD / WBP_DeathScreen

    Note over Player, MapSub: 1. 체크포인트 활성화
    Player->>Cpt: 상호작용
    Cpt->>GM: OnCheckpointActivated
    GM->>GM: LastCheckpointTransform 갱신<br/>bHasActiveCheckpoint = true
    GM->>MapSub: SetLastActiveCheckpointId(CheckpointId)

    Note over Player, HUD: 2. 플레이어 사망 및 UI 분기
    GM->>GM: HandlePlayerDeath()
    GM->>MapSub: ConsumePortal() (남은 포탈 차감 / 0이면 Failed)
    GM->>PC: Client_ShowDeathScreen(RemainingPortals, bMapFailed, bHasActiveCheckpoint)
    PC->>HUD: ShowDeathScreen(...)
    HUD->>HUD: IsCheckPointRespawn = (!bMapFailed && bHasActiveCheckpoint)

    alt 체크포인트 부활 가능 (True)
        Player->>HUD: 단일 버튼 클릭 ("체크포인트에서 부활")
        HUD->>PC: RequestRespawnAtCheckpoint()
        PC->>GM: RespawnPlayer(PC) (기존 Pawn Destroy 후 부활)
        PC->>HUD: Client_HideDeathScreen()
    else 맵 실패 또는 체크포인트 미활성 (False)
        Player->>HUD: 단일 버튼 클릭 ("은신처로 복귀")
        HUD->>PC: RequestReturnToHideOutAfterDeath()
        PC->>GM: SavePlayerProgressBeforeTravel(PC)
        PC->>PC: OpenLevel("L_Hideout")
    end
```

---

## 7. 검증 완료 체크리스트
* [x] 공용 상태 저장 구조체(`FMEOInteractableSnapshot`) 및 스냅샷 연동
* [x] `AMEOWellActor`: HP / MP / ES 전체 회복
* [x] `AMEOStashActor`: 공용 보관함 데이터 및 창고/인벤토리 UI 동시 오픈
* [x] `AMEOTrainingDummy`: 데미지/상태이상 확인 및 맵 목표/스냅샷 제외
* [x] `AMEOChestActor`: 열림 상태 유지 및 랜덤 전리품 드랍
* [x] `AMEODoorActor`: 열림/닫힘 상태 유지 및 콜리전 연결
* [x] `AMEOCheckpointActor`: 활성화 + 회복 통합 + 마지막 활성 체크포인트 부활
* [x] 포탈 소진(`bMapFailed == true`) 또는 체크포인트 미활성 시 은신처 복귀 분기 및 단일 버튼 문구 정상 출력
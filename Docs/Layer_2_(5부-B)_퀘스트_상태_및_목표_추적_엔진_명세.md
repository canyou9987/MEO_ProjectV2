# Layer 2 (5부-B): 퀘스트 상태 및 목표 추적 엔진 명세 (`UMEOQuestSubsystem`)

`UMEOQuestSubsystem`은 데이터 테이블(`UDataTable`)로 정의된 캠페인 및 엔드게임 퀘스트의 선행 조건 검증, 런타임 목표 달성률 추적, 완료 보상 이벤트 발행, 그리고 세이브 파일(`MEOSaveGameData`) 간 진행 상태 직렬화·복원을 중앙에서 통제하는 월드 진행 서브시스템입니다.

몬스터 처치·구역 도달·아이템 획득·NPC 대화·경로석 티어 클리어 이벤트를 단일 진입점(`NotifyQuestEvent`)으로 수신하여 진행 중인 모든 활성 퀘스트를 일괄 갱신하며, 보상 지급은 `OnQuestRewardGranted` 델리게이트로 분리하여 `GameMode` 및 `PlayerState`와의 결합도를 최소화했습니다.

---

## 1. 퀘스트 핵심 데이터 구조 (`MEOWorldTypes.h`)

| 구조체 / 열거형 | 구분 | 주요 필드 및 역할 |
| :--- | :--- | :--- |
| **`EMEOQuestState`** | `Enum` | • `Locked`(선행 조건 미달 잠금), `Available`(수락 가능), `InProgress`(진행 중), `ReadyToTurnIn`(목표 달성·보상 대기), `Completed`(보상 수령 완료) |
| **`EMEOQuestObjectiveType`** | `Enum` | • `KillTarget`(특정 몬스터/보스 처치), `ReachZone`(특정 구역 도달), `CollectItem`(퀘스트 아이템 획득), `InteractNPC`(NPC 상호작용), `ClearWaystoneTier`(특정 티어 이상 경로석 클리어) |
| **`FMEOQuestObjectiveDef`** | `Struct` | • 데이터 테이블용 개별 목표 정의 (`ObjectiveType`, `TargetId`, `RequiredCount`, `MinimumTier`) |
| **`FMEOQuestTableRow`** | `FTableRowBase` | • 퀘스트 마스터 데이터 (`QuestTitle`, `PrerequisiteQuestIds`, `Objectives`, `RewardExp`, `RewardPassivePoints`, `RewardItemRowNames`) |
| **`FMEOActiveQuestEntry`** | `Struct` | • 런타임 및 세이브 직렬화용 퀘스트 진행 인스턴스 (`QuestId`, `State`, `CurrentCounts` 배열) |

---

## 2. 클래스 및 주요 API 종합 명세표

| 구분 | 항목명 | 시그니처 / 타입 | 핵심 역할 및 동작 방식 |
| :--- | :--- | :--- | :--- |
| **서브시스템** | `UMEOQuestSubsystem` | `UWorldSubsystem` | • 서버 권한(`GetNetMode() != NM_Client`) 환경에서 활성 퀘스트 맵(`ActiveQuestsMap`) 및 완료 집합(`CompletedQuestIds`) 관리 |
| **테이블 주입** | `SetQuestDataTable()` | `void (UDataTable* InQuestDataTable)` | • 게임 시작 또는 레벨 로드 시 `GameMode`에서 퀘스트 마스터 데이터 테이블 주입 |
| **퀘스트 수락** | `AcceptQuest()` | `bool (FName QuestId)` | • 중복 수락·기완료 여부 및 선행 퀘스트(`ArePrerequisitesMet`) 검증 후 `InProgress` 등록 |
| **이벤트 보고** | `NotifyQuestEvent()` | `void (EMEOQuestObjectiveType, FName TargetId, int32 DeltaCount, int32 ContextTier)` | • 진행 중인 모든 퀘스트의 목표를 순회하며 대상·티어 조건 일치 시 달성 카운트 누적 |
| **보상 수령 확정** | `CompleteAndClaimQuest()` | `bool (FName QuestId)` | • `ReadyToTurnIn` 상태 검증 후 `CompletedQuestIds`로 이관하고 `OnQuestRewardGranted` 발행 |
| **상태·목록 조회** | `GetQuestState()` / `GetActiveQuestEntries()` | `BlueprintPure` 조회 함수 | • UI 퀘스트 트래커 및 NPC 머리 위 상태 아이콘(`Locked` / `Available` / `ReadyToTurnIn`) 표시용 조회 |
| **세이브 직렬화** | `ExportQuestDataForSave()` / `RestoreQuestDataFromeSave()` | `void (OutActiveQuests, OutCompletedQuestIds)` | • 활성 퀘스트 진행도와 완료된 퀘스트 ID 목록을 세이브 파일로 내보내고 로드 시 무결성 복원 |
| **상태 알림 이벤트** | `OnQuestStateChanged` / `OnQuestProgressUpdated` / `OnQuestRewardGranted` | Multicast Delegates | • 상태 전이, 목표 카운트 갱신, 최종 보상 데이터(`FMEOQuestTableRow`)를 UI 및 `GameMode`로 전파 |

---

## 3. 퀘스트 생명주기 및 이벤트 판정 규칙

### 5단계 상태(`EMEOQuestState`) 전이 파이프라인
1. **`Locked` -> `Available`:** `PrerequisiteQuestIds`에 등록된 모든 선행 퀘스트가 `CompletedQuestIds`에 포함되면 수락 가능 상태로 판정
2. **`Available` -> `InProgress`:** `AcceptQuest()` 호출 시 목표 개수(`Objectives.Num()`)만큼 `0`으로 초기화된 `CurrentCounts` 배열 생성 후 추적 시작
3. **`InProgress` -> `ReadyToTurnIn`:** `NotifyQuestEvent()`로 카운트가 갱신될 때마다 `EvaluateQuestObjective()`가 모든 목표의 `CurrentCounts[i] >= RequiredCount` 충족 여부를 검사하여 자동 전환 (목표가 0개인 대화 전용 퀘스트는 수락 즉시 전환)
4. **`ReadyToTurnIn` -> `Completed`:** 플레이어가 NPC에게 완료 보고 시 `CompleteAndClaimQuest()`를 통해 영구 완료 집합으로 이동 및 보상 지급 이벤트 발행

### 이벤트 매칭(`NotifyQuestEvent`) 필터링 규칙
* **대상 와일드카드 지원:** 목표 정의의 `TargetId`가 `"Any"`로 지정된 경우(예: *"아무 몬스터 50마리 처치"*, *"8티어 이상 경로석 3회 클리어"*) 대상 ID와 무관하게 이벤트 유형과 티어 조건만으로 카운트를 누적합니다.
* **티어 하한 조건 검증:** `ContextTier >= ObjDef.MinimumTier` 조건을 통해 고티어 경로석 클리어 퀘스트에서 저티어 맵 클리어가 잘못 집계되는 현상을 방지합니다.

---

## 4. 핵심 엔지니어링 및 아키텍처 설계 포인트

* **다중 활성 퀘스트 동시 추적 구조:** 플레이어가 여러 퀘스트를 동시에 수락한 상태에서 몬스터 1마리를 처치하더라도, `NotifyQuestEvent()`가 `ActiveQuestsMap` 전체를 순회하며 조건이 일치하는 모든 퀘스트의 목표를 한 번의 이벤트 호출로 동시 갱신합니다.
* **보상 지급 로직의 완벽한 분리 (`OnQuestRewardGranted`):** 퀘스트 서브시스템은 퀘스트 상태 검증과 완료 확정만 책임지고, 실제 경험치(`RewardExp`)·패시브 스킬 포인트(`RewardPassivePoints`)·보상 아이템(`RewardItemRowNames`) 지급은 `OnQuestRewardGranted`를 구독하는 `MEOGameMode`가 처리하도록 계층 간 책임을 분리했습니다.
* **세이브 복원 시 중복 무결성 보장 (`RestoreQuestDataFromeSave`):** 세이브 데이터를 복원할 때 `CompletedQuestIds`를 먼저 채운 뒤, 이미 완료 목록에 포함된 퀘스트는 `ActiveQuestsMap`에 다시 추가하지 않도록 필터링하여 데이터 불일치를 차단했습니다.

---

## 5. 설계 Q&A 및 검증 노트

### Q1. `CompleteAndClaimQuest()`는 누가 호출하며, 실제 경험치와 아이템 보상은 어디서 지급하나요?
* **호출 흐름:** 플레이어가 NPC 대화 UI에서 `[보상 수령]` 버튼을 누르면 `MEOPlayerController`의 `Server_ClaimQuestReward(QuestId)` Server RPC를 거쳐 서버에서 `UMEOQuestSubsystem::CompleteAndClaimQuest(QuestId)`를 호출합니다.
* **보상 지급 주체:** 서브시스템이 `ReadyToTurnIn` 상태를 검증해 `Completed`로 확정한 직후 `OnQuestRewardGranted.Broadcast(QuestId, *QuestRow)`를 발행하면, 이를 구독하고 있는 **`MEOGameMode`**가 `QuestRow`의 경험치·패시브 포인트·보상 아이템을 `MEOPlayerState`와 인벤토리에 지급합니다.

### Q2. `MEOSaveGameData`에는 퀘스트 진행 데이터를 어떻게 연결하면 되나요?
* `MEODataTypes.h`의 `FMEOSaveGameData` 구조체에 `TArray<FMEOActiveQuestEntry> SavedActiveQuests;`와 `TArray<FName> SavedCompletedQuests;` 두 필드를 추가하고, 저장 시 `ExportQuestDataForSave()`, 로드 시 `RestoreQuestDataFromeSave()`를 호출하면 퀘스트 진행도가 영속 저장됩니다.
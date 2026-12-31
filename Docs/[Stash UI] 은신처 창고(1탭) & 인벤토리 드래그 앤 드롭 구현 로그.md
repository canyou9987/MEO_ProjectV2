# [Stash/UI] 은신처 창고(1탭) & 인벤토리 드래그 앤 드롭 구현 로그

- **작성일:** 2026-12-31
- **브랜치:** `feature/MEOInteractableInterface` (작업 완료 후 머지 예정)
- **관련 Trello 카드:** `[Stash/UI] 은신처 창고(1탭) & 인벤토리 드래그 앤 드롭`

## 1. 은신처 창고(1탭) 구현

### 핵심 설계

- **데이터 영속성 (SSOT):** `AMEOPlayerState::StashItemsData` 및 `FMEOSaveGameData::SavedStashItems`를 추가해 레벨 이동·재접속 시에도 창고 데이터가 유지되도록 연결.
- **상호작용 액터:** `AMEOStashActor`가 `IMEOInteractableInterface`를 상속해, 서버에서 거리 검증 후 `Client_OpenStashUI()` RPC로 창고 UI와 인벤토리 UI를 동시에 오픈.
- **공용 컨테이너 이동 RPC:** `Server_RequestMoveItemBetweenContainers`를 도입해 인벤토리(12x5), 창고(12x12), 장비창(17슬롯) 간의 이동을 하나의 서버 검증 파이프라인으로 통합.

```mermaid
flowchart LR
    A[AMEOStashActor<br/>IMEOInteractableInterface] -->|상호작용 서버 검증| B[AMEOPlayerController<br/>Client_OpenStashUI]
    B --> C[UMEOStashWidget<br/>12x12 그리드]
    B --> D[UMEOInventoryWidget<br/>12x5 그리드 + 장비창]
    C & D -->|드래그 / 이동 요청| E[Server_RequestMoveItemBetweenContainers]
    E -->|갱신 & 복제| F[AMEOPlayerState::StashItemsData<br/>UMEOInventoryComponent]
    F -->|Save/Load| G[FMEOSaveGameData]
```

## 2. 창고 구현 중 발생한 트러블슈팅

| **증상** | **원인** | **해결 방법** |
| --- | --- | --- |
| 장비창 ↔ 창고 드래그 이동이 무시되거나 인벤토리로 해제됨 | 기존 `RequestUnequipItem` / `RequestEquipItem`이 `UMEOInventoryComponent` 전용이라 `PS->StashItemsData`를 인식하지 못함 | `MEOInventorySlotWidget::NativeOnDrop`의 4·5번 분기를 `RequestMoveItemBetweenContainers`로 교체하고, 서버에서 `Equipment ↔ Stash` 분기(5·6번)를 추가해 임시 경유 후 이동 처리 |
| `ConsumeItemByInstanceId` 사용 시 장비품 데이터 손실 우려 | 함수명이 '소비'라서 소모품 전용처럼 보임 | 내부 로직이 배열에서 `InstanceId`로 찾아 복사 후 제거(pop)하는 구조이므로, 컨테이너 간 이동(장비→창고/바닥)에 그대로 재사용해도 안전함을 검증 |

## 3. 인벤토리 드래그 앤 드롭 & 바닥 버리기 구현

### 구현 범위

- **드래그 페이로드:** `UMEOItemDragDropOperation`에 `SourceContainer`, `ItemInstanceId`, `SourceEquipSlot` 등을 담아 컨테이너 간 이동 시 출발지 정보를 유지.
- **6방향 드래그 이동 지원:**
    - 인벤토리 ↔ 인벤토리 / 창고 ↔ 창고 (내부 위치 이동)
    - 인벤토리 ↔ 창고 (12x12 범위 및 겹침 체크)
    - 장비창 ↔ 창고 (`TargetGridPos.X`에 `EMEOEquipmentSlot` 인덱스를 실어 전송)
- **UI 외부 드롭(바닥 버리기):** 슬롯 위가 아닌 빈 화면에 드롭 시 호출되는 `NativeOnDragCancelled`를 오버라이드해 `Server_RequestDropItemToGround`로 연결.
- **스폰 창구 일원화:** 컨트롤러에서 직접 `SpawnActor`하지 않고, 기존 몬스터·상자와 동일하게 `AMEOGameMode::SpawnLootItemsAtLocation`을 `public`으로 열어 `BP_MEOLootItemActor` 연출(빛기둥·메시·산개)을 그대로 재사용.

```mermaid
sequenceDiagram
    participant UI as MEOInventorySlotWidget
    participant PC as MEOPlayerController (Server)
    participant GM as AMEOGameMode
    participant Loot as AMEOLootItemActor

    UI->>UI: NativeOnDragCancelled() 호출<br/>(빈 화면에 드롭)
    UI->>PC: RequestDropItemToGround(SourceContainer, ItemInstanceId)
    PC->>PC: Inventory / Stash에서 아이템 제거
    PC->>GM: SpawnLootItemsAtLocation(DropLoc, { DroppedItem })
    GM->>Loot: BP_MEOLootItemActor 스폰 및 InitializeLootItem()
    PC->>PC: BackupStateToPlayerState()
```

## 4. 드래그 상호작용 구현 중 발생한 트러블슈팅

| **증상** | **원인** | **해결 방법** |
| --- | --- | --- |
| 인벤토리 밖 빈 화면에 놓아도 아이템이 버려지지 않고 제자리에 남음 | `NativeOnDragCancelled` 로그에서는 `GetOwningPlayer()`를 찍어 `PC=1`이 나왔지만, 실제 호출부에서 자동완성 오타로 `Cast<AMEOPlayerController>(GetOwningLocalPlayer())`를 사용해 항상 `nullptr` 반환 | `GetOwningLocalPlayer()`를 `GetOwningPlayer()`로 수정해 정상 호출 확인 |
| 컨트롤러에서 `AMEOLootItemActor::StaticClass()` 직접 스폰 시 BP 연출 누락 위험 | 프로젝트 내 전리품 스폰이 이미 `AMEOGameMode`의 `LootItemActorClass`(`BP_MEOLootItemActor`)로 일원화되어 있었음 | `AMEOGameMode::SpawnLootItemsAtLocation`을 `public`으로 공개하고 컨트롤러에서 재사용하도록 리팩토링 |

## 5. 향후 작업 계획

1. **비전투맵(은신처/마을) 아이템 버리기 = 파괴 처리**
    - 최적화 및 실수 방지를 위해 은신처에서 버릴 경우 바닥 스폰 대신 파괴(추후 확인 팝업 연동).
2. **장비창 → 바닥 버리기 추가 (통일성 확보)**
    - `NativeOnDragCancelled` 및 `Server_RequestDropItemToGround`에 `EMEOItemContainerType::Equipment` 케이스 추가 (인벤토리 경유 없이 바로 제거·스폰).
3. **`Ctrl + 좌클릭` 핫키 우선순위 정리**
    - 창고/상점 UI가 열려 있을 때는 컨테이너 빠른 이동을 최우선으로 처리하고, 장비 장착은 드래그 중심으로 규칙 단순화.
4. **다음 메인 마일스톤 진행**
    - `[World/Interact]` 카드의 남은 핵심 오브젝트 **`AMEOCheckpointActor`** 구현.
    - *(후순위 보류)* 인벤토리 열린 상태로 바닥 아이템 클릭 시 커서 홀드 기능은 구조 복잡도 대비 가성비가 낮아 이후 여유 시 검토.
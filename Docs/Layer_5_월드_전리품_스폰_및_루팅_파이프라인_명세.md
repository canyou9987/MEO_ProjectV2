# Layer 5: 월드 전리품(Loot) 스폰 및 루팅 상호작용 파이프라인 명세

## 1. 개요 (Overview)

* **핵심 클래스:** `AMEOLootItemActor` (`AActor` 상속)
* **연동 클래스:** `AMEOGameMode`, `AMEOPlayerController`, `AMEOMonsterBase`, `AMEOPlayerCharacter`, `UMEOInventoryComponent`
* **핵심 역할:**
  * 몬스터 사망 시 발행되는 전리품 추첨 결과(`OnMonsterLootDropped`)를 `AMEOGameMode`가 수신하여 월드 좌표 상에 물리적 전리품 액터(`AMEOLootItemActor`)를 산개 스폰
  * `ReplicatedUsing = OnRep_ItemInstance` 네트워크 복제를 통해 서버의 아이템 인스턴스 데이터를 클라이언트에 동기화하고, 블루프린트 시각화 훅(`BP_OnLootVisualUpdated`)으로 등급별 광선 및 이름표 UI 연출 트리거
  * 클라이언트의 상호작용 입력(`Server_RequestInteract`) 수신 시 서버 권한 하에 2D 픽업 사거리(`MaxPickupDistance`) 검증 및 2D 격자 인벤토리 빈 슬롯 삽입(`TryAddItem`)을 원자적으로 처리
  * 방치된 전리품이 월드 메모리를 점유하지 않도록 서버 타이머(`AutoDespawnLifeSpan`) 기반 자동 소멸 수명 주기 관리

---

## 2. 아키텍처 및 데이터 흐름

### 2.1 전리품 스폰 및 루팅 전체 파이프라인

```mermaid
flowchart LR
    subgraph Spawn ["1. 드랍 수신 및 월드 스폰 (GameMode)"]
        direction TB
        S1["AMEOMonsterBase 사망<br/>OnMonsterLootDropped 발행"] --> S2["AMEOGameMode::<br/>HandleMonsterLootDropped()"]
        S2 --> S3["FGuid 유효성 검증 후<br/>AMEOLootItemActor 스폰"]
        S3 --> S4["InitializeLootItem()<br/>DropScatterRadius 원형 산개 배치"]
    end

    subgraph Sync ["2. 네트워크 복제 및 시각화 (Client)"]
        direction TB
        N1["ItemInstance 프로퍼티 복제<br/>(DOREPLIFETIME)"] --> N2["OnRep_ItemInstance() 실행"]
        N2 --> N3["OnLootItemInitialized 델리게이트 &<br/>BP_OnLootVisualUpdated() 호출"]
    end

    subgraph Pickup ["3. 서버 권한 루팅 검증 (Controller & Loot)"]
        direction TB
        P1["클라이언트 커서 트레이싱<br/>Server_RequestInteract(Target)"] --> P2["AMEOLootItemActor::<br/>TryPickupByPlayer(PlayerChar)"]
        P2 --> P3{"HasAuthority &<br/>Dist2D <= 260cm?"}
        P3 -- "No" --> P4["루팅 기각 (치트/원거리 차단)"]
        P3 -- "Yes" --> P5["UMEOInventoryComponent::<br/>TryAddItem(ItemInstance)"]
        P5 -- "True" --> P6["bIsPickedUp = true<br/>월드 액터 Destroy()"]
        P5 -- "False (가방 가득 참)" --> P7["바닥에 아이템 유지"]
    end

    Spawn --> Sync --> Pickup
```

### 2.2 클라이언트-서버 루팅 시퀀스

```mermaid
sequenceDiagram
    autonumber
    actor Player as 클라이언트 (PlayerController)
    participant ServerPC as 서버 (PlayerController)
    participant Loot as AMEOLootItemActor (Server)
    participant Inv as UMEOInventoryComponent (Server)

    Player->>Player: GetActorUnderCursor() (ECC_Visibility)
    Player->>ServerPC: Server_RequestInteract(LootActor)
    ServerPC->>Loot: TryPickupByPlayer(ControlledCombatCharacter)
    Loot->>Loot: 생존 여부 및 2D 사거리(MaxPickupDistance) 검증
    Loot->>Inv: TryAddItem(ItemInstance)
    alt 인벤토리 여유 공간 존재
        Inv-->>Loot: true (스택 병합 또는 2D 격자 배치 완료)
        Loot->>Loot: bIsPickedUp = true & Destroy()
    else 인벤토리 공간 부족
        Inv-->>Loot: false
        Loot-->>ServerPC: false (월드 액터 유지)
    end
```

---

## 3. 클래스 구조 및 주요 API 명세

### 3.1 `AMEOLootItemActor` 주요 멤버 및 메서드 (`MEOLootItemActor.h`)

| 멤버 / 메서드명 | 접근 수준 | 역할 |
| :--- | :--- | :--- |
| `InteractionSphere` | `protected` | `ECC_Visibility` 채널 블로킹으로 커서 피킹을 감지하는 충돌 구체 컴포넌트 |
| `ItemInstance` | `protected` | `ReplicatedUsing = OnRep_ItemInstance`로 복제되는 실제 전리품 인스턴스 데이터 |
| `InitializeLootItem` | `public` | 서버에서 스폰 직후 데이터를 주입하고 `DropScatterRadius` 반경 내 무작위 오프셋으로 산개 배치 |
| `TryPickupByPlayer` | `public` | 서버 권한으로 픽업 거리 검증 및 `UMEOInventoryComponent::TryAddItem()` 실행 후 액터 파괴 |
| `OnRep_ItemInstance` | `protected` | 데이터 복제 완료 시 `OnLootItemInitialized` 브로드캐스트 및 블루프린트 시각화 이벤트 호출 |
| `BP_OnLootVisualUpdated` | `protected` | `BlueprintImplementableEvent` — 희귀도별 빛기둥(Beam), 드랍 사운드, 3D 메시 연출용 훅 |
| `HandleAutoDespawn` | `protected` | `AutoDespawnLifeSpan`(기본 300초) 경과 시 미획득 전리품을 서버에서 자동 정리 |

### 3.2 `AMEOGameMode` & `AMEOPlayerController` 연동 API

| 클래스 | 메서드명 | 역할 |
| :--- | :--- | :--- |
| `AMEOGameMode` | `RegisterMonster` | 동적/정적 스폰된 몬스터의 `OnMonsterLootDropped` 델리게이트를 중복 방지 후 안전 바인딩 |
| `AMEOGameMode` | `HandleMonsterLootDropped` | 추첨된 아이템 배열을 순회하며 `LootItemActorClass` 액터를 월드에 스폰 및 초기화 |
| `AMEOGameMode` | `RespawnPlayer` | 전투 캐릭터 스폰 시 `UMEOInventoryComponent`에 `ItemBaseDataTable`과 `AffixDataTable` 주입 |
| `AMEOPlayerController` | `BindCameraToCharacter` | 독립 카메라 폰(`AMEOCameraPawn`) 연결과 동시에 복제 프로퍼티 `ControlledCombatCharacter` 등록 |
| `AMEOPlayerController` | `Server_RequestInteract` | 커서로 지목한 `AMEOLootItemActor`에 대해 서버 권한 루팅 요청 위임 |

---

## 4. 구현 상세 Q&A

### Q1. 여러 아이템이 한 몬스터에서 동시에 드랍될 때 `InitializeLootItem()`에서 원형 산개 오프셋(`FMath::RandPointInCircle`)을 적용한 이유는 무엇인가요?
* 몬스터 사망 좌표(`DropOrigin`)에 다수의 `AMEOLootItemActor`를 동일한 위치로 스폰하면 `InteractionSphere` 충돌체가 완전히 겹쳐 마우스 커서 트레이싱(`GetActorUnderCursor`)이 특정 아이템 하나만 계속 가리키게 됩니다.
* `DropScatterRadius` 반경 내 2D 원형 무작위 좌표를 더해 배치함으로써 플레이어가 바닥에 떨어진 개별 전리품을 정확히 클릭해 루팅할 수 있도록 조작성을 확보했습니다.

### Q2. `TryPickupByPlayer()`에서 두 명의 플레이어가 동시에 같은 아이템을 클릭했을 때 중복 획득(Item Duplication)은 어떻게 방지하나요?
* `TryPickupByPlayer()`는 `HasAuthority()`가 참인 게임 서버 스레드에서만 순차 실행되며, 함수 진입 직후 `bIsPickedUp` 플래그를 검사합니다.
* 첫 번째 플레이어의 `InvComp->TryAddItem()`이 성공하는 즉시 `bIsPickedUp = true`로 전환하고 `Destroy()`를 예약하므로, 같은 프레임에 뒤이어 도착한 두 번째 플레이어의 요청은 `if (bIsPickedUp)` 가드에서 즉시 기각됩니다.

### Q3. `AMEOPlayerController`가 `ControlledCombatCharacter`를 직접 `Possess`하지 않고 `Replicated` 포인터로 별도 보관하는 이유는 무엇인가요?
* 본 프로젝트는 캐릭터가 사망하거나 구르기/스킬 연출을 수행할 때도 시점이 흔들리지 않는 **독립 카메라 아키텍처(`DefaultPawnClass = AMEOCameraPawn`)**를 채택하고 있습니다.
* 따라서 컨트롤러의 `Possess` 대상은 `AMEOCameraPawn`으로 유지하되, 서버에서 `RespawnPlayer()`로 생성된 실제 전투 캐릭터(`AMEOPlayerCharacter`) 참조를 `Replicated` 프로퍼티(`ControlledCombatCharacter`)로 동기화하여 클라이언트 입력 RPC와 서버 전투/루팅 검증이 동일한 전투 아바타를 가리키도록 설계했습니다.
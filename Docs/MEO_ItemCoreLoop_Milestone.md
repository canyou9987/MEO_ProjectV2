# MEO_ProjectV2 — ARPG 아이템 코어 루프 구현

**작성일:** 2026-12-11

**상태:** PIE(`Alt + P`) 단위 검증 완료

---

## 1. 완료된 엔드-투-엔드(End-to-End) 파이프라인 요약

서버 권한(`HasAuthority()`) 기반으로 몬스터 처치부터 장비 장착에 따른 실시간 스탯·UI 갱신까지 전체 코어 루프가 연결되었습니다.

```mermaid
flowchart TD
    Monster["AMEOMonsterBase::HandleDeath"]
    Drop["UMEODropSubsystem::GenrateLootDrops<br/>1. 가중치 추첨 및 FGuid 발급<br/>2. 장비 판별(!bIsCurrency) -> RollItemRarity()<br/>3. DT_Affixes에서 Prefix/Suffix 중복 없이 롤링"]
    Loot["AMEOLootItemActor"]
    Inv["UMEOInventoryComponent<br/>2D 격자(12x5) AABB 충돌 검사 & 배치"]
    Slot["UMEOInventorySlotWidget"]
    Equip["장비 슬롯(MainHand1) 장착"]
    Stat["UMEOStatComponent::RecalculateAllStats"]
    HUD["HUD 자원 구체 UI 즉시 반영"]

    Monster -->|"IIQ / IIR / MonsterRarity 전달"| Drop
    Drop --> Loot
    Loot -->|"F키 상호작용 / Server_RequestInteract"| Inv
    Inv --> Slot
    Slot -->|"좌/우클릭 / Server_RequestEquipItem"| Equip
    Equip -->|"NotifyStatsRecalculation()"| Stat
    Stat -->|"OnHealthChanged / OnManaChanged"| HUD
```

---

## 2. 주요 변경 및 검증 내역

### ① 드랍 및 접사 롤링 파이프라인 (`UMEODropSubsystem`, `AMEOMonsterBase`)

```mermaid
flowchart LR
    Death["AMEOMonsterBase::HandleDeath<br/>(등급별 BaseRolls & IIR 보정)"] --> RollEntry["DT_LootDrop 가중치 추첨<br/>& FGuid 발급"]
    RollEntry --> CheckType{"DT_ItemBase<br/>bIsCurrency == false?"}
    CheckType -->|"Yes (장비)"| Rarity["RollItemRarity(IIR)<br/>Normal / Magic / Rare / Unique"]
    CheckType -->|"No (화폐)"| Out["DroppedItems 추가"]
    Rarity --> AffixLoop["등급별 목표 접사 수만큼 반복<br/>(Prefix / Suffix 교차 선택)"]
    AffixLoop --> Filter["DT_Affixes 필터링<br/>(SlotType, iLvl, ExcludedStatTags)"]
    Filter --> AddMod["Modifiers 배열에 접사 추가"]
    AddMod --> Out
```

- `GenrateLootDrops()`에 `ItemBaseDataTable`과 `AffixDataTable` 파라미터를 연결했습니다.
- `DT_ItemBase`의 `bIsCurrency == false`인 장비 아이템만 `RollItemRarity()`를 통해 등급(`Normal`, `Magic`, `Rare`, `Unique`)을 결정합니다.
- 결정된 등급에 맞춰 `DT_Affixes`에서 `Prefix`/`Suffix` 슬롯 규칙과 동일 `StatTag` 중복 배제(`ExcludedStatTags`)를 적용해 `FMEOInventoryItemInstance::Modifiers`를 채웁니다.
- `AMEOMonsterBase`에서 몬스터 등급(`Magic`, `Rare`, `UniqueBoss`)별 드랍 횟수(`BaseRolls`)와 희귀도 보정(`KillerIIR`)을 반영해 드랍을 브로드캐스트합니다.

### ② 2D 격자 인벤토리 및 장비 슬롯 연동 (`UMEOInventoryComponent`, `AMEOPlayerController`)

```mermaid
sequenceDiagram
    autonumber
    participant UI as UMEOInventorySlotWidget
    participant PC as AMEOPlayerController
    participant Inv as UMEOInventoryComponent
    participant Stat as UMEOStatComponent

    UI->>PC: RequestEquipItem(ItemInstanceId)
    PC->>Inv: Server_RequestEquipItem (서버 권한 검증)
    Inv->>Inv: GetDefaultEquipSlotForItem()<br/>(ActiveWeaponSet 1/2 자동 매핑)
    Inv->>Inv: 슬롯 호환성 & 기존 장비 AABB 교체/롤백 검사
    Inv->>Inv: InventoryItems 제거 -> EquippedItemsMap 등록
    Inv->>Stat: NotifyStatsRecalculation()<br/>(RecalculateAllStats 실행)
    Inv-->>UI: OnInventoryUpdated & OnEquipmentUpdated
```

- `CanPlaceItemAt()` / `FindFirstAvailableSlot()`를 통한 2D 격자(`12x5`) AABB 영역 배치를 구현했습니다.
- `Server_RequestEquipItem` / `Server_RequestUnequipItem` RPC로 클라이언트 패킷 변조를 차단하고, 장착·해제 시 `EquippedItemsMap`과 `InventoryItems` 간 원자적 교체 및 롤백을 처리합니다.
- `GetDefaultEquipSlotForItem()`을 통해 현재 활성 무기 세트(`ActiveWeaponSet` 1 또는 2)에 맞는 주무기/보조무기 슬롯을 자동 매핑합니다.

### ③ UI 레이아웃 및 델리게이트 동기화 (`UMEOInventoryWidget`, `UMEOInventorySlotWidget`)

```mermaid
flowchart TD
    WBP["WBP_Inventory (UMEOInventoryWidget)"] --> Border["Border (배경 패널)"]
    Border --> VBox["VerticalBox_Main"]
    VBox --> SizeBox["SizeBox_Equipment (상단 장비 영역)"]
    VBox --> Grid["InventoryGridPanel (하단 12x5 UniformGridPanel)"]

    SizeBox --> Canvas["CanvasPanel_Equipment"]
    Canvas --> EquipSlot["MainHand1SlotWidget<br/>InitAsEquipmentSlot(MainHand1)"]

    Grid --> InvSlots["UMEOInventorySlotWidget x 60<br/>InitSlot(X, Y)"]

    Comp["UMEOInventoryComponent"] -.->|"OnEquipmentUpdated"| EquipSlot
    Comp -.->|"OnInventoryUpdated"| InvSlots
```

- `WBP_Inventory` 계층을 `Border -> VerticalBox_Main -> [SizeBox_Equipment(CanvasPanel_Equipment) + InventoryGridPanel]` 구조로 개편하여 상단 장비 영역과 하단 60칸 소지품 그리드를 분리했습니다.
- `UMEOInventorySlotWidget` 하나로 일반 격자 슬롯(`InitSlot`)과 장비 슬롯(`InitAsEquipmentSlot`)을 겸용 처리하며, 클릭 시 장착/해제를 컨트롤러에 요청합니다.
- `OnInventoryUpdated` 및 `OnEquipmentUpdated` 델리게이트를 구독하여 인벤토리 그리드와 상단 장비 슬롯(`MainHand1SlotWidget`)을 동시에 갱신합니다.

### ④ PIE 테스트 검증 결과

https://github.com/user-attachments/assets/e910e2f1-713c-44e4-bf50-576840a04fde

- `UniqueBoss` 몬스터 처치 후 드랍된 `Item_IronSword` 루팅 및 인벤토리 배치 확인.
- 인벤토리 내 검 클릭 시 상단 `[MainHand 1]` 슬롯으로 이동하며 **체력(`100 -> 125 / 121 / 128`)** 및 **마나(`50 -> 70`)** 상한이 롤링된 접사 수치에 맞춰 실시간 상승함.
- 상단 장비 슬롯 재클릭 시 인벤토리로 복귀하며 기본 스탯(`100 / 50`)으로 즉시 복구됨.

---

## 3. 확정된 다음 개발 로드맵

| 순서 | 마일스톤 | 핵심 구현 목표 |
| --- | --- | --- |
| **1단계** | **아이템 베이스 자체 스탯 확장 (`DT_ItemBase`)** | `FMEOItemBaseRow`에 무기 기초 물리/원소 피해·기본 치명타 확률, 방어구 기초 방어도/회피/ES 및 고정 속성(`Implicit`) 필드를 추가하고 `UMEOStatComponent::RecalculateAllStats()`에 합산 반영 |
| **2단계** | **아이템 호버 툴팁 UI (`WBP_ItemTooltip`)** | 슬롯 마우스 호버(`NativeOnMouseEnter` / `Leave`) 시 베이스 스탯, 희귀도 등급별 색상 테두리, 접두/접미사 목록 및 롤링 수치를 표시하는 PoE2 스타일 툴팁 구현 |
| **3단계** | **화폐 오브 크래프팅 UX 구현** | 인벤토리에서 화폐 오브(`Transmutation`, `Augmentation`, `Regal`, `Exalted`, `Chaos`, `Vaal`) 우클릭 $\rightarrow$ 대상 장비 좌클릭 시 `Server_ApplyCurrencyToItem` 호출 및 툴팁·스탯 실시간 갱신 검증 |
| **4단계** | **전 부위 장비 슬롯 확장** | `CanvasPanel_Equipment`에 보조무기, 투구, 갑옷, 장갑, 신발, 목걸이, 좌/우 반지, 벨트, 플라스크, 호신부 슬롯 배치 및 양손무기 장착/해제 규칙 시각화 연동 |

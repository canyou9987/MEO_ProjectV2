# Layer 3 C++ UMG UI 아키텍처, 데이터·이벤트 파이프라인,트러블슈팅

## 1. UI 아키텍처 설계 원칙

1. **책임 분리 (Decoupled MVC-like 구조):**
    - **Model (Data/Logic):** `UMEOStatComponent`, `UMEOInventoryComponent` (서버 권한 연산 및 네트워크 복제 담당, UI 존재 여부를 전혀 모름)
    - **Controller / Mediator:** `AMEOPlayerController` (입력 수신) $\rightarrow$ `AMEOHUD` (창 상태 및 최상위 위젯 생명주기 관리)
    - **View (UMG C++ & WBP):** `UMEOMainHUDWidget`, `UMEOInventoryWidget`, `UMEOInventorySlotWidget` (델리게이트 수신 후 화면 갱신만 수행)
2. **`BindWidgetOptional` 계약 기반 조립:**
    - C++ 위젯 클래스는 `meta = (BindWidgetOptional)`로 UMG 컴포넌트 슬롯만 정의하고, 실제 배치·앵커·디자인은 에디터의 `WBP` 블루프린트가 담당합니다.
3. **100% 이벤트 기반(Push) 갱신:**
    - 위젯 `Tick` 폴링을 제거하고, 스탯/인벤토리 변경 델리게이트(`OnHealthChanged`, `OnInventoryUpdated` 등)가 브로드캐스트될 때만 UI를 갱신합니다.

## 2. 클래스 구조도 (Mermaid UML Class Diagram)

```mermaid
classDiagram
    class AMEOPlayerController {
        -TObjectPtr~UInputAction~ IA_ToggleInventory
        +GetMEOHUD() AMEOHUD*
        -RequestToggleUI(EMEOUIWindowType)
        -Input_ToggleInventory()
    }

    class AMEOHUD {
        -TSubclassOf~UUserWidget~ MainHUDWidgetClass
        -TObjectPtr~UUserWidget~ MainHUDWidgetInstance
        -TMap~EMEOUIWindowType, bool~ WindowVisibilityMap
        +BindHUDToCharacter(APawn*, AMEOPlayerState*)
        +ToggleUIWindow(EMEOUIWindowType)
        +SetUIWindowVisibility(EMEOUIWindowType, bool)
    }

    class UMEOMainHUDWidget {
        #TObjectPtr~UProgressBar~ HealthProgressBar
        #TObjectPtr~UTextBlock~ HealthValueText
        #TObjectPtr~UProgressBar~ ManaProgressBar
        #TObjectPtr~UTextBlock~ ManaValueText
        #TObjectPtr~UProgressBar~ EnergyShieldProgressBar
        #TObjectPtr~UMEOInventoryWidget~ InventoryWindowWidget
        +BindToCharacter(APawn*)
        +SetWindowVisibility(EMEOUIWindowType, bool)
        -HandleHealthChanged(float, float)
        -HandleManaChanged(float, float)
        -HandleEnergyShieldChanged(float, float)
    }

    class UMEOInventoryWidget {
        #TSubclassOf~UMEOInventorySlotWidget~ SlotWidgetClass
        #TObjectPtr~UUniformGridPanel~ InventoryGridPanel
        -TArray~TObjectPtr~UMEOInventorySlotWidget~~ SlotWidgets
        +BindToInventoryComponent(UMEOInventoryComponent*)
        +RefreshInventoryGrid()
        -BuildGridSlotsIfNeeded()
        -HandleInventoryUpdated()
    }

    class UMEOInventorySlotWidget {
        #TObjectPtr~UBorder~ SlotBackgroundBorder
        #TObjectPtr~UTextBlock~ ItemLabelText
        -int32 GridX
        -int32 GridY
        -FGuid OccupyingItemId
        +InitSlot(int32, int32)
        +SetEmptyState()
        +SetOccupiedState(FMEOInventoryItemInstance, bool)
    }

    class UMEOStatComponent {
        +FOnMEOResourceChanged OnHealthChanged
        +FOnMEOResourceChanged OnManaChanged
        +FOnMEOResourceChanged OnEnergyShieldChanged
        +GetResourcePool() FMEOResourcePool
    }

    class UMEOInventoryComponent {
        +FOnMEOInvCompUpdated OnInventoryUpdated
        +GetGridWidth() int32
        +GetGridHeight() int32
        +GetItemGridSize(FName) FIntPoint
        +GetInventoryItems() TArray~FMEOInventoryItemInstance~
    }

    AMEOPlayerController --> AMEOHUD : GetMEOHUD() / ToggleUIWindow()
    AMEOHUD *-- UMEOMainHUDWidget : 생성 및 뷰포트 관리
    UMEOMainHUDWidget *-- UMEOInventoryWidget : InventoryWindowWidget
    UMEOInventoryWidget *-- UMEOInventorySlotWidget : 12x5 (60개) 동적 생성
    UMEOMainHUDWidget --> UMEOStatComponent : 델리게이트 구독
    UMEOInventoryWidget --> UMEOInventoryComponent : 델리게이트 구독 및 데이터 조회
```

## 3. 런타임 실행 파이프라인 (Sequence Diagram)

### ① 캐릭터 스폰 시 HUD 바인딩 & 루팅 후 인벤토리 토글 흐름

```mermaid
sequenceDiagram
    autonumber
    actor Player as 플레이어
    participant GM as AMEOGameMode
    participant PC as AMEOPlayerController
    participant HUD as AMEOHUD
    participant MainWBP as UMEOMainHUDWidget
    participant InvWBP as UMEOInventoryWidget
    participant StatComp as UMEOStatComponent
    participant InvComp as UMEOInventoryComponent

    Note over GM, InvComp: [1단계] 캐릭터 스폰 및 초기 UI 바인딩
    GM->>PC: RespawnPlayer() 완료
    PC->>HUD: GetMEOHUD()->BindHUDToCharacter(Character)
    HUD->>MainWBP: BindToCharacter(Character)
    MainWBP->>StatComp: OnHealth / Mana / ES Changed 구독
    MainWBP->>MainWBP: 초기 체력(100/100)·마나(50/50) 즉시 반영
    MainWBP->>InvWBP: BindToInventoryComponent(InvComp)
    InvWBP->>InvComp: OnInventoryUpdated 구독
    InvWBP->>InvWBP: BuildGridSlotsIfNeeded() (12x5 = 60슬롯 생성)

    Note over Player, InvComp: [2단계] 전리품 루팅 시 2D 그리드 자동 갱신
    Player->>PC: F키 입력 (IA_Interact)
    PC->>InvComp: Server_RequestInteract -> TryAddItem(Item_IronSword 1x3)
    InvComp-->>InvWBP: OnInventoryUpdated.Broadcast()
    InvWBP->>InvWBP: RefreshInventoryGrid() (0,0)~(0,2) 3칸 점유 렌더링

    Note over Player, MainWBP: [3단계] I키 입력으로 인벤토리 창 토글
    Player->>PC: I키 입력 (IA_ToggleInventory)
    PC->>HUD: ToggleUIWindow(EMEOUIWindowType::Inventory)
    HUD->>MainWBP: SetWindowVisibility(Inventory, true)
    MainWBP->>InvWBP: SetVisibility(Visible) & RefreshInventoryGrid()
```

## 4. 2D 그리드 인벤토리 렌더링 알고리즘 (Flowchart)

Mermaid

```mermaid
flowchart TD
    A[OnInventoryUpdated 발동] --> B[RefreshInventoryGrid 호출]
    B --> C[모든 60개 SlotWidget을 SetEmptyState로 초기화]
    C --> D[InventoryItems 배열 순회]
    D --> E{Item.IsValid?}
    E -- No --> D
    E -- Yes --> F[GetItemGridSize로 가로x세로 크기 조회<br/>예: Item_IronSword = 1x3]
    F --> G[2중 루프: OffsetY 0..Size.Y-1, OffsetX 0..Size.X-1]
    G --> H[1차원 인덱스 계산:<br/>FlatIndex = CellY * CachedWidth + CellX]
    H --> I{OffsetX == 0 && OffsetY == 0?}
    I -- Yes 좌상단 원점 --> J[SetOccupiedState: 배경 강조 + 아이템 이름/수량 표시]
    I -- No 나머지 점유 칸 --> K[SetOccupiedState: 배경 강조 + 텍스트 공백]
    J --> G
    K --> G
```

## 5. 트러블슈팅 로그 (Troubleshooting)

이번 UI 구축 및 연동 과정에서 실제로 발생했던 4가지 이슈와 해결 내역입니다.

| **#** | **증상 (Symptom)** | **원인 (Root Cause)** | **해결 방법 (Resolution)** |
| --- | --- | --- | --- |
| **1** | `I`키를 눌러도 인벤토리 창이 열리지 않고, 시작 시 체력/마나 수치도 `100/100`으로 갱신되지 않음 | `AMEOPlayerController::GetMEOHUD()` 내부가 임시 구현 상태(`return nullptr;`)로 남아 있어 `GameMode`의 `BindHUDToCharacter()`와 `RequestToggleUI()`가 모두 무시됨 | `GetMEOHUD()`에서 `Cast<AMEOHUD>(GetHUD())`를 반환하도록 수정하고 `RequestToggleUI()`에서 `MEOHUD->ToggleUIWindow(WindowType)` 호출 연결 |
| **2** | 인벤토리 위젯 바인딩 후에도 격자 슬롯이 단 1칸도 생성되지 않음 | `UMEOInventoryWidget::BuildGridSlotsIfNeeded()`의 조기 반환 조건문이 `if (SlotWidgets.Num() == Width * Height)` 블록 안에 생성 루프를 넣는 형태로 반전되어 초기 상태(`0 == 60`)에서 루프 미진입 | 조건문이 `true`일 때 즉시 `return;` 하도록 수정하고, 그 아래에서 `ClearChildren()` 후 `12×5` 이중 루프로 60개 슬롯 생성 |
| **3** | `I`키 토글 시 우측 상단에 조그만 회색 막대만 잘려서 보이고 격자 선이 구분되지 않음 | ① `WBP_MainHUD`에서 `InventoryWindowWidget`의 Canvas Slot 기본 크기가 `100×30`, 위치 `X=1144`로 잡혀 화면 우측 밖으로 클리핑됨

② `UniformGridPanel`의 `Slot Padding`이 `0`이라 60칸이 빈틈없이 붙어 보임 | ① `InventoryWindowWidget`의 `Size To Content = true` 설정 및 화면 안쪽 좌표로 이동

② `InventoryGridPanel`의 `Child Layout -> Slot Padding`을 `(1.0, 1.0)`으로 설정하여 격자 경계선 확보 |
| **4** | `DT_ItemBase`에 `Item_IronSword`의 `GridSize`를 `(1, 3)`으로 지정했으나 루팅 시 `1×1` 1칸만 차지함 | `BP_MEOGameMode`에는 `DT_ItemBase`가 할당되어 있었으나, 스폰된 `AMEOPlayerCharacter`의 `InventoryComponent`에는 `SetItemDataTables()`가 호출되지 않아 `ItemBaseDataTable == nullptr` 상태였음 | `AMEOPlayerCharacter::BeginPlay()` (`HasAuthority()`)에서 `AMEOGameMode`의 `ItemBaseDataTable`과 `AffixDataTable`을 조회해 `InventoryComponent->SetItemDataTables()`로 주입 |

## 6. 에디터 WBP 및 에셋 구성 요약

- **`WBP_InventorySlot`** (부모: `UMEOInventorySlotWidget`): `SizeBox (48×48)` $\rightarrow$ `Border (SlotBackgroundBorder)` $\rightarrow$ `TextBlock (ItemLabelText)`
- **`WBP_Inventory`** (부모: `UMEOInventoryWidget`): `Border` $\rightarrow$ `UniformGridPanel (InventoryGridPanel, SlotPadding 1×1)`, `SlotWidgetClass = WBP_InventorySlot`
- **`WBP_MainHUD`** (부모: `UMEOMainHUDWidget`): `CanvasPanel` 내 `HealthProgressBar`, `HealthValueText`, `ManaProgressBar`, `ManaValueText`, `InventoryWindowWidget (WBP_Inventory)` 배치
- **`BP_MEOHUD`**: `MainHUDWidgetClass = WBP_MainHUD` 할당
- **`IMC_MEODefault` / `BP_MEOPlayerController`**: `IA_ToggleInventory` $\leftrightarrow$ `I`키 매핑 및 할당 완료